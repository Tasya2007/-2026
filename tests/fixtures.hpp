// Общая подготовка: демонстрационное отделение во временном каталоге.
#pragma once

#include <memory>

#include "core/date.hpp"
#include "data/database.hpp"
#include "demo.hpp"
#include "framework.hpp"
#include "service/auth_service.hpp"
#include "service/customer_service.hpp"
#include "service/mailing_service.hpp"
#include "service/report_service.hpp"

namespace post::test {

struct Office {
    Office()
        : db(dir.path()),
          mailings(db),
          customers(db),
          reports(db),
          auth(db),
          journal(std::make_shared<service::JournalObserver>(db)) {
        core::Date::fixToday(core::Date(2026, 12, 6));
        seedDemo(db);
        mailings.subscribe(journal);
    }

    model::User& admin() { return *db.users.get(1); }
    model::User& oper() { return *db.users.get(2); }
    model::User& boss() { return *db.users.get(3); }

    // Ценная посылка из рисунков записки: 1500 г, ценность 80 р.
    model::Draft insured() const {
        model::Draft draft;
        draft.kind = model::Kind::Insured;
        draft.senderId = 1;
        draft.recipientName = "Лукашевич Д.И.";
        draft.recipientAddress = "г. Гомель, ул. Советская, 5";
        draft.weightGrams = 1500;
        draft.sizeCm = 60;
        draft.declared = core::Money(8000);
        return draft;
    }

    TempDir dir;
    data::Database db;
    service::MailingService mailings;
    service::CustomerService customers;
    service::ReportService reports;
    service::AuthService auth;
    std::shared_ptr<service::JournalObserver> journal;
};

}  // namespace post::test
