// Отчёты начальника отделения и квитанция о приёме.
#pragma once

#include <cstddef>
#include <filesystem>
#include <map>
#include <string>

#include "core/date.hpp"
#include "core/money.hpp"
#include "data/database.hpp"
#include "model/user.hpp"
#include "service/access.hpp"

namespace post::service {

// Строка отчёта за период по одному виду отправлений.
struct KindRow {
    int count = 0;
    long long grams = 0;
    core::Money fees;
};

// Кассовые итоги дня.
struct CashDay {
    std::map<std::string, core::Money> byOperator;
    core::Money total;
    core::Money cashOnDelivery;  // пересылается отправителям
};

class ReportService {
public:
    explicit ReportService(data::Database& db) : db_(db) {}

    std::map<model::Kind, KindRow> periodRows(const core::Date& from, const core::Date& to) const;
    CashDay cashDay(const core::Date& date) const;

    std::string period(const model::User& actor, const core::Date& from,
                       const core::Date& to) const;
    std::string cash(const model::User& actor, const core::Date& date) const;
    std::string statusSummary(const model::User& actor) const;
    std::string renderOverdue(const model::User& actor, const core::Date& today) const;
    std::string topCustomers(const model::User& actor, std::size_t limit) const;

    std::string receipt(const model::Mailing& mailing) const;
    // Сохраняет текст в каталог reports и возвращает путь к файлу.
    std::filesystem::path save(const std::string& name, const std::string& text) const;

private:
    data::Database& db_;
};

}  // namespace post::service
