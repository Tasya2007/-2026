// Ввод с проверкой значений и вывод сообщений.
#pragma once

#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

#include "core/date.hpp"
#include "core/money.hpp"

namespace post::ui {

class Console {
public:
    // interactive = true, когда ввод идёт с клавиатуры: пароль скрывается.
    Console(std::istream& in, std::ostream& out, bool interactive = false);

    std::ostream& out() noexcept { return out_; }
    void print(const std::string& text);    // текст как есть
    void info(const std::string& text);     // строка сообщения
    void success(const std::string& text);  // «✔ …»
    void error(const std::string& text);    // «✘ …»
    void title(const std::string& text);    // заголовок меню в рамке
    void heading(const std::string& text);  // заголовок таблицы или отчёта

    // Строка без крайних пробелов. «/» отменяет действие.
    std::string readLine(const std::string& prompt);
    std::string readText(const std::string& prompt);  // непустая строка
    std::string readText(const std::string& prompt, const std::string& current);

    int readInt(const std::string& prompt, int min, int max);
    int readInt(const std::string& prompt, int min, int max, int current);  // Enter – current

    core::Money readMoney(const std::string& prompt, core::Money current);
    core::Date readDate(const std::string& prompt, const core::Date& current);
    std::optional<core::Date> readOptionalDate(const std::string& prompt);

    bool confirm(const std::string& prompt);
    bool confirm(const std::string& prompt, bool current);

    // Нумерованный список вариантов; возвращает номер с нуля.
    int choose(const std::string& title, const std::vector<std::string>& options);
    int choose(const std::string& title, const std::vector<std::string>& options, int current);

    std::string readPassword(const std::string& prompt);

private:
    std::string readRaw();  // строка без разбора; конец ввода – InputClosed

    std::istream& in_;
    std::ostream& out_;
    bool interactive_;
};

}  // namespace post::ui
