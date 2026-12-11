// Денежная сумма в целых копейках: без ошибок округления дробных чисел.
#pragma once

#include <compare>
#include <iosfwd>
#include <string>

namespace post::core {

class Money {
public:
    Money() = default;
    explicit Money(long long kopecks) : kopecks_(kopecks) {}

    // Разбор «12», «12,5», «12.50» (рубли); отрицательные суммы не принимаются.
    static Money parse(const std::string& text);

    long long kopecks() const noexcept { return kopecks_; }
    std::string toString() const;  // «12,50»

    Money operator+(Money other) const { return Money(kopecks_ + other.kopecks_); }
    Money operator-(Money other) const { return Money(kopecks_ - other.kopecks_); }
    Money operator*(long long times) const { return Money(kopecks_ * times); }
    Money& operator+=(Money other) {
        kopecks_ += other.kopecks_;
        return *this;
    }
    Money& operator-=(Money other) {
        kopecks_ -= other.kopecks_;
        return *this;
    }

    // Доля суммы: percent(250) – 250 %, permille(30) – 3 %; округление к ближайшей.
    Money percent(long long value) const;
    Money permille(long long value) const;

    auto operator<=>(const Money&) const = default;

private:
    long long kopecks_ = 0;
};

std::ostream& operator<<(std::ostream& out, Money value);
std::istream& operator>>(std::istream& in, Money& value);

}  // namespace post::core
