#include "model/customer.hpp"

#include <istream>
#include <ostream>
#include <sstream>

#include "core/errors.hpp"
#include "core/text.hpp"

namespace post::model {

namespace text = core::text;

Customer::Customer(int id, const std::string& name, const std::string& phone,
                   const std::string& address, Category category,
                   const core::Date& registeredOn)
    : id_(id), category_(category), registeredOn_(registeredOn) {
    setName(name);
    setPhone(phone);
    setAddress(address);
}

void Customer::setName(const std::string& name) {
    std::string value = text::trim(name);
    if (value.empty()) {
        throw core::ValidationError("Имя клиента не может быть пустым");
    }
    name_ = value;
}

void Customer::setPhone(const std::string& phone) {
    std::string value = text::trim(phone);
    // Допускаются цифры, пробелы, скобки, дефис и знак «+».
    if (value.empty() || value.find_first_not_of("0123456789 ()-+") != std::string::npos) {
        throw core::ValidationError("Телефон может содержать только цифры, пробелы и знаки +()-");
    }
    phone_ = value;
}

void Customer::setAddress(const std::string& address) {
    std::string value = text::trim(address);
    if (value.empty()) {
        throw core::ValidationError("Адрес клиента не может быть пустым");
    }
    address_ = value;
}

std::string Customer::serialize() const {
    std::ostringstream out;
    out << *this;
    return out.str();
}

void Customer::deserialize(const std::string& line) {
    std::istringstream in(line);
    in >> *this;
    if (in.fail()) {
        throw core::StorageError("Повреждена запись клиента: " + line);
    }
}

std::weak_ordering Customer::operator<=>(const Customer& other) const {
    return text::toLower(name_) <=> text::toLower(other.name_);
}

std::ostream& operator<<(std::ostream& out, const Customer& c) {
    return out << c.id_ << '|' << text::escape(c.name_) << '|' << text::escape(c.phone_) << '|'
               << text::escape(c.address_) << '|' << toString(c.category_) << '|'
               << c.registeredOn_.toIso();
}

std::istream& operator>>(std::istream& in, Customer& c) {
    std::string line;
    if (!std::getline(in, line)) {
        return in;
    }
    try {
        std::vector<std::string> f = text::split(line, '|');
        if (f.size() != 6 || !text::isDigits(f[0]) || f[0].size() > 9) {
            throw core::ValidationError("Неверная запись клиента");
        }
        c = Customer(std::stoi(f[0]), text::unescape(f[1]), text::unescape(f[2]),
                     text::unescape(f[3]), parseCategory(f[4]), core::Date::parse(f[5]));
    } catch (const core::PostError&) {
        in.setstate(std::ios::failbit);
    }
    return in;
}

}  // namespace post::model
