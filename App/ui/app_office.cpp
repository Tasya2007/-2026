// Диалоги: клиенты, отчёты и тарифы.
#include "ui/app.hpp"

#include "core/errors.hpp"
#include "core/text.hpp"
#include "ui/menu.hpp"
#include "ui/table.hpp"

namespace post::ui {

using model::Category;
using service::CustomerPtr;
using service::CustomerService;
using service::CustomerSort;
using service::Permission;
namespace text = core::text;

namespace {

const std::vector<Category> kCategories = {Category::Regular, Category::Preferential,
                                           Category::Corporate};

std::vector<std::string> categoryNames() {
    std::vector<std::string> result;
    for (Category category : kCategories) {
        result.push_back(toString(category));
    }
    return result;
}

}  // namespace

void App::showCustomers(const std::vector<CustomerPtr>& list, const std::string& heading) {
    console_.heading(heading);
    if (list.empty()) {
        console_.info("Клиентов не найдено");
        return;
    }
    Table table({{"№", 3, true},
                 {"ФИО или название", 32},
                 {"Телефон", 17},
                 {"Адрес", 30},
                 {"Категория", 13},
                 {"С даты", 10}});
    for (const CustomerPtr& c : list) {
        table.add({std::to_string(c->id()), c->name(), c->phone(), c->address(),
                   toString(c->category()), c->registeredOn().toString()});
    }
    table.print(console_.out());
    console_.info("Всего: " + std::to_string(list.size()));
}

CustomerPtr App::askCustomer() {
    const int last = db_.customers.nextId();
    return db_.customers.get(console_.readInt("№ клиента: ", 1, last));
}

void App::customersMenu() {
    Menu menu(console_, "Клиенты");
    menu.add("Список клиентов", [this] {
        std::vector<CustomerPtr> list = db_.customers.all();
        showCustomers(list, "КЛИЕНТЫ");
    });
    menu.add("Добавить клиента", [this] {
        const std::string name = console_.readText("ФИО или название: ");
        const std::string phone = console_.readText("Телефон: ");
        const std::string address = console_.readText("Адрес: ");
        const int category = console_.choose("Категория", categoryNames());
        auto customer = customers_.add(*user_, name, phone, address,
                                       kCategories[static_cast<std::size_t>(category)]);
        console_.success("Клиент добавлен под №" + std::to_string(customer->id()));
    });
    menu.add("Изменить данные клиента", [this] {
        CustomerPtr c = askCustomer();
        console_.info("Enter – оставить прежнее значение, «/» – отмена");
        const std::string name = console_.readText("ФИО или название", c->name());
        const std::string phone = console_.readText("Телефон", c->phone());
        const std::string address = console_.readText("Адрес", c->address());
        const int category = console_.choose("Категория", categoryNames(),
                                             static_cast<int>(c->category()));
        customers_.update(*user_, c->id(), name, phone, address,
                          kCategories[static_cast<std::size_t>(category)]);
        console_.success("Данные клиента изменены");
    });
    menu.add("Удалить клиента", [this] {
        CustomerPtr c = askCustomer();
        if (console_.confirm("Удалить клиента «" + c->name() + "»")) {
            customers_.remove(*user_, c->id());
            console_.success("Клиент удалён");
        }
    });
    menu.add("Поиск клиента", [this] {
        const std::string query = console_.readText("Что искать (имя, телефон, адрес): ");
        showCustomers(customers_.search(query), "РЕЗУЛЬТАТЫ ПОИСКА «" + query + "»");
    });
    menu.add("Сортировка", [this] {
        const int key = console_.choose(
            "Сортировать", {"по названию", "по дате регистрации", "по категории"});
        const bool ascending = console_.confirm("По возрастанию");
        std::vector<CustomerPtr> list = db_.customers.all();
        CustomerService::sort(list, static_cast<CustomerSort>(key), ascending);
        showCustomers(list, "КЛИЕНТЫ ПОСЛЕ СОРТИРОВКИ");
    });
    menu.add("Отбор по категории", [this] {
        const int category = console_.choose("Категория", categoryNames());
        const Category chosen = kCategories[static_cast<std::size_t>(category)];
        showCustomers(customers_.byCategory(chosen), "КЛИЕНТЫ: " + toString(chosen));
    });
    menu.run([this] { save(); });
}

void App::offerSave(const std::string& name, const std::string& report) {
    console_.info("");
    console_.print(report);
    if (console_.confirm("Сохранить в файл")) {
        const auto path = reports_.save(name, report);
        console_.success("Отчёт сохранён: " + path.string());
    }
}

void App::reportsMenu() {
    const core::Date today = core::Date::today();
    Menu menu(console_, "Отчёты");
    menu.add("Отправления за период", [this, today] {
        const core::Date from =
            console_.readDate("Начало периода", today.firstDayOfMonth());
        const core::Date to = console_.readDate("Конец периода", today);
        offerSave("period_" + from.toIso() + "_" + to.toIso(),
                  reports_.period(*user_, from, to));
    });
    menu.add("Кассовый отчёт за день", [this, today] {
        const core::Date day = console_.readDate("Дата", today);
        offerSave("cash_" + day.toIso(), reports_.cash(*user_, day));
    });
    menu.add("Отправления по статусам", [this, today] {
        offerSave("statuses_" + today.toIso(), reports_.statusSummary(*user_));
    });
    menu.add("Невостребованные отправления", [this, today] {
        offerSave("overdue_" + today.toIso(), reports_.renderOverdue(*user_, today));
    });
    menu.add("Клиенты с наибольшими сборами", [this, today] {
        offerSave("customers_" + today.toIso(), reports_.topCustomers(*user_, 5));
    });
    menu.run([this] { save(); });
}

void App::tariffMenu() {
    console_.heading("ТАРИФЫ И ОГРАНИЧЕНИЯ");
    Table table({{"№", 3, true}, {"Параметр", 40}, {"Значение", 10, true}, {"Ед.", 6}});
    const std::vector<std::string>& keys = model::fieldOrder();
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const model::TariffField& field = model::fields().at(keys[i]);
        table.add({std::to_string(i + 1), field.title,
                   std::to_string(field.get(db_.tariff)), field.unit});
    }
    table.print(console_.out());
    if (!allowed(Permission::EditTariff)) {
        return;
    }
    const int count = static_cast<int>(keys.size());
    const int number = console_.readInt(
        "Номер параметра для изменения (0 – не менять): ", 0, count);
    if (number == 0) {
        return;
    }
    const std::string& key = keys[static_cast<std::size_t>(number - 1)];
    const std::string value =
        console_.readText("Новое значение (" + model::fields().at(key).title + "): ");
    service::changeTariff(db_, *user_, key, value);
    console_.success("Тариф изменён");
}

}  // namespace post::ui
