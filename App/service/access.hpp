// Права ролей (таблица 2.2 записки) и операции администратора и начальника.
#pragma once

#include <filesystem>
#include <string>

#include "data/database.hpp"
#include "model/enums.hpp"
#include "model/user.hpp"

namespace post::service {

enum class Permission {
    ViewMailings,
    AcceptMailing,
    ChangeStatus,
    EditMailing,
    RemoveMailing,
    ManageCustomers,
    ViewReports,
    EditTariff,
    ViewJournal,
    ManageUsers,
    Backup
};

bool can(model::Role role, Permission permission);
// Бросает AccessError, если у пользователя нет права.
void require(const model::User& user, Permission permission);

void changeTariff(data::Database& db, const model::User& actor, const std::string& key,
                  const std::string& value);
std::filesystem::path makeBackup(data::Database& db, const model::User& actor,
                                 const std::string& label);

}  // namespace post::service
