#include "model/user.hpp"

#include <algorithm>

#include "core/errors.hpp"
#include "core/sha256.hpp"
#include "core/text.hpp"

namespace post::model {

namespace text = core::text;

namespace {

bool isLatin(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

}  // namespace

User::User(int id, const std::string& login, const std::string& fullName, Role role)
    : id_(id), login_(login), fullName_(text::trim(fullName)), role_(role) {
    validateLogin(login_);
    if (fullName_.empty()) {
        throw core::ValidationError("Укажите ФИО сотрудника");
    }
}

void User::setPassword(const std::string& password, bool mustChange) {
    validatePassword(password);
    salt_ = core::makeSalt();
    hash_ = core::hashPassword(password, salt_);
    mustChange_ = mustChange;
}

bool User::checkPassword(const std::string& password) const {
    return core::hashPassword(password, salt_) == hash_;
}

void User::validateLogin(const std::string& login) {
    bool allowed = std::all_of(login.begin(), login.end(),
                               [](char c) { return isLatin(c) || isDigit(c); });
    if (login.size() < 3 || login.size() > 20 || !allowed) {
        throw core::ValidationError("Логин: от 3 до 20 латинских букв и цифр");
    }
}

void User::validatePassword(const std::string& password) {
    // Только печатные знаки латиницы: такой пароль набирается в любой консоли.
    bool printable = std::all_of(password.begin(), password.end(),
                                 [](char c) { return c > ' ' && c < 127; });
    if (password.size() < 6 || !printable ||
        std::none_of(password.begin(), password.end(), isLatin) ||
        std::none_of(password.begin(), password.end(), isDigit)) {
        throw core::ValidationError(
            "Пароль: не меньше 6 знаков, латинские буквы и цифры без пробелов");
    }
}

std::string User::serialize() const {
    return std::to_string(id_) + '|' + text::escape(login_) + '|' + text::escape(fullName_) +
           '|' + toString(role_) + '|' + salt_ + '|' + hash_ + '|' + (active_ ? "1" : "0") +
           '|' + (mustChange_ ? "1" : "0");
}

void User::deserialize(const std::string& line) {
    std::vector<std::string> f = text::split(line, '|');
    if (f.size() != 8 || !text::isDigits(f[0]) || f[0].size() > 9 || f[4].empty() ||
        f[5].size() != 64 || (f[6] != "0" && f[6] != "1") || (f[7] != "0" && f[7] != "1")) {
        throw core::StorageError("Повреждена запись пользователя");
    }
    User loaded(std::stoi(f[0]), text::unescape(f[1]), text::unescape(f[2]), parseRole(f[3]));
    loaded.salt_ = f[4];
    loaded.hash_ = f[5];
    loaded.active_ = f[6] == "1";
    loaded.mustChange_ = f[7] == "1";
    *this = loaded;
}

}  // namespace post::model
