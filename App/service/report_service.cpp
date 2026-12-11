#include "service/report_service.hpp"

#include <algorithm>
#include <sstream>
#include <system_error>
#include <utility>
#include <vector>

#include "core/errors.hpp"
#include "core/text.hpp"

namespace post::service {

using core::Money;
using model::Action;
using model::User;
namespace text = core::text;

namespace {

constexpr std::size_t kWidth = 64;  // ширина отчёта в знаках

std::string line() {
    return text::repeat("─", kWidth) + "\n";
}

// Строка «название слева – значение справа»; длинное значение усекается.
std::string pair(const std::string& name, const std::string& value) {
    std::size_t room = kWidth - text::length(name) - 1;
    return name + " " + text::padLeft(value, room) + "\n";
}

std::string rubles(Money value) {
    return value.toString() + " р.";
}

// Масса в килограммах с одним знаком после запятой (без округления вверх).
std::string kilograms(long long grams) {
    long long tenths = grams / 100;
    return std::to_string(tenths / 10) + "," + std::to_string(tenths % 10);
}

}  // namespace

std::map<model::Kind, KindRow> ReportService::periodRows(const core::Date& from,
                                                         const core::Date& to) const {
    if (to < from) {
        throw core::ValidationError("Конец периода раньше начала");
    }
    std::map<model::Kind, KindRow> rows;
    for (const auto& mailing : db_.mailings.all()) {
        if (mailing->acceptedOn() >= from && mailing->acceptedOn() <= to) {
            KindRow& row = rows[mailing->kind()];
            ++row.count;
            row.grams += mailing->weightGrams();
            row.fees += mailing->fee();
        }
    }
    return rows;
}

std::string ReportService::period(const User& actor, const core::Date& from,
                                  const core::Date& to) const {
    require(actor, Permission::ViewReports);
    auto columns = [](const std::string& name, const std::string& count,
                      const std::string& weight, const std::string& fees) {
        return text::padRight(name, 24) + text::padLeft(count, 6) + text::padLeft(weight, 12) +
               text::padLeft(fees, 18) + "\n";
    };
    std::ostringstream out;
    out << "ОТЧЁТ ОБ ОТПРАВЛЕНИЯХ ЗА ПЕРИОД\n"
        << "с " << from << " по " << to << "\n"
        << line() << columns("Вид отправления", "Шт.", "Вес, кг", "Сборы, р.") << line();
    KindRow total;
    for (const auto& [kind, row] : periodRows(from, to)) {
        out << columns(toString(kind), std::to_string(row.count), kilograms(row.grams),
                       row.fees.toString());
        total.count += row.count;
        total.grams += row.grams;
        total.fees += row.fees;
    }
    out << line()
        << columns("Итого", std::to_string(total.count), kilograms(total.grams),
                   total.fees.toString());
    return out.str();
}

CashDay ReportService::cashDay(const core::Date& date) const {
    CashDay day;
    for (const auto& entry : db_.journal.all()) {
        if (entry->date() != date) {
            continue;
        }
        if (entry->action() == Action::Deliver) {
            day.cashOnDelivery += entry->amount();
            continue;
        }
        if (entry->action() != Action::Accept && entry->action() != Action::Edit &&
            entry->action() != Action::Remove) {
            continue;
        }
        std::string login = entry->login();
        if (entry->action() != Action::Accept) {
            // Правка и удаление относятся на выручку принявшего оператора.
            for (const auto& other : db_.journal.all()) {
                if (other->action() == Action::Accept && other->track() == entry->track() &&
                    other->id() < entry->id()) {
                    login = other->login();
                }
            }
        }
        day.byOperator[login] += entry->amount();
        day.total += entry->amount();
    }
    return day;
}

std::string ReportService::cash(const User& actor, const core::Date& date) const {
    require(actor, Permission::ViewReports);
    CashDay day = cashDay(date);
    std::ostringstream out;
    out << "КАССОВЫЙ ОТЧЁТ ЗА " << date << "\n" << line();
    if (day.byOperator.empty()) {
        out << "Приёма отправлений не было\n";
    }
    for (const auto& [login, amount] : day.byOperator) {
        out << pair("Оператор " + login, rubles(amount));
    }
    out << line() << pair("Выручка за услуги", rubles(day.total))
        << pair("Наложенные платежи к пересылке", rubles(day.cashOnDelivery));
    return out.str();
}

std::string ReportService::statusSummary(const User& actor) const {
    require(actor, Permission::ViewReports);
    std::ostringstream out;
    out << "ОТПРАВЛЕНИЯ ПО СТАТУСАМ\n" << line();
    for (model::Status status : {model::Status::Accepted, model::Status::InTransit,
                                 model::Status::Arrived, model::Status::Delivered,
                                 model::Status::Returned}) {
        std::size_t count = db_.mailings.count(
            [status](const std::shared_ptr<model::Mailing>& m) { return m->status() == status; });
        out << pair(toString(status), std::to_string(count));
    }
    out << line() << pair("Всего", std::to_string(db_.mailings.size()));
    return out.str();
}

std::string ReportService::renderOverdue(const User& actor, const core::Date& today) const {
    require(actor, Permission::ViewReports);
    std::ostringstream out;
    out << "НЕВОСТРЕБОВАННЫЕ ОТПРАВЛЕНИЯ НА " << today << "\n" << line();
    int found = 0;
    for (const auto& m : db_.mailings.all()) {
        int late = (today - m->statusOn()) - m->storageDays(db_.tariff);
        if (m->status() == model::Status::Arrived && late > 0) {
            ++found;
            out << m->track() << "  " << text::padRight(m->recipientName(), 28) << "  "
                << "просрочено на " << late << " дн.\n";
        }
    }
    if (found == 0) {
        out << "Просроченных отправлений нет\n";
    }
    return out.str();
}

std::string ReportService::topCustomers(const User& actor, std::size_t limit) const {
    require(actor, Permission::ViewReports);
    std::map<int, Money> sums;
    for (const auto& mailing : db_.mailings.all()) {
        sums[mailing->senderId()] += mailing->fee();
    }
    std::vector<std::pair<int, Money>> rows(sums.begin(), sums.end());
    std::stable_sort(rows.begin(), rows.end(),
                     [](const auto& a, const auto& b) { return a.second > b.second; });
    std::ostringstream out;
    out << "КЛИЕНТЫ С НАИБОЛЬШИМИ СБОРАМИ\n" << line();
    for (std::size_t i = 0; i < rows.size() && i < limit; ++i) {
        auto customer = db_.customers.find(rows[i].first);
        std::string name = customer ? customer->name() : "клиент удалён";
        out << pair(std::to_string(i + 1) + ". " + name, rubles(rows[i].second));
    }
    return out.str();
}

std::string ReportService::receipt(const model::Mailing& mailing) const {
    auto sender = db_.customers.find(mailing.senderId());
    std::ostringstream out;
    out << "КВИТАНЦИЯ О ПРИЁМЕ ОТПРАВЛЕНИЯ\n"
        << line() << pair("Трек-номер", mailing.track()) << pair("Вид", mailing.kindName())
        << pair("Дата приёма", mailing.acceptedOn().toString())
        << pair("Отправитель", sender ? sender->name() : "–")
        << pair("Получатель", mailing.recipientName())
        << pair("Адрес", mailing.recipientAddress())
        << pair("Вес, г", std::to_string(mailing.weightGrams()))
        << pair("Особенности", mailing.describeExtra());
    if (mailing.declared() > Money(0)) {
        out << pair("Объявленная ценность", rubles(mailing.declared()));
    }
    out << line() << pair("К оплате", rubles(mailing.fee()))
        << pair("Принял", mailing.operatorLogin());
    return out.str();
}

std::filesystem::path ReportService::save(const std::string& name,
                                          const std::string& content) const {
    const std::filesystem::path folder = db_.directory() / "reports";
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error) {
        throw core::StorageError("Не удалось создать каталог отчётов");
    }
    const std::filesystem::path path = folder / (name + ".txt");
    data::Database::writeFile(path, content);
    return path;
}

}  // namespace post::service
