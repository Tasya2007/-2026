// Приём, движение, поиск, фильтрация и сортировка отправлений.
#pragma once

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/date.hpp"
#include "core/money.hpp"
#include "core/observer.hpp"
#include "data/database.hpp"
#include "model/discount.hpp"
#include "model/mailing.hpp"
#include "model/user.hpp"
#include "service/access.hpp"

namespace post::service {

using MailingPtr = std::shared_ptr<model::Mailing>;

// Расчёт: сбор по тарифу, сумма к оплате и название скидки.
struct Quote {
    core::Money base;
    core::Money total;
    std::string discount;
};

// Событие, которое служба рассылает подписчикам.
struct MailingEvent {
    model::Action action;
    std::string track;
    std::string login;
    core::Money amount;
    std::string comment;
};

// Пустое условие фильтра не ограничивает выборку.
struct Filter {
    std::optional<model::Kind> kind;
    std::optional<model::Status> status;
    std::optional<core::Date> from;
    std::optional<core::Date> to;
    std::optional<int> customerId;
};

enum class SortKey { Date, Track, Weight, Fee, Recipient, Status };

class MailingService : public core::Subject<MailingEvent> {
public:
    explicit MailingService(data::Database& db) : db_(db) {}

    Quote quote(const model::Draft& draft) const;
    MailingPtr accept(const model::Draft& draft, const model::User& actor);
    void advance(int id, model::Status next, const model::User& actor);
    void update(int id, const model::Draft& draft, const model::User& actor);
    void remove(int id, const model::User& actor);

    MailingPtr findByTrack(const std::string& track) const;
    std::vector<MailingPtr> search(const std::string& query) const;
    std::vector<MailingPtr> filter(const Filter& filter) const;
    static void sort(std::vector<MailingPtr>& list, SortKey key, bool ascending);
    static std::string sortName(SortKey key);
    std::vector<MailingPtr> overdue(const core::Date& today) const;

    static const std::map<model::Status, std::set<model::Status>>& transitions();
    static bool canMove(model::Status from, model::Status to);

private:
    void emit(model::Action action, const model::Mailing& mailing, const model::User& actor,
              core::Money amount, std::string comment);

    data::Database& db_;
};

// Подписчик: записывает операции в журнал хранилища.
class JournalObserver : public core::IObserver<MailingEvent> {
public:
    explicit JournalObserver(data::Database& db) : db_(db) {}
    void notify(const MailingEvent& event) override;

private:
    data::Database& db_;
};

// Подписчик: добавляет событие в историю действий программы.
class ActionLogObserver : public core::IObserver<MailingEvent> {
public:
    void notify(const MailingEvent& event) override;
};

}  // namespace post::service
