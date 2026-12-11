// Учётная запись сотрудника. Пароль не хранится: только соль и хеш.
#pragma once

#include <string>

#include "model/enums.hpp"
#include "model/record.hpp"

namespace post::model {

class User : public Record {
public:
    User() = default;
    User(int id, const std::string& login, const std::string& fullName, Role role);

    int id() const override { return id_; }
    const std::string& login() const noexcept { return login_; }
    const std::string& fullName() const noexcept { return fullName_; }
    Role role() const noexcept { return role_; }
    const std::string& salt() const noexcept { return salt_; }
    const std::string& hash() const noexcept { return hash_; }
    bool active() const noexcept { return active_; }
    bool mustChangePassword() const noexcept { return mustChange_; }

    void setActive(bool active) noexcept { active_ = active; }
    // Задаёт пароль с новой солью; mustChange требует смены при следующем входе.
    void setPassword(const std::string& password, bool mustChange);
    bool checkPassword(const std::string& password) const;

    static void validateLogin(const std::string& login);
    static void validatePassword(const std::string& password);

    std::string serialize() const override;
    void deserialize(const std::string& line) override;

private:
    int id_ = 0;
    std::string login_;
    std::string fullName_;
    Role role_ = Role::Operator;
    std::string salt_;
    std::string hash_;
    bool active_ = true;
    bool mustChange_ = false;
};

}  // namespace post::model
