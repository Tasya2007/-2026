// Вход в систему, блокировка после неудач и учётные записи.
#pragma once

#include <map>
#include <memory>
#include <string>

#include "data/database.hpp"
#include "model/user.hpp"
#include "service/access.hpp"

namespace post::service {

using UserPtr = std::shared_ptr<model::User>;

class AuthService {
public:
    static constexpr int kMaxAttempts = 3;
    static constexpr const char* kDefaultLogin = "admin";
    static constexpr const char* kDefaultPassword = "admin123";  // временный

    explicit AuthService(data::Database& db) : db_(db) {}

    UserPtr login(const std::string& login, const std::string& password);
    void changePassword(model::User& user, const std::string& oldPassword,
                        const std::string& newPassword);

    UserPtr addUser(const model::User& actor, const std::string& login,
                    const std::string& fullName, model::Role role,
                    const std::string& password);
    void setActive(const model::User& actor, int id, bool active);
    void resetPassword(const model::User& actor, int id, const std::string& password);
    void removeUser(const model::User& actor, int id);
    // Создаёт администратора, если пользователей нет; true – создан.
    bool ensureDefaultAdmin();

private:
    data::Database& db_;
    std::map<std::string, int> failures_;  // неудачные попытки по логинам
};

}  // namespace post::service
