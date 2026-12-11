#include "ui/app.hpp"

#include "core/action_log.hpp"
#include "core/errors.hpp"
#include "ui/menu.hpp"

namespace post::ui {

using core::InputClosed;
using core::OperationCancelled;
using core::PostError;
using service::Permission;

App::App(data::Database& db, Console& console)
    : db_(db), console_(console), auth_(db), mailings_(db), customers_(db), reports_(db) {
    journalObserver_ = std::make_shared<service::JournalObserver>(db_);
    logObserver_ = std::make_shared<service::ActionLogObserver>();
    mailings_.subscribe(journalObserver_);
    mailings_.subscribe(logObserver_);
}

bool App::allowed(Permission permission) const {
    return user_ && service::can(user_->role(), permission);
}

int App::run() {
    console_.title("АС «Почтовое отделение»");
    for (const std::string& warning : db_.warnings()) {
        console_.error("Запись пропущена: " + warning);
    }
    try {
        if (auth_.ensureDefaultAdmin()) {
            save();
            console_.info("Пользователей нет: создан администратор «admin» с временным");
            console_.info(std::string("паролем «") + service::AuthService::kDefaultPassword +
                          "». Его потребуется сменить при первом входе.");
        }
        while (signIn()) {
            mainMenu();
            core::ActionLog::instance().add("Выход: " + user_->login());
            user_.reset();
        }
    } catch (const InputClosed&) {
        console_.info("");
        console_.info("Ввод закрыт, данные сохраняются");
    }
    save();
    console_.info("Работа завершена");
    return 0;
}

bool App::signIn() {
    while (true) {
        console_.title("Вход в систему");
        console_.info("  1. Войти");
        console_.info("  0. Выход из программы");
        try {
            if (console_.readInt("Ваш выбор (0–1): ", 0, 1) == 0) {
                return false;
            }
            const std::string login = console_.readText("Логин: ");
            const std::string password = console_.readPassword("Пароль: ");
            user_ = auth_.login(login, password);
            if (user_->mustChangePassword()) {
                changePassword(true);
            }
            console_.success("Здравствуйте, " + user_->fullName() + " (" +
                             toString(user_->role()) + ")");
            return true;
        } catch (const OperationCancelled&) {
            user_.reset();
            console_.info("Действие отменено");
        } catch (const InputClosed&) {
            throw;
        } catch (const PostError& e) {
            console_.error(std::string(e.category()) + ": " + e.what());
        }
    }
}

void App::changePassword(bool forced) {
    if (forced) {
        console_.info("Пароль временный: задайте свой (не менее 6 символов,");
        console_.info("латинские буквы и цифры).");
    }
    while (true) {
        const std::string current = console_.readPassword("Текущий пароль: ");
        const std::string next = console_.readPassword("Новый пароль: ");
        const std::string repeated = console_.readPassword("Повторите новый пароль: ");
        try {
            if (next != repeated) {
                throw core::ValidationError("Пароли не совпадают");
            }
            auth_.changePassword(*user_, current, next);
            save();
            console_.success("Пароль изменён");
            return;
        } catch (const PostError& e) {
            if (!forced) {
                throw;  // сообщение выведет меню
            }
            console_.error(std::string(e.category()) + ": " + e.what());
        }
    }
}

void App::mainMenu() {
    const bool admin = user_->role() == model::Role::Admin;
    Menu menu(console_, "Главное меню – " + toString(user_->role()), "Выйти из учётной записи");
    menu.add("Отправления", [this] { mailingsMenu(); }, allowed(Permission::ViewMailings));
    menu.add("Клиенты", [this] { customersMenu(); }, allowed(Permission::ManageCustomers));
    menu.add("Отчёты", [this] { reportsMenu(); }, allowed(Permission::ViewReports));
    menu.add("Тарифы", [this] { tariffMenu(); }, !admin);
    menu.add("Журнал операций", [this] { showJournal(); }, allowed(Permission::ViewJournal));
    menu.add("Пользователи", [this] { usersMenu(); }, allowed(Permission::ManageUsers));
    menu.add("Резервная копия данных", [this] { backupData(); }, allowed(Permission::Backup));
    menu.add("Последние действия программы", [this] { showRecent(); });
    menu.add("Сменить пароль", [this] { changePassword(false); });
    menu.run([this] { save(); });
}

}  // namespace post::ui
