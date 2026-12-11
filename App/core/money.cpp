#include "core/money.hpp"

#include <istream>
#include <ostream>

#include "core/errors.hpp"
#include "core/text.hpp"

namespace post::core {

namespace {

// Деление с округлением к ближайшему целому (половина – от нуля).
long long divideRounded(long long value, long long divisor) {
    long long half = divisor / 2;
    return value >= 0 ? (value + half) / divisor : (value - half) / divisor;
}

}  // namespace

Money Money::parse(const std::string& source) {
    std::string value = text::trim(source);
    std::size_t separator = value.find_first_of(",.");
    std::string rubles = value.substr(0, separator);
    std::string kopecks = separator == std::string::npos ? "" : value.substr(separator + 1);
    bool wrongFraction = separator != std::string::npos &&
                         (kopecks.empty() || kopecks.size() > 2 || !text::isDigits(kopecks));
    // Не более девяти знаков рублей, чтобы сумма не переполнила тип.
    if (!text::isDigits(rubles) || rubles.size() > 9 || wrongFraction) {
        throw ValidationError("Неверная сумма: «" + source + "»");
    }
    if (kopecks.size() == 1) {
        kopecks += '0';
    }
    return Money(std::stoll(rubles) * 100 + (kopecks.empty() ? 0 : std::stoll(kopecks)));
}

std::string Money::toString() const {
    long long absolute = kopecks_ < 0 ? -kopecks_ : kopecks_;
    std::string tail = std::to_string(absolute % 100);
    if (tail.size() < 2) {
        tail = "0" + tail;
    }
    return std::string(kopecks_ < 0 ? "-" : "") + std::to_string(absolute / 100) + "," + tail;
}

Money Money::percent(long long value) const {
    return Money(divideRounded(kopecks_ * value, 100));
}

Money Money::permille(long long value) const {
    return Money(divideRounded(kopecks_ * value, 1000));
}

std::ostream& operator<<(std::ostream& out, Money value) {
    return out << value.toString();
}

std::istream& operator>>(std::istream& in, Money& value) {
    std::string word;
    if (in >> word) {
        try {
            value = Money::parse(word);
        } catch (const ValidationError&) {
            in.setstate(std::ios::failbit);
        }
    }
    return in;
}

}  // namespace post::core
