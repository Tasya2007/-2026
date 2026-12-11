// Запуск всех зарегистрированных тестов.
#include <exception>
#include <iostream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "core/date.hpp"
#include "framework.hpp"

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    int failed = 0;
    for (const auto& test : post::test::registry()) {
        post::core::Date::releaseToday();
        try {
            test.body();
            std::cout << "[ OK ] " << test.name << '\n';
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "[FAIL] " << test.name << " – " << e.what() << '\n';
        }
    }
    std::cout << "\nТестов: " << post::test::registry().size() << ", с ошибками: " << failed
              << '\n';
    return failed == 0 ? 0 : 1;
}
