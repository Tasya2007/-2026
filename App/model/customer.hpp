// Клиент отделения.
#pragma once

#include <compare>
#include <iosfwd>
#include <string>

#include "core/date.hpp"
#include "model/enums.hpp"
#include "model/record.hpp"

namespace post::model {

class Customer : public Record {
public:
    Customer() = default;
    Customer(int id, const std::string& name, const std::string& phone,
             const std::string& address, Category category, const core::Date& registeredOn);

    int id() const override { return id_; }
    const std::string& name() const noexcept { return name_; }
    const std::string& phone() const noexcept { return phone_; }
    const std::string& address() const noexcept { return address_; }
    Category category() const noexcept { return category_; }
    const core::Date& registeredOn() const noexcept { return registeredOn_; }

    void setName(const std::string& name);
    void setPhone(const std::string& phone);
    void setAddress(const std::string& address);
    void setCategory(Category category) noexcept { category_ = category; }

    std::string serialize() const override;
    void deserialize(const std::string& line) override;

    // Клиенты упорядочиваются по названию без учёта регистра.
    std::weak_ordering operator<=>(const Customer& other) const;
    bool operator==(const Customer& other) const { return id_ == other.id_; }

    friend std::ostream& operator<<(std::ostream& out, const Customer& customer);
    friend std::istream& operator>>(std::istream& in, Customer& customer);

private:
    int id_ = 0;
    std::string name_;
    std::string phone_;
    std::string address_;
    Category category_ = Category::Regular;
    core::Date registeredOn_;
};

}  // namespace post::model
