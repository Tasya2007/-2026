// Диалоги работы с отправлениями.
#include "ui/app.hpp"

#include <algorithm>

#include "core/errors.hpp"
#include "core/text.hpp"
#include "ui/menu.hpp"
#include "ui/table.hpp"

namespace post::ui {

using core::Money;
using model::Draft;
using model::Kind;
using model::Status;
using service::MailingPtr;
using service::MailingService;
using service::Permission;
using service::SortKey;
namespace text = core::text;

namespace {

const std::vector<Kind> kKinds = {Kind::Letter, Kind::Registered, Kind::Parcel, Kind::Insured,
                                  Kind::Express};
const std::vector<Status> kStatuses = {Status::Accepted, Status::InTransit, Status::Arrived,
                                       Status::Delivered, Status::Returned};

template <typename Enum>
std::vector<std::string> names(const std::vector<Enum>& values) {
    std::vector<std::string> result;
    for (Enum value : values) {
        result.push_back(toString(value));
    }
    return result;
}

bool isParcel(Kind kind) {
    return kind == Kind::Parcel || kind == Kind::Insured || kind == Kind::Express;
}

bool isInsured(Kind kind) {
    return kind == Kind::Insured || kind == Kind::Express;
}

}  // namespace

void App::mailingsMenu() {
    Menu menu(console_, "Отправления");
    menu.add("Список всех отправлений", [this] { listMailings(); });
    menu.add("Принять отправление", [this] { acceptMailing(); },
             allowed(Permission::AcceptMailing));
    menu.add("Карточка отправления", [this] { showCard(); });
    menu.add("Поиск", [this] { searchMailings(); });
    menu.add("Фильтр", [this] { filterMailings(); });
    menu.add("Сортировка", [this] { sortMailings(); });
    menu.add("Отправить дальше (в пути / прибыло)", [this] { sendForward(); },
             allowed(Permission::ChangeStatus));
    menu.add("Выдать получателю", [this] { deliverMailing(); },
             allowed(Permission::ChangeStatus));
    menu.add("Вернуть отправителю", [this] { returnMailing(); },
             allowed(Permission::ChangeStatus));
    menu.add("Изменить данные", [this] { editMailing(); }, allowed(Permission::EditMailing));
    menu.add("Удалить ошибочный приём", [this] { removeMailing(); },
             allowed(Permission::RemoveMailing));
    menu.add("Калькулятор стоимости", [this] { calculator(); },
             allowed(Permission::AcceptMailing));
    menu.run([this] { save(); });
}

void App::showMailings(const std::vector<MailingPtr>& list, const std::string& heading) {
    console_.heading(heading);
    if (list.empty()) {
        console_.info("Отправлений не найдено");
        return;
    }
    Table table({{"№", 3, true},
                 {"Трек-номер", 13},
                 {"Вид", 16},
                 {"Получатель", 22},
                 {"Вес, г", 6, true},
                 {"Сбор, р.", 9, true},
                 {"Статус", 10},
                 {"Дата", 10}});
    Money total;
    for (const MailingPtr& m : list) {
        table.add({std::to_string(m->id()), m->track(), m->kindName(), m->recipientName(),
                   std::to_string(m->weightGrams()), m->fee().toString(),
                   toString(m->status()), m->acceptedOn().toString()});
        total += m->fee();
    }
    table.print(console_.out());
    console_.info("Найдено: " + std::to_string(list.size()) +
                  ", сумма сборов: " + total.toString() + " р.");
}

void App::listMailings() {
    std::vector<MailingPtr> list = db_.mailings.all();
    MailingService::sort(list, SortKey::Date, false);
    showMailings(list, "ВСЕ ОТПРАВЛЕНИЯ (новые сверху)");
}

int App::askSender(int current) {
    while (true) {
        std::string prompt = "Отправитель (№ или часть имени)";
        std::shared_ptr<model::Customer> previous = db_.customers.find(current);
        const std::string value =
            previous ? console_.readLine(prompt + " [" + previous->name() + "]: ")
                     : console_.readText(prompt + ": ");
        if (value.empty() && previous) {
            return current;
        }
        if (text::isDigits(value) && value.size() < 10) {
            return db_.customers.get(std::stoi(value))->id();
        }
        auto found = db_.customers.select([&value](const service::CustomerPtr& c) {
            return text::containsNoCase(c->name(), value);
        });
        if (found.empty()) {
            throw core::NotFoundError("Клиент «" + value + "» не найден");
        }
        if (found.size() == 1) {
            console_.info("Отправитель: " + found.front()->name());
            return found.front()->id();
        }
        std::vector<std::string> options;
        for (const auto& customer : found) {
            options.push_back(customer->name());
        }
        return found[static_cast<std::size_t>(console_.choose("Найдено несколько", options))]
            ->id();
    }
}

// Спрашивает только те поля, которые есть у данного вида. Значения в draft
// служат значениями по умолчанию, поэтому диалог годится и для правки.
bool App::askDraft(Kind kind, Draft* draft) {
    const model::Tariff& tariff = db_.tariff;
    draft->kind = kind;
    draft->senderId = askSender(draft->senderId);

    auto ask = [this](const std::string& prompt, const std::string& current) {
        if (current.empty()) {
            return console_.readText(prompt + ": ");
        }
        return console_.readText(prompt, current);
    };
    draft->recipientName = ask("Получатель", draft->recipientName);
    draft->recipientAddress = ask("Адрес получателя", draft->recipientAddress);

    const int limit = isParcel(kind) ? tariff.maxParcelGrams : tariff.maxLetterGrams;
    const int weight = std::max(1, draft->weightGrams);
    draft->weightGrams = console_.readInt("Вес, г (1–" + std::to_string(limit) + ")", 1, limit,
                                          weight);
    if (kind == Kind::Letter || kind == Kind::Registered) {
        draft->oversize = console_.confirm("Нестандартный формат", draft->oversize);
    }
    if (kind == Kind::Registered) {
        draft->acknowledgement =
            console_.confirm("Уведомление о вручении", draft->acknowledgement);
    }
    if (isParcel(kind)) {
        const int size = draft->sizeCm > 0 ? draft->sizeCm : 60;
        draft->sizeCm = console_.readInt("Сумма трёх измерений, см (1–120)", 1, 120, size);
        draft->fragile = console_.confirm("Хрупкое", draft->fragile);
    }
    if (isInsured(kind)) {
        draft->declared = console_.readMoney("Объявленная ценность, р.", draft->declared);
        draft->cashOnDelivery =
            console_.readMoney("Наложенный платёж, р. (0 – нет)", draft->cashOnDelivery);
    }
    if (kind == Kind::Express) {
        draft->guaranteedDays =
            console_.readInt("Срок доставки, сут. (1–10)", 1, 10, draft->guaranteedDays);
    }
    const std::string note = console_.readLine("Примечание (Enter – без изменений): ");
    if (!note.empty()) {
        draft->note = note;
    }
    return true;
}

void App::acceptMailing() {
    service::require(*user_, Permission::AcceptMailing);
    const int index = console_.choose("Вид отправления", names(kKinds));
    Draft draft;
    askDraft(kKinds[static_cast<std::size_t>(index)], &draft);

    const service::Quote quote = mailings_.quote(draft);
    console_.info("Сбор по тарифу: " + quote.base.toString() +
                  " р., к оплате: " + quote.total.toString() + " р. (" + quote.discount + ")");
    if (!console_.confirm("Принять отправление")) {
        console_.info("Отправление не принято");
        return;
    }
    MailingPtr mailing = mailings_.accept(draft, *user_);
    save();
    console_.success("Отправление принято: " + mailing->track());
    const std::string receipt = reports_.receipt(*mailing);
    console_.info("");
    console_.print(receipt);
    reports_.save("receipt_" + mailing->track(), receipt);
}

MailingPtr App::askMailing() {
    const std::string value = console_.readText("Трек-номер или № отправления: ");
    if (text::isDigits(value) && value.size() < 10) {
        return db_.mailings.get(std::stoi(value));
    }
    return mailings_.findByTrack(value);
}

void App::showCard() {
    MailingPtr m = askMailing();
    auto sender = db_.customers.find(m->senderId());
    console_.heading("КАРТОЧКА ОТПРАВЛЕНИЯ №" + std::to_string(m->id()));
    Table table({{"Поле", 24}, {"Значение", 45}});
    table.add({"Трек-номер", m->track()});
    table.add({"Вид", m->kindName()});
    table.add({"Отправитель", sender ? sender->name() : "–"});
    table.add({"Получатель", m->recipientName()});
    table.add({"Адрес", m->recipientAddress()});
    table.add({"Вес, г", std::to_string(m->weightGrams())});
    table.add({"Особенности", m->describeExtra()});
    table.add({"Объявленная ценность", m->declared().toString() + " р."});
    table.add({"Сбор", m->fee().toString() + " р."});
    table.add({"Статус", toString(m->status()) + " с " + m->statusOn().toString()});
    table.add({"Принято", m->acceptedOn().toString() + ", " + m->operatorLogin()});
    table.add({"Подпись при вручении", m->needsSignature() ? "требуется" : "не требуется"});
    table.add({"Срок хранения, сут.", std::to_string(m->storageDays(db_.tariff))});
    table.add({"Примечание", m->note().empty() ? "–" : m->note()});
    table.print(console_.out());
}

void App::searchMailings() {
    const std::string query = console_.readText("Что искать (трек, имя, адрес, примечание): ");
    std::vector<MailingPtr> found = mailings_.search(query);
    showMailings(found, "РЕЗУЛЬТАТЫ ПОИСКА «" + query + "»");
}

void App::filterMailings() {
    service::Filter filter;
    std::vector<std::string> kinds = names(kKinds);
    kinds.insert(kinds.begin(), "любой");
    const int kind = console_.choose("Вид отправления", kinds);
    if (kind > 0) {
        filter.kind = kKinds[static_cast<std::size_t>(kind - 1)];
    }
    std::vector<std::string> statuses = names(kStatuses);
    statuses.insert(statuses.begin(), "любой");
    const int status = console_.choose("Статус", statuses);
    if (status > 0) {
        filter.status = kStatuses[static_cast<std::size_t>(status - 1)];
    }
    filter.from = console_.readOptionalDate("Принято с даты (Enter – любая): ");
    filter.to = console_.readOptionalDate("Принято по дату (Enter – любая): ");
    showMailings(mailings_.filter(filter), "ОТПРАВЛЕНИЯ ПО ФИЛЬТРУ");
}

void App::sortMailings() {
    const std::vector<SortKey> keys = {SortKey::Date,      SortKey::Track,  SortKey::Weight,
                                       SortKey::Fee,       SortKey::Recipient,
                                       SortKey::Status};
    std::vector<std::string> options;
    for (SortKey key : keys) {
        options.push_back("по " + MailingService::sortName(key));
    }
    const SortKey key =
        keys[static_cast<std::size_t>(console_.choose("Сортировать", options))];
    const bool ascending = console_.confirm("По возрастанию");
    std::vector<MailingPtr> list = db_.mailings.all();
    MailingService::sort(list, key, ascending);
    showMailings(list, "СОРТИРОВКА ПО " + MailingService::sortName(key));
}

void App::sendForward() {
    MailingPtr m = askMailing();
    const Status next = m->status() == Status::Accepted ? Status::InTransit : Status::Arrived;
    if (!console_.confirm(m->track() + ": " + toString(m->status()) + " → " + toString(next))) {
        return;
    }
    mailings_.advance(m->id(), next, *user_);
    console_.success("Статус изменён: " + toString(next));
}

void App::deliverMailing() {
    MailingPtr m = askMailing();
    console_.info(m->track() + ": " + toString(m->status()) + " → " +
                  toString(Status::Delivered));
    if (m->needsSignature()) {
        console_.info("Получатель должен расписаться и предъявить документ.");
        if (!console_.confirm("Документ предъявлен, подпись получена")) {
            console_.info("Отправление не выдано");
            return;
        }
    }
    if (auto* insured = dynamic_cast<model::InsuredParcel*>(m.get())) {
        if (insured->cashOnDelivery() > Money(0)) {
            console_.info("Принять наложенный платёж: " +
                          insured->cashOnDelivery().toString() + " р.");
        }
    }
    if (!console_.confirm("Выдать")) {
        return;
    }
    mailings_.advance(m->id(), Status::Delivered, *user_);
    console_.success("Статус изменён: " + toString(Status::Delivered));
}

void App::returnMailing() {
    MailingPtr m = askMailing();
    console_.info(m->track() + ": " + toString(m->status()) + " → " +
                  toString(Status::Returned));
    if (!console_.confirm("Вернуть")) {
        return;
    }
    mailings_.advance(m->id(), Status::Returned, *user_);
    console_.success("Статус изменён: " + toString(Status::Returned));
}

void App::editMailing() {
    MailingPtr m = askMailing();
    if (m->status() != Status::Accepted) {
        throw core::ConflictError("Править можно только принятое, но не отправленное");
    }
    console_.info("Enter – оставить прежнее значение, «/» – отмена");
    Draft draft = m->toDraft();
    askDraft(m->kind(), &draft);
    const service::Quote quote = mailings_.quote(draft);
    console_.info("Сбор был " + m->fee().toString() + " р., станет " + quote.total.toString() +
                  " р.");
    if (!console_.confirm("Сохранить изменения")) {
        return;
    }
    mailings_.update(m->id(), draft, *user_);
    console_.success("Данные изменены");
}

void App::removeMailing() {
    MailingPtr m = askMailing();
    console_.info(m->track() + ", " + m->recipientName() + ", сбор " + m->fee().toString() +
                  " р.");
    if (!console_.confirm("Удалить приём и вернуть сбор")) {
        return;
    }
    mailings_.remove(m->id(), *user_);
    console_.success("Приём удалён");
}

void App::calculator() {
    if (db_.customers.empty()) {
        throw core::NotFoundError("Сначала добавьте клиента: скидка зависит от категории");
    }
    const int index = console_.choose("Вид отправления", names(kKinds));
    Draft draft;
    askDraft(kKinds[static_cast<std::size_t>(index)], &draft);
    const service::Quote quote = mailings_.quote(draft);
    console_.info("Сбор по тарифу: " + quote.base.toString() +
                  " р., к оплате: " + quote.total.toString() + " р. (" + quote.discount + ")");
}

}  // namespace post::ui
