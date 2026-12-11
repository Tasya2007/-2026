#include "service/auth_service.hpp"

#include "core/action_log.hpp"
#include "core/errors.hpp"

namespace post::service {

using core::AccessError;
using core::ConflictError;
using model::User;

namespace {

void remember(const std::string& message) {
    core::ActionLog::instance().add(message);
}

}  // namespace

UserPtr AuthService::login(const std::string& login, const std::string& password) {
    if (failures_[login] >= kMaxAttempts) {
        throw AccessError("Вход заблокирован после трёх неудачных попыток до перезапуска");
    }
    auto found = db_.users.select([&](const UserPtr& u) { return u->login() == login; });
    if (found.empty() || !found.front()->checkPassword(password)) {
        // Сообщение одинаково для неверного логина и неверного пароля.
        int attempt = ++failures_[login];
        throw AccessError("Неверный логин или пароль (попытка " + std::to_string(attempt) +
                          " из " + std::to_string(kMaxAttempts) + ")");
    }
    UserPtr user = found.front();
    if (!user->active()) {
        throw AccessError("Учётная запись заблокирована администратором");
    }
    failures_.erase(login);
    remember("Вход: " + login);
    return user;
}

void AuthService::changePassword(User& user, const std::string& oldPassword,
                                 const std::string& newPassword) {
    if (!user.checkPassword(oldPassword)) {
        throw AccessError("Текущий пароль указан неверно");
    }
    if (oldPassword == newPassword) {
        throw core::ValidationError("Новый пароль должен отличаться от текущего");
    }
    user.setPassword(newPassword, false);
    remember("Смена пароля: " + user.login());
}

UserPtr AuthService::addUser(const User& actor, const std::string& login,
                             const std::string& fullName, model::Role role,
                             const std::string& password) {
    require(actor, Permission::ManageUsers);
    if (db_.users.count([&](const UserPtr& u) { return u->login() == login; }) > 0) {
        throw ConflictError("Логин «" + login + "» уже занят");
    }
    auto user = std::make_shared<User>(db_.users.nextId(), login, fullName, role);
    user->setPassword(password, true);
    db_.users.add(user);
    remember("Добавлен пользователь " + login);
    return user;
}

void AuthService::setActive(const User& actor, int id, bool active) {
    require(actor, Permission::ManageUsers);
    UserPtr user = db_.users.get(id);
    if (user->id() == actor.id()) {
        throw ConflictError("Нельзя изменить доступ собственной записи");
    }
    user->setActive(active);
    remember((active ? "Открыт доступ: " : "Заблокирован доступ: ") + user->login());
}

void AuthService::resetPassword(const User& actor, int id, const std::string& password) {
    require(actor, Permission::ManageUsers);
    UserPtr user = db_.users.get(id);
    user->setPassword(password, true);
    failures_.erase(user->login());
    remember("Заменён пароль: " + user->login());
}

void AuthService::removeUser(const User& actor, int id) {
    require(actor, Permission::ManageUsers);
    UserPtr user = db_.users.get(id);
    if (user->id() == actor.id()) {
        throw ConflictError("Нельзя удалить собственную запись");
    }
    db_.users.remove(id);
    remember("Удалён пользователь " + user->login());
}

bool AuthService::ensureDefaultAdmin() {
    if (!db_.users.empty()) {
        return false;
    }
    auto admin = std::make_shared<User>(db_.users.nextId(), kDefaultLogin,
                                        "Администратор системы", model::Role::Admin);
    admin->setPassword(kDefaultPassword, true);
    db_.users.add(admin);
    return true;
}

}  // namespace post::service
