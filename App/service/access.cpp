#include "service/access.hpp"

#include "core/action_log.hpp"
#include "core/errors.hpp"

namespace post::service {

using model::Role;

bool can(Role role, Permission permission) {
    const bool admin = role == Role::Admin;
    const bool clerk = role == Role::Operator;
    const bool chief = role == Role::Chief;
    switch (permission) {
        case Permission::ViewMailings:
            return true;
        case Permission::AcceptMailing:
        case Permission::ChangeStatus:
        case Permission::EditMailing:
            return clerk;
        case Permission::RemoveMailing:
        case Permission::ViewReports:
        case Permission::EditTariff:
            return chief;
        case Permission::ManageCustomers:
            return clerk || chief;
        case Permission::ViewJournal:
            return admin || chief;
        case Permission::ManageUsers:
        case Permission::Backup:
            return admin;
    }
    return false;
}

void require(const model::User& user, Permission permission) {
    if (!user.active() || !can(user.role(), permission)) {
        throw core::AccessError("Недостаточно прав для этой операции");
    }
}

void changeTariff(data::Database& db, const model::User& actor, const std::string& key,
                  const std::string& value) {
    require(actor, Permission::EditTariff);
    auto it = model::fields().find(key);
    if (it == model::fields().end()) {
        throw core::NotFoundError("Параметр тарифа не найден: " + key);
    }
    model::Tariff changed = db.tariff;
    it->second.set(changed, value);  // при ошибке тариф остаётся прежним
    db.tariff = changed;
    core::ActionLog::instance().add("Изменён тариф " + key + " (" + actor.login() + ")");
}

std::filesystem::path makeBackup(data::Database& db, const model::User& actor,
                                 const std::string& label) {
    require(actor, Permission::Backup);
    std::filesystem::path path = db.backup(label);
    core::ActionLog::instance().add("Резервная копия " + label + " (" + actor.login() + ")");
    return path;
}

}  // namespace post::service
