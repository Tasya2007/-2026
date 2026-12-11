// Хеш-функция SHA-256 (FIPS 180-4) и хранение паролей с солью.
#pragma once

#include <string>

namespace post::core {

std::string sha256Hex(const std::string& data);  // 64 шестнадцатеричных знака
std::string makeSalt();                          // 16 случайных байтов в hex
// Многократное применение SHA-256 к соли и паролю замедляет перебор.
std::string hashPassword(const std::string& password, const std::string& salt);

}  // namespace post::core
