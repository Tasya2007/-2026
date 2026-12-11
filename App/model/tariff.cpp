#include "model/tariff.hpp"

#include <istream>
#include <ostream>

#include "core/errors.hpp"
#include "core/text.hpp"

namespace post::model {
inline namespace tariff_v1 {

namespace {

// Разбор целого значения параметра в допустимых границах.
long long parseValue(const std::string& source, long long min, long long max) {
    std::string value = core::text::trim(source);
    if (!core::text::isDigits(value) || value.size() > 9 || std::stoll(value) < min ||
        std::stoll(value) > max) {
        throw core::ValidationError("Значение тарифа должно быть целым числом от " +
                                    std::to_string(min) + " до " + std::to_string(max));
    }
    return std::stoll(value);
}

TariffField money(const char* title, core::Money Tariff::*member) {
    return {title, "коп.",
            [member](const Tariff& t) { return (t.*member).kopecks(); },
            [member](Tariff& t, const std::string& v) {
                t.*member = core::Money(parseValue(v, 0, 1000000));
            }};
}

TariffField number(const char* title, const char* unit, int Tariff::*member, int min, int max) {
    return {title, unit,
            [member](const Tariff& t) { return static_cast<long long>(t.*member); },
            [member, min, max](Tariff& t, const std::string& v) {
                t.*member = static_cast<int>(parseValue(v, min, max));
            }};
}

}  // namespace

const std::map<std::string, TariffField>& fields() {
    static const std::map<std::string, TariffField> table = {
        {"letterBase", money("Письмо до 20 г", &Tariff::letterBase)},
        {"letterPer20g", money("За каждые следующие 20 г", &Tariff::letterPer20g)},
        {"oversizePercent",
         number("Нестандартный формат", "%", &Tariff::oversizePercent, 0, 1000)},
        {"registeredFee", money("Регистрация письма", &Tariff::registeredFee)},
        {"acknowledgementFee", money("Уведомление о вручении", &Tariff::acknowledgementFee)},
        {"parcelBase", money("Посылка до 1 кг", &Tariff::parcelBase)},
        {"parcelPerKg", money("За каждый следующий кг", &Tariff::parcelPerKg)},
        {"fragilePercent", number("Хрупкая посылка", "%", &Tariff::fragilePercent, 0, 1000)},
        {"insurancePermille",
         number("Страховой сбор", "‰", &Tariff::insurancePermille, 0, 1000)},
        {"codPermille", number("Наложенный платёж", "‰", &Tariff::codPermille, 0, 1000)},
        {"expressPercent",
         number("Экспресс-доставка", "%", &Tariff::expressPercent, 100, 1000)},
        {"storageDays", number("Срок хранения", "сут.", &Tariff::storageDays, 2, 365)},
        {"maxLetterGrams",
         number("Предельная масса письма", "г", &Tariff::maxLetterGrams, 1, 100000)},
        {"maxParcelGrams",
         number("Предельная масса посылки", "г", &Tariff::maxParcelGrams, 1, 100000)},
        {"maxDeclaredRubles",
         number("Предельная ценность", "р.", &Tariff::maxDeclaredRubles, 1, 1000000)}};
    return table;
}

const std::vector<std::string>& fieldOrder() {
    static const std::vector<std::string> order = {
        "letterBase",         "letterPer20g",      "oversizePercent", "registeredFee",
        "acknowledgementFee", "parcelBase",        "parcelPerKg",     "fragilePercent",
        "insurancePermille",  "codPermille",       "expressPercent",  "storageDays",
        "maxLetterGrams",     "maxParcelGrams",    "maxDeclaredRubles"};
    return order;
}

std::ostream& operator<<(std::ostream& out, const Tariff& tariff) {
    for (const std::string& key : fieldOrder()) {
        out << key << '=' << fields().at(key).get(tariff) << '\n';
    }
    return out;
}

std::istream& operator>>(std::istream& in, Tariff& tariff) {
    Tariff loaded = Tariff::defaults();
    std::string line;
    while (std::getline(in, line)) {
        line = core::text::trim(line);
        if (line.empty() || line[0] == '#') {
            continue;
        }
        std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
            in.setstate(std::ios::failbit);
            return in;
        }
        auto it = fields().find(line.substr(0, eq));
        if (it == fields().end()) {
            in.setstate(std::ios::failbit);
            return in;
        }
        it->second.set(loaded, line.substr(eq + 1));
    }
    tariff = loaded;
    in.clear(in.rdstate() & ~std::ios::failbit);  // конец файла – не ошибка
    return in;
}

}  // namespace tariff_v1
}  // namespace post::model
