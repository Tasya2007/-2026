// Ввод пароля со звёздочками: символы не видны, на экране – «*».
// Windows: _getch() из <conio.h>; macOS/Linux: терминал без эха и построчного режима (termios).
// Backspace стирает последний символ; русские буквы (UTF-8) стираются целиком.
#pragma once

#include <optional>
#include <ostream>
#include <string>

#ifdef _WIN32
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

namespace post::ui {

namespace detail {

inline int readKey() {
#ifdef _WIN32
    return _getch();
#else
    unsigned char c = 0;
    return read(STDIN_FILENO, &c, 1) == 1 ? c : -1;
#endif
}

// Удаляет последний символ UTF-8 (1–4 байта) из строки.
inline void popUtf8(std::string& s) {
    while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back();
    if (!s.empty()) s.pop_back();
}

}  // namespace detail

// Возвращает std::nullopt, если ввод закрыт (Ctrl+D или Ctrl+Z в пустой строке).
inline std::optional<std::string> readHidden(std::ostream& out) {
    std::string password;
    bool closed = false;
#ifndef _WIN32
    termios old{};
    const bool tty = tcgetattr(STDIN_FILENO, &old) == 0;
    if (tty) {
        termios raw = old;
        raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    }
#endif
    int chars = 0;  // число звёздочек на экране
    while (true) {
        int c = detail::readKey();
        if (c == '\r' || c == '\n') break;
        if (c == -1 || ((c == 4 || c == 26) && password.empty())) {
            closed = true;
            break;
        }
#ifdef _WIN32
        if (c == 0 || c == 0xE0) {  // стрелки и F-клавиши пропускаем
            detail::readKey();
            continue;
        }
        if (c == 3) {  // Ctrl+C
            closed = true;
            break;
        }
#endif
        if (c == 8 || c == 127) {  // Backspace
            if (chars > 0) {
                detail::popUtf8(password);
                --chars;
                out << "\b \b" << std::flush;
            }
            continue;
        }
        if (c < 32) continue;  // прочие управляющие
        password += static_cast<char>(c);
        if ((c & 0xC0) != 0x80) {  // одна звёздочка на символ
            ++chars;
            out << '*' << std::flush;
        }
    }
#ifndef _WIN32
    if (tty) tcsetattr(STDIN_FILENO, TCSANOW, &old);
#endif
    out << '\n';
    if (closed) return std::nullopt;
    return password;
}

}  // namespace post::ui
