// Интерфейс: вход, меню по ролям, диалоги. Ввод подменяется строкой.
#include <filesystem>
#include <sstream>
#include <string>

#include "core/date.hpp"
#include "data/database.hpp"
#include "demo.hpp"
#include "framework.hpp"
#include "ui/app.hpp"
#include "ui/console.hpp"

using post::test::TempDir;

namespace {

struct Session {
    Session() : db(dir.path()) { post::core::Date::fixToday(post::core::Date(2026, 12, 6)); }

    // Выполняет программу с заданным вводом и возвращает весь вывод.
    std::string run(const std::string& input) {
        std::istringstream in(input);
        std::ostringstream out;
        post::ui::Console console(in, out);
        post::ui::App app(db, console);
        code = app.run();
        return out.str();
    }

    TempDir dir;
    post::data::Database db;
    int code = -1;
};

bool has(const std::string& output, const std::string& part) {
    return output.find(part) != std::string::npos;
}

}  // namespace

TEST(ui_login_and_exit) {
    Session session;
    post::seedDemo(session.db);
    const std::string output = session.run("1\nboss\nboss123\n0\n0\n");
    CHECK(has(output, "Здравствуйте, Козлова Елена Викторовна"));
    CHECK(has(output, "Работа завершена"));
    CHECK_EQ(session.code, 0);
}

TEST(ui_menu_depends_on_role) {
    Session session;
    post::seedDemo(session.db);
    const std::string output = session.run("1\noper\noper123\n0\n0\n");
    CHECK(has(output, "Главное меню – Оператор"));
    CHECK(!has(output, "Резервная копия данных"));
    CHECK(!has(output, "Отчёты"));
}

TEST(ui_accept_dialog_creates_mailing) {
    Session session;
    post::seedDemo(session.db);
    const std::string output = session.run(
        "1\noper\noper123\n1\n2\n4\nКовал\nЛукашевич Д.И.\nг. Гомель, ул. Советская, 5\n"
        "1500\n\nн\n80\n\n\nд\n0\n0\n0\n");
    CHECK(has(output, "Отправление принято: VV100000269BY"));
    CHECK(has(output, "КВИТАНЦИЯ О ПРИЁМЕ"));
    CHECK_EQ(session.db.mailings.size(), 26u);
    CHECK(std::filesystem::exists(session.dir.path() / "reports" /
                                  "receipt_VV100000269BY.txt"));
}

TEST(ui_cancel_with_slash) {
    Session session;
    post::seedDemo(session.db);
    const std::string output = session.run("1\noper\noper123\n1\n2\n1\n/\n0\n0\n0\n");
    CHECK(has(output, "Действие отменено"));
    CHECK_EQ(session.db.mailings.size(), 25u);
}

TEST(ui_invalid_number_is_repeated) {
    Session session;
    post::seedDemo(session.db);
    const std::string output =
        session.run("1\noper\noper123\nабв\n1\n3\n999\n0\n0\n0\n");
    CHECK(has(output, "Введите целое число от 0 до 5"));
    CHECK(has(output, "Запись №999 не найдена"));
    CHECK_EQ(session.code, 0);
}

TEST(ui_end_of_input_saves_and_exits) {
    Session session;
    post::seedDemo(session.db);
    const std::string output = session.run("1\noper\noper123\n");
    CHECK(has(output, "Ввод закрыт"));
    CHECK_EQ(session.code, 0);
    CHECK(std::filesystem::exists(session.dir.path() / "mailings.txt"));
}

TEST(ui_first_login_forces_password_change) {
    Session session;
    const std::string output =
        session.run("1\nadmin\nadmin123\nadmin123\nnewpass1\nnewpass1\n0\n0\n");
    CHECK(has(output, "Пароль изменён"));
    CHECK(!has(output, "newpass1"));  // пароль на экран не выводится
    CHECK(!session.db.users.get(1)->mustChangePassword());
    CHECK(session.db.users.get(1)->checkPassword("newpass1"));
}
