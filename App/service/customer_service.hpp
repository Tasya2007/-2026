// Справочник клиентов.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "data/database.hpp"
#include "model/customer.hpp"
#include "model/user.hpp"
#include "service/access.hpp"

namespace post::service {

using CustomerPtr = std::shared_ptr<model::Customer>;

enum class CustomerSort { Name, Date, Category };

class CustomerService {
public:
    explicit CustomerService(data::Database& db) : db_(db) {}

    CustomerPtr add(const model::User& actor, const std::string& name, const std::string& phone,
                    const std::string& address, model::Category category);
    void update(const model::User& actor, int id, const std::string& name,
                const std::string& phone, const std::string& address, model::Category category);
    // Клиента, у которого есть отправления, удалить нельзя.
    void remove(const model::User& actor, int id);

    std::vector<CustomerPtr> search(const std::string& query) const;
    std::vector<CustomerPtr> byCategory(model::Category category) const;
    static void sort(std::vector<CustomerPtr>& list, CustomerSort key, bool ascending);

private:
    data::Database& db_;
};

}  // namespace post::service
