// Диалоги: учётные записи, журнал, резервная копия, история действий.
#include "ui/app.hpp"

#include <ctime>

#include "core/action_log.hpp"
#include "core/errors.hpp"
#include "ui/menu.hpp"
#include "ui/table.hpp"

namespace post::ui {

using model::Role;

namespace {

// Имя каталога копии: дата программы и время компьютера.
std::string backupLabel() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char time[16];
    std::strftime(time, sizeof time, "%H%M%S", &local);
    return core::Date::today().toIso() + "_" + time;
}

}  // namespace

void App::showUsers() {
    console_.info("");
    Table table({{"№", 3, true},
                 {"Логин", 12},
                 {"Сотрудник", 26},
                 {"Роль", 20},
                 {"Доступ", 13}});
    for (const auto& u : db_.users.all()) {
        table.add({std::to_string(u->id()), u->login(), u->fullName(), toString(u->role()),
                   u->active() ? "открыт" : "заблокирован"});
    }
    table.print(console_.out());
}

int App::askUser() {
    showUsers();
    return console_.readInt("№ учётной записи: ", 1, db_.users.nextId());
}

std::string App::askNewPassword() {
    const std::string password = console_.readPassword("Временный пароль: ");
    if (password != console_.readPassword("Повторите пароль: ")) {
        throw core::ValidationError("Пароли не совпадают");
    }
    return password;
}

void App::usersMenu() {
    Menu menu(console_, "Пользователи");
    menu.add("Список пользователей", [this] { showUsers(); });
    menu.add("Добавить пользователя", [this] {
        const std::string login = console_.readText("Логин: ");
        const std::string name = console_.readText("Фамилия, имя, отчество: ");
        const std::vector<Role> roles = {Role::Admin, Role::Operator, Role::Chief};
        std::vector<std::string> options;
        for (Role role : roles) {
            options.push_back(toString(role));
        }
        const int role = console_.choose("Роль", options);
        auth_.addUser(*user_, login, name, roles[static_cast<std::size_t>(role)],
                      askNewPassword());
        console_.success("Учётная запись создана");
    });
    menu.add("Заблокировать доступ", [this] {
        auth_.setActive(*user_, askUser(), false);
        console_.success("Доступ заблокирован");
    });
    menu.add("Открыть доступ", [this] {
        auth_.setActive(*user_, askUser(), true);
        console_.success("Доступ открыт");
    });
    menu.add("Заменить пароль", [this] {
        const int id = askUser();
        auth_.resetPassword(*user_, id, askNewPassword());
        console_.success("Пароль заменён");
    });
    menu.add("Удалить пользователя", [this] {
        const int id = askUser();
        if (console_.confirm("Удалить учётную запись №" + std::to_string(id))) {
            auth_.removeUser(*user_, id);
            console_.success("Учётная запись удалена");
        }
    });
    menu.run([this] { save(); });
}

void App::showJournal() {
    service::require(*user_, service::Permission::ViewJournal);
    console_.heading("ЖУРНАЛ ОПЕРАЦИЙ (новые сверху)");
    if (db_.journal.empty()) {
        console_.info("Записей нет");
        return;
    }
    Table table({{"Дата", 10},
                 {"Логин", 10},
                 {"Действие", 12},
                 {"Трек-номер", 13},
                 {"Сумма, р.", 9, true},
                 {"Примечание", 40}});
    const auto& entries = db_.journal.all();
    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        const auto& e = *it;
        table.add({e->date().toString(), e->login(), toString(e->action()), e->track(),
                   e->amount().toString(), e->comment()});
    }
    table.print(console_.out());
    console_.info("Всего записей: " + std::to_string(entries.size()));
}

void App::backupData() {
    const auto path = service::makeBackup(db_, *user_, backupLabel());
    console_.success("Резервная копия создана: " + path.string());
}

void App::showRecent() {
    console_.heading("ПОСЛЕДНИЕ ДЕЙСТВИЯ ПРОГРАММЫ");
    const std::vector<std::string> entries = core::ActionLog::instance().recent();
    if (entries.empty()) {
        console_.info("Действий пока не было");
        return;
    }
    for (std::size_t i = 0; i < entries.size(); ++i) {
        console_.info("  " + std::to_string(i + 1) + ". " + entries[i]);
    }
    console_.info("Всего за сеанс: " +
                  std::to_string(core::ActionLog::instance().total()));
}

}  // namespace post::ui
