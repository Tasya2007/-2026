// Тарифы и ограничения: 15 параметров файла tariff.txt.
#pragma once

#include <functional>
#include <iosfwd>
#include <map>
#include <string>
#include <vector>

#include "core/money.hpp"

namespace post::model {

// Встроенное пространство имён: версия тарифов, доступная как post::model::Tariff.
inline namespace tariff_v1 {

struct Tariff {
    core::Money letterBase{110};          // письмо до 20 г
    core::Money letterPer20g{25};         // за каждые следующие 20 г
    int oversizePercent = 50;             // надбавка за нестандартный формат, %
    core::Money registeredFee{240};       // регистрация письма
    core::Money acknowledgementFee{130};  // уведомление о вручении
    core::Money parcelBase{450};          // посылка до 1 кг
    core::Money parcelPerKg{280};         // за каждый следующий кг
    int fragilePercent = 20;              // надбавка за хрупкость, %
    int insurancePermille = 30;           // страховой сбор, ‰
    int codPermille = 20;                 // сбор за наложенный платёж, ‰
    int expressPercent = 250;             // коэффициент экспресс-доставки, %
    int storageDays = 30;                 // срок хранения, сут.
    int maxLetterGrams = 2000;            // предельная масса письма, г
    int maxParcelGrams = 20000;           // предельная масса посылки, г
    int maxDeclaredRubles = 2000;         // предельная ценность, р.

    static Tariff defaults() { return Tariff{}; }
};

// Описание одного параметра: для файла и для таблицы в меню.
struct TariffField {
    std::string title;
    std::string unit;
    std::function<long long(const Tariff&)> get;
    std::function<void(Tariff&, const std::string&)> set;  // с проверкой значения
};

const std::map<std::string, TariffField>& fields();
const std::vector<std::string>& fieldOrder();  // ключи в порядке вывода

std::ostream& operator<<(std::ostream& out, const Tariff& tariff);
std::istream& operator>>(std::istream& in, Tariff& tariff);

}  // namespace tariff_v1
}  // namespace post::model
