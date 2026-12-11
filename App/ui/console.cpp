#include "ui/console.hpp"

#include <iostream>

#include "core/errors.hpp"
#include "core/text.hpp"
#include "ui/password_input.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace post::ui {

namespace text = core::text;

namespace {

constexpr std::size_t kWidth = 64;

#ifdef _WIN32
// std::cin в консоли Windows теряет русские буквы, поэтому строка читается
// в UTF-16 и переводится в UTF-8.
bool readConsoleLine(std::string& line) {
    HANDLE handle = GetStdHandle(STD_INPUT_HANDLE);
    std::wstring wide;
    wchar_t buffer[256];
    DWORD count = 0;
    do {
        if (!ReadConsoleW(handle, buffer, 256, &count, nullptr) || count == 0) {
            return false;
        }
        wide.append(buffer, count);
    } while (wide.back() != L'\n');
    while (!wide.empty() && (wide.back() == L'\n' || wide.back() == L'\r')) {
        wide.pop_back();
    }
    if (!wide.empty() && wide.front() == L'\x1a') {  // Ctrl+Z
        return false;
    }
    const int length = static_cast<int>(wide.size());
    const int size = WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, nullptr, 0,
                                         nullptr, nullptr);
    line.assign(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, line.data(), size, nullptr, nullptr);
    return true;
}
#endif

}  // namespace

Console::Console(std::istream& in, std::ostream& out, bool interactive)
    : in_(in), out_(out), interactive_(interactive) {}

void Console::print(const std::string& value) {
    out_ << value << std::flush;
}

void Console::info(const std::string& value) {
    out_ << value << '\n';
}

void Console::success(const std::string& value) {
    out_ << "✔ " << value << '\n';
}

void Console::error(const std::string& value) {
    out_ << "✘ " << value << '\n';
}

void Console::title(const std::string& value) {
    const std::string line = text::repeat("═", kWidth);
    out_ << '\n' << line << '\n' << "  " << value << '\n' << line << '\n';
}

void Console::heading(const std::string& value) {
    out_ << '\n' << value << '\n';
}

std::string Console::readRaw() {
    std::string line;
#ifdef _WIN32
    if (interactive_) {
        out_ << std::flush;
        if (!readConsoleLine(line)) {
            throw core::InputClosed();
        }
        return line;
    }
#endif
    if (!std::getline(in_, line)) {
        throw core::InputClosed();
    }
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return line;
}

std::string Console::readLine(const std::string& prompt) {
    out_ << prompt << std::flush;
    std::string line = text::trim(readRaw());
    if (line == "/") {
        throw core::OperationCancelled();
    }
    return line;
}

std::string Console::readText(const std::string& prompt) {
    while (true) {
        std::string value = readLine(prompt);
        if (!value.empty()) {
            return value;
        }
        error("Значение не может быть пустым («/» – отмена)");
    }
}

std::string Console::readText(const std::string& prompt, const std::string& current) {
    const std::string hint = current.empty() ? "" : " [" + current + "]";
    std::string value = readLine(prompt + hint + ": ");
    return value.empty() ? current : value;
}

namespace {

// true, если строка – целое число из диапазона.
bool parseInt(const std::string& value, int min, int max, int& result) {
    if (!text::isDigits(value) || value.size() > 9) {
        return false;
    }
    result = std::stoi(value);
    return result >= min && result <= max;
}

std::string rangeError(int min, int max) {
    return "Введите целое число от " + std::to_string(min) + " до " + std::to_string(max);
}

}  // namespace

int Console::readInt(const std::string& prompt, int min, int max) {
    while (true) {
        int result = 0;
        if (parseInt(readLine(prompt), min, max, result)) {
            return result;
        }
        error(rangeError(min, max));
    }
}

int Console::readInt(const std::string& prompt, int min, int max, int current) {
    while (true) {
        const std::string value =
            readLine(prompt + " [" + std::to_string(current) + "]: ");
        if (value.empty()) {
            return current;
        }
        int result = 0;
        if (parseInt(value, min, max, result)) {
            return result;
        }
        error(rangeError(min, max));
    }
}

core::Money Console::readMoney(const std::string& prompt, core::Money current) {
    while (true) {
        const std::string value = readLine(prompt + " [" + current.toString() + "]: ");
        if (value.empty()) {
            return current;
        }
        try {
            return core::Money::parse(value);
        } catch (const core::ValidationError& e) {
            error(e.what());
        }
    }
}

core::Date Console::readDate(const std::string& prompt, const core::Date& current) {
    while (true) {
        const std::string value = readLine(prompt + " [" + current.toString() + "]: ");
        if (value.empty()) {
            return current;
        }
        try {
            return core::Date::parse(value);
        } catch (const core::ValidationError& e) {
            error(e.what());
        }
    }
}

std::optional<core::Date> Console::readOptionalDate(const std::string& prompt) {
    while (true) {
        const std::string value = readLine(prompt);
        if (value.empty()) {
            return std::nullopt;
        }
        try {
            return core::Date::parse(value);
        } catch (const core::ValidationError& e) {
            error(e.what());
        }
    }
}

namespace {

// 1 – да, 0 – нет, -1 – не распознано.
int parseAnswer(const std::string& value) {
    const std::string answer = text::toLower(value);
    if (answer == "д" || answer == "да" || answer == "y") {
        return 1;
    }
    if (answer == "н" || answer == "нет" || answer == "n") {
        return 0;
    }
    return -1;
}

}  // namespace

bool Console::confirm(const std::string& prompt) {
    while (true) {
        const int answer = parseAnswer(readLine(prompt + " (д/н): "));
        if (answer >= 0) {
            return answer == 1;
        }
        error("Ответьте «д» или «н»");
    }
}

bool Console::confirm(const std::string& prompt, bool current) {
    while (true) {
        const std::string value =
            readLine(prompt + " (д/н) [" + (current ? "д" : "н") + "]: ");
        if (value.empty()) {
            return current;
        }
        const int answer = parseAnswer(value);
        if (answer >= 0) {
            return answer == 1;
        }
        error("Ответьте «д» или «н»");
    }
}

int Console::choose(const std::string& heading, const std::vector<std::string>& options) {
    out_ << heading << ":\n";
    for (std::size_t i = 0; i < options.size(); ++i) {
        out_ << "  " << i + 1 << ". " << options[i] << '\n';
    }
    const int count = static_cast<int>(options.size());
    return readInt("Ваш выбор (1–" + std::to_string(count) + "): ", 1, count) - 1;
}

int Console::choose(const std::string& heading, const std::vector<std::string>& options,
                    int current) {
    out_ << heading << ":\n";
    for (std::size_t i = 0; i < options.size(); ++i) {
        out_ << "  " << i + 1 << ". " << options[i] << '\n';
    }
    const int count = static_cast<int>(options.size());
    return readInt("Ваш выбор (1–" + std::to_string(count) + ")", 1, count, current + 1) - 1;
}

std::string Console::readPassword(const std::string& prompt) {
    out_ << prompt << std::flush;
    std::string password;
    if (interactive_) {
        std::optional<std::string> typed = readHidden(out_);
        if (!typed) {
            throw core::InputClosed();
        }
        password = *typed;
    } else {
        password = readRaw();  // ввод из файла или теста: на экран не выводится
    }
    if (password == "/") {
        throw core::OperationCancelled();
    }
    return password;
}

}  // namespace post::ui
