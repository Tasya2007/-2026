// Демонстрационные данные (параметр запуска --demo).
#pragma once

#include "data/database.hpp"

namespace post {

// Заменяет содержимое базы тремя учётными записями, восемью клиентами,
// двадцатью пятью отправлениями и журналом операций по ним.
void seedDemo(data::Database& db);

}  // namespace post
