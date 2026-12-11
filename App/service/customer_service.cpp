#include "service/customer_service.hpp"

#include <algorithm>

#include "core/action_log.hpp"
#include "core/errors.hpp"
#include "core/text.hpp"

namespace post::service {

using model::Category;
using model::Customer;
using model::User;
namespace text = core::text;

CustomerPtr CustomerService::add(const User& actor, const std::string& name,
                                 const std::string& phone, const std::string& address,
                                 Category category) {
    require(actor, Permission::ManageCustomers);
    auto customer = std::make_shared<Customer>(db_.customers.nextId(), name, phone, address,
                                               category, core::Date::today());
    db_.customers.add(customer);
    core::ActionLog::instance().add("Добавлен клиент " + customer->name());
    return customer;
}

void CustomerService::update(const User& actor, int id, const std::string& name,
                             const std::string& phone, const std::string& address,
                             Category category) {
    require(actor, Permission::ManageCustomers);
    CustomerPtr customer = db_.customers.get(id);
    // Сначала меняется копия: при ошибке в любом поле запись не портится.
    Customer changed = *customer;
    changed.setName(name);
    changed.setPhone(phone);
    changed.setAddress(address);
    changed.setCategory(category);
    *customer = changed;
    core::ActionLog::instance().add("Изменён клиент " + customer->name());
}

void CustomerService::remove(const User& actor, int id) {
    require(actor, Permission::ManageCustomers);
    CustomerPtr customer = db_.customers.get(id);
    std::size_t used = db_.mailings.count(
        [id](const std::shared_ptr<model::Mailing>& m) { return m->senderId() == id; });
    if (used > 0) {
        throw core::ConflictError("У клиента есть отправления (" + std::to_string(used) +
                                  "), удалить его нельзя");
    }
    db_.customers.remove(id);
    core::ActionLog::instance().add("Удалён клиент " + customer->name());
}

std::vector<CustomerPtr> CustomerService::search(const std::string& query) const {
    std::string needle = text::trim(query);
    return db_.customers.select([&](const CustomerPtr& c) {
        return text::containsNoCase(c->name(), needle) ||
               text::containsNoCase(c->phone(), needle) ||
               text::containsNoCase(c->address(), needle);
    });
}

std::vector<CustomerPtr> CustomerService::byCategory(Category category) const {
    return db_.customers.select(
        [category](const CustomerPtr& c) { return c->category() == category; });
}

void CustomerService::sort(std::vector<CustomerPtr>& list, CustomerSort key, bool ascending) {
    auto less = [key](const CustomerPtr& a, const CustomerPtr& b) {
        switch (key) {
            case CustomerSort::Name:
                return *a < *b;  // перегруженный оператор сравнения клиентов
            case CustomerSort::Date:
                return a->registeredOn() < b->registeredOn();
            case CustomerSort::Category:
                return a->category() < b->category();
        }
        return false;
    };
    std::stable_sort(list.begin(), list.end(),
                     [&](const CustomerPtr& a, const CustomerPtr& b) {
                         return ascending ? less(a, b) : less(b, a);
                     });
}

}  // namespace post::service
