#include "service/mailing_service.hpp"

#include <algorithm>

#include "core/action_log.hpp"
#include "core/errors.hpp"
#include "core/text.hpp"

namespace post::service {

using core::ConflictError;
using core::Money;
using core::NotFoundError;
using model::Action;
using model::Draft;
using model::Status;
using model::User;
namespace text = core::text;

const std::map<Status, std::set<Status>>& MailingService::transitions() {
    static const std::map<Status, std::set<Status>> table = {
        {Status::Accepted, {Status::InTransit, Status::Returned}},
        {Status::InTransit, {Status::Arrived, Status::Returned}},
        {Status::Arrived, {Status::Delivered, Status::Returned}},
        {Status::Delivered, {}},
        {Status::Returned, {}}};
    return table;
}

bool MailingService::canMove(Status from, Status to) {
    const auto& table = transitions();
    auto it = table.find(from);
    return it != table.end() && it->second.count(to) > 0;
}

void MailingService::emit(Action action, const model::Mailing& mailing,
                          const User& actor, Money amount, std::string comment) {
    publish(MailingEvent{action, mailing.track(), actor.login(), amount,
                         std::move(comment)});
}

Quote MailingService::quote(const Draft& draft) const {
    auto customer = db_.customers.get(draft.senderId);
    auto mailing = model::MailingFactory::create(draft);
    mailing->validate(db_.tariff);
    auto policy = model::makeDiscount(customer->category());
    Money base = mailing->calculateFee(db_.tariff);
    return Quote{base, policy->apply(base), policy->name()};
}

MailingPtr MailingService::accept(const Draft& draft, const User& actor) {
    require(actor, Permission::AcceptMailing);
    Quote q = quote(draft);  // заодно проверяет клиента и данные
    MailingPtr mailing = model::MailingFactory::create(draft);
    mailing->assignId(db_.mailings.nextId());
    mailing->setFee(q.total);
    mailing->setOperator(actor.login());
    mailing->setAcceptedOn(core::Date::today());
    mailing->setStatus(Status::Accepted, core::Date::today());
    db_.mailings.add(mailing);
    emit(Action::Accept, *mailing, actor, q.total,
         mailing->kindName() + ", " + q.discount);
    return mailing;
}

void MailingService::advance(int id, Status next, const User& actor) {
    require(actor, Permission::ChangeStatus);
    MailingPtr mailing = db_.mailings.get(id);
    if (!canMove(mailing->status(), next)) {
        throw ConflictError("Нельзя перевести отправление из статуса «" +
                            toString(mailing->status()) + "» в «" + toString(next) +
                            "»");
    }
    Status previous = mailing->status();
    mailing->setStatus(next, core::Date::today());

    Action action = Action::Move;
    Money amount;
    if (next == Status::Delivered) {
        action = Action::Deliver;
        // Наложенный платёж принимается при вручении ценной посылки.
        if (auto* insured = dynamic_cast<model::InsuredParcel*>(mailing.get())) {
            amount = insured->cashOnDelivery();
        }
    } else if (next == Status::Returned) {
        action = Action::Return;
    }
    emit(action, *mailing, actor, amount,
         toString(previous) + " → " + toString(next));
}

void MailingService::update(int id, const Draft& draft, const User& actor) {
    require(actor, Permission::EditMailing);
    MailingPtr mailing = db_.mailings.get(id);
    if (mailing->status() != Status::Accepted) {
        throw ConflictError("Править можно только принятое, но не отправленное");
    }
    if (draft.kind != mailing->kind()) {
        throw ConflictError("Вид отправления изменить нельзя");
    }
    Quote q = quote(draft);
    Money before = mailing->fee();
    mailing->applyDraft(draft);
    mailing->setFee(q.total);
    emit(Action::Edit, *mailing, actor, q.total - before,
         "сбор " + before.toString() + " → " + q.total.toString());
}

void MailingService::remove(int id, const User& actor) {
    require(actor, Permission::RemoveMailing);
    MailingPtr mailing = db_.mailings.get(id);
    if (mailing->status() != Status::Accepted) {
        throw ConflictError("Удалить можно только принятое, но не отправленное");
    }
    Money refund = mailing->fee();
    emit(Action::Remove, *mailing, actor, Money(0) - refund, "возврат сбора");
    db_.mailings.remove(id);
}

MailingPtr MailingService::findByTrack(const std::string& track) const {
    std::string wanted = text::toLower(text::trim(track));
    auto found = db_.mailings.select(
        [&](const MailingPtr& m) { return text::toLower(m->track()) == wanted; });
    if (found.empty()) {
        throw NotFoundError("Отправление «" + track + "» не найдено");
    }
    return found.front();
}

std::vector<MailingPtr> MailingService::search(const std::string& query) const {
    std::string needle = text::trim(query);
    return db_.mailings.select([&](const MailingPtr& m) {
        if (text::containsNoCase(m->track(), needle) ||
            text::containsNoCase(m->recipientName(), needle) ||
            text::containsNoCase(m->recipientAddress(), needle) ||
            text::containsNoCase(m->note(), needle)) {
            return true;
        }
        auto sender = db_.customers.find(m->senderId());
        return sender && text::containsNoCase(sender->name(), needle);
    });
}

std::vector<MailingPtr> MailingService::filter(const Filter& f) const {
    return db_.mailings.select([&](const MailingPtr& m) {
        return (!f.kind || m->kind() == *f.kind) &&
               (!f.status || m->status() == *f.status) &&
               (!f.from || m->acceptedOn() >= *f.from) &&
               (!f.to || m->acceptedOn() <= *f.to) &&
               (!f.customerId || m->senderId() == *f.customerId);
    });
}

void MailingService::sort(std::vector<MailingPtr>& list, SortKey key,
                          bool ascending) {
    // Сравнение выбирается по ключу; stable_sort сохраняет порядок равных.
    auto less = [key](const MailingPtr& a, const MailingPtr& b) {
        switch (key) {
            case SortKey::Date:
                return *a < *b;
            case SortKey::Track:
                return a->track() < b->track();
            case SortKey::Weight:
                return a->weightGrams() < b->weightGrams();
            case SortKey::Fee:
                return a->fee() < b->fee();
            case SortKey::Recipient:
                return text::toLower(a->recipientName()) <
                       text::toLower(b->recipientName());
            case SortKey::Status:
                return static_cast<int>(a->status()) < static_cast<int>(b->status());
        }
        return false;
    };
    if (ascending) {
        std::stable_sort(list.begin(), list.end(), less);
    } else {
        std::stable_sort(
            list.begin(), list.end(),
            [&less](const MailingPtr& a, const MailingPtr& b) { return less(b, a); });
    }
}

std::string MailingService::sortName(SortKey key) {
    switch (key) {
        case SortKey::Date:
            return "дате приёма";
        case SortKey::Track:
            return "трек-номеру";
        case SortKey::Weight:
            return "весу";
        case SortKey::Fee:
            return "сбору";
        case SortKey::Recipient:
            return "получателю";
        case SortKey::Status:
            return "статусу";
    }
    return "";
}

std::vector<MailingPtr> MailingService::overdue(const core::Date& today) const {
    return db_.mailings.select([&](const MailingPtr& m) {
        return m->status() == Status::Arrived &&
               today - m->statusOn() > m->storageDays(db_.tariff);
    });
}

// ---------------------------------------------------------------------
void JournalObserver::notify(const MailingEvent& event) {
    auto entry = std::make_shared<model::JournalEntry>(
        db_.journal.nextId(), core::Date::today(), event.login, event.action,
        event.track, event.amount, event.comment);
    db_.journal.add(entry);
}

void ActionLogObserver::notify(const MailingEvent& event) {
    core::ActionLog::instance().add(toString(event.action) + ": " + event.track +
                                    " (" + event.login + ")");
}

}  // namespace post::service
