// Календарная дата: разбор, вывод, сравнение и разность в днях.
#pragma once

#include <compare>
#include <iosfwd>
#include <string>

namespace post::core {

class Date {
public:
    Date() = default;  // 01.01.1970
    Date(int year, int month, int day);

    // Принимает «дд.мм.гггг» (ввод пользователя) и «гггг-мм-дд» (файлы).
    static Date parse(const std::string& text);
    // Текущая дата; для демонстрации и тестов её можно зафиксировать.
    static Date today();
    static void fixToday(const Date& date);
    static void releaseToday();

    std::string toIso() const;     // гггг-мм-дд
    std::string toString() const;  // дд.мм.гггг
    Date plusDays(int days) const;
    Date firstDayOfMonth() const;

    int operator-(const Date& other) const { return days_ - other.days_; }
    auto operator<=>(const Date&) const = default;

private:
    int days_ = 0;  // число дней от 01.01.1970
};

std::ostream& operator<<(std::ostream& out, const Date& date);
std::istream& operator>>(std::istream& in, Date& date);

}  // namespace post::core
