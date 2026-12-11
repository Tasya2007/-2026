#include "core/date.hpp"

#include <chrono>
#include <ctime>
#include <istream>
#include <optional>
#include <ostream>

#include "core/errors.hpp"
#include "core/text.hpp"

namespace post::core {

namespace {

std::optional<Date> fixedDate;

std::chrono::year_month_day toCalendar(int days) {
    return std::chrono::year_month_day{std::chrono::sys_days{std::chrono::days{days}}};
}

std::string twoDigits(unsigned value) {
    return (value < 10 ? "0" : "") + std::to_string(value);
}

}  // namespace

Date::Date(int year, int month, int day) {
    std::chrono::year_month_day value{std::chrono::year{year},
                                      std::chrono::month{static_cast<unsigned>(month)},
                                      std::chrono::day{static_cast<unsigned>(day)}};
    if (year < 1900 || year > 2200 || month < 1 || day < 1 || !value.ok()) {
        throw ValidationError("Такой даты не существует");
    }
    days_ = static_cast<int>(std::chrono::sys_days{value}.time_since_epoch().count());
}

Date Date::parse(const std::string& source) {
    std::string value = text::trim(source);
    const ValidationError wrong("Неверная дата: «" + source + "» (нужно дд.мм.гггг)");
    bool iso = value.find('-') != std::string::npos;
    std::vector<std::string> parts = text::split(value, iso ? '-' : '.');
    if (parts.size() != 3) {
        throw wrong;
    }
    for (const std::string& part : parts) {
        if (!text::isDigits(part) || part.size() > 4) {
            throw wrong;
        }
    }
    const std::string& year = iso ? parts[0] : parts[2];
    const std::string& day = iso ? parts[2] : parts[0];
    if (year.size() != 4) {
        throw wrong;
    }
    return Date(std::stoi(year), std::stoi(parts[1]), std::stoi(day));
}

Date Date::today() {
    if (fixedDate) {
        return *fixedDate;
    }
    std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    return Date(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
}

void Date::fixToday(const Date& date) {
    fixedDate = date;
}

void Date::releaseToday() {
    fixedDate.reset();
}

std::string Date::toIso() const {
    auto value = toCalendar(days_);
    return std::to_string(static_cast<int>(value.year())) + "-" +
           twoDigits(static_cast<unsigned>(value.month())) + "-" +
           twoDigits(static_cast<unsigned>(value.day()));
}

std::string Date::toString() const {
    auto value = toCalendar(days_);
    return twoDigits(static_cast<unsigned>(value.day())) + "." +
           twoDigits(static_cast<unsigned>(value.month())) + "." +
           std::to_string(static_cast<int>(value.year()));
}

Date Date::plusDays(int days) const {
    Date result = *this;
    result.days_ += days;
    return result;
}

Date Date::firstDayOfMonth() const {
    auto value = toCalendar(days_);
    return plusDays(1 - static_cast<int>(static_cast<unsigned>(value.day())));
}

std::ostream& operator<<(std::ostream& out, const Date& date) {
    return out << date.toString();
}

std::istream& operator>>(std::istream& in, Date& date) {
    std::string word;
    if (in >> word) {
        try {
            date = Date::parse(word);
        } catch (const ValidationError&) {
            in.setstate(std::ios::failbit);
        }
    }
    return in;
}

}  // namespace post::core
