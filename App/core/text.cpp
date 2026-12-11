#include "core/text.hpp"

#include <algorithm>

namespace post::core::text {

std::string trim(const std::string& value) {
    const char* spaces = " \t\r\n";
    std::size_t first = value.find_first_not_of(spaces);
    if (first == std::string::npos) {
        return "";
    }
    std::size_t last = value.find_last_not_of(spaces);
    return value.substr(first, last - first + 1);
}

std::vector<std::string> split(const std::string& value, char separator) {
    std::vector<std::string> parts;
    std::string part;
    for (char symbol : value) {
        if (symbol == separator) {
            parts.push_back(part);
            part.clear();
        } else {
            part += symbol;
        }
    }
    parts.push_back(part);
    return parts;
}

std::string escape(const std::string& value) {
    std::string result;
    for (char symbol : value) {
        if (symbol == '\\') {
            result += "\\\\";
        } else if (symbol == '|') {
            result += "\\p";  // сам разделитель в файл не попадает
        } else if (symbol == '\n') {
            result += "\\n";
        } else if (symbol != '\r') {
            result += symbol;
        }
    }
    return result;
}

std::string unescape(const std::string& value) {
    std::string result;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 == value.size()) {
            result += value[i];
            continue;
        }
        char next = value[++i];
        result += next == 'p' ? '|' : next == 'n' ? '\n' : next;
    }
    return result;
}

std::string toLower(const std::string& value) {
    std::string result = value;
    for (std::size_t i = 0; i < result.size(); ++i) {
        auto first = static_cast<unsigned char>(result[i]);
        if (first >= 'A' && first <= 'Z') {
            result[i] = static_cast<char>(first - 'A' + 'a');
            continue;
        }
        if (first != 0xD0 || i + 1 == result.size()) {
            continue;
        }
        // Кириллица в UTF-8 занимает два байта.
        auto second = static_cast<unsigned char>(result[i + 1]);
        if (second >= 0x90 && second <= 0x9F) {         // А–П -> а–п
            result[i + 1] = static_cast<char>(second + 0x20);
        } else if (second >= 0xA0 && second <= 0xAF) {  // Р–Я -> р–я
            result[i] = static_cast<char>(0xD1);
            result[i + 1] = static_cast<char>(second - 0x20);
        } else if (second == 0x81) {                    // Ё -> ё
            result[i] = static_cast<char>(0xD1);
            result[i + 1] = static_cast<char>(0x91);
        }
        ++i;
    }
    return result;
}

bool containsNoCase(const std::string& value, const std::string& part) {
    return toLower(value).find(toLower(part)) != std::string::npos;
}

bool isDigits(const std::string& value) {
    return !value.empty() && std::all_of(value.begin(), value.end(),
                                         [](char c) { return c >= '0' && c <= '9'; });
}

std::size_t length(const std::string& value) {
    // Байты продолжения (10xxxxxx) не начинают новый символ.
    return static_cast<std::size_t>(std::count_if(value.begin(), value.end(), [](char c) {
        return (static_cast<unsigned char>(c) & 0xC0) != 0x80;
    }));
}

std::string cut(const std::string& value, std::size_t width) {
    if (length(value) <= width) {
        return value;
    }
    if (width == 0) {
        return "";
    }
    std::size_t symbols = 0;
    std::size_t bytes = 0;
    while (bytes < value.size()) {
        if ((static_cast<unsigned char>(value[bytes]) & 0xC0) != 0x80) {
            if (symbols == width - 1) {
                break;
            }
            ++symbols;
        }
        ++bytes;
    }
    return value.substr(0, bytes) + "…";
}

std::string padRight(const std::string& value, std::size_t width) {
    std::string shown = cut(value, width);
    return shown + std::string(width - length(shown), ' ');
}

std::string padLeft(const std::string& value, std::size_t width) {
    std::string shown = cut(value, width);
    return std::string(width - length(shown), ' ') + shown;
}

std::string repeat(const std::string& value, std::size_t times) {
    std::string result;
    for (std::size_t i = 0; i < times; ++i) {
        result += value;
    }
    return result;
}

}  // namespace post::core::text
