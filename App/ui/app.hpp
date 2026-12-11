// Интерфейс программы: сеанс пользователя и меню по ролям.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "data/database.hpp"
#include "service/auth_service.hpp"
#include "service/customer_service.hpp"
#include "service/mailing_service.hpp"
#include "service/report_service.hpp"
#include "ui/console.hpp"

namespace post::ui {

class App {
public:
    App(data::Database& db, Console& console);
    int run();

private:
    // ---- вход и главное меню (app.cpp) ----
    bool signIn();  // false – выход из программы
    void changePassword(bool forced);
    void mainMenu();
    void save() { db_.save(); }
    bool allowed(service::Permission permission) const;

    // ---- отправления (app_mailings.cpp) ----
    void mailingsMenu();
    void showMailings(const std::vector<service::MailingPtr>& list, const std::string& heading);
    void listMailings();
    void acceptMailing();
    bool askDraft(model::Kind kind, model::Draft* draft);
    int askSender(int current);
    service::MailingPtr askMailing();
    void showCard();
    void searchMailings();
    void filterMailings();
    void sortMailings();
    void sendForward();
    void deliverMailing();
    void returnMailing();
    void editMailing();
    void removeMailing();
    void calculator();

    // ---- клиенты, отчёты, тарифы (app_office.cpp) ----
    void customersMenu();
    void showCustomers(const std::vector<service::CustomerPtr>& list,
                       const std::string& heading);
    service::CustomerPtr askCustomer();
    void reportsMenu();
    void offerSave(const std::string& name, const std::string& report);
    void tariffMenu();

    // ---- администрирование (app_admin.cpp) ----
    void usersMenu();
    void showUsers();
    int askUser();
    std::string askNewPassword();
    void showJournal();
    void backupData();
    void showRecent();

    data::Database& db_;
    Console& console_;
    service::AuthService auth_;
    service::MailingService mailings_;
    service::CustomerService customers_;
    service::ReportService reports_;
    service::UserPtr user_;
    std::shared_ptr<service::JournalObserver> journalObserver_;
    std::shared_ptr<service::ActionLogObserver> logObserver_;
};

}  // namespace post::ui
