// Работа со строками UTF-8: обрезка, разбор, регистр русских букв, ширина.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace post::core::text {

std::string trim(const std::string& value);
std::vector<std::string> split(const std::string& value, char separator);

// Экранирование символов «|», «\» и перевода строки для записи в файл.
std::string escape(const std::string& value);
std::string unescape(const std::string& value);

std::string toLower(const std::string& value);  // латиница и кириллица
bool containsNoCase(const std::string& value, const std::string& part);
bool isDigits(const std::string& value);

// Число символов (не байтов) в строке UTF-8.
std::size_t length(const std::string& value);
// Усечение до ширины с многоточием и выравнивание пробелами.
std::string cut(const std::string& value, std::size_t width);
std::string padRight(const std::string& value, std::size_t width);
std::string padLeft(const std::string& value, std::size_t width);
std::string repeat(const std::string& value, std::size_t times);

}  // namespace post::core::text
