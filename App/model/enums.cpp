#include "model/enums.hpp"

#include <array>

#include "core/errors.hpp"

namespace post::model {

namespace {

// Порядок названий совпадает с порядком значений перечисления.
const std::array<const char*, 5> kKinds = {"Простое письмо", "Заказное письмо", "Посылка",
                                           "Ценная посылка", "Экспресс-посылка"};
const std::array<const char*, 5> kStatuses = {"Принято", "В пути", "Прибыло", "Вручено",
                                              "Возвращено"};
const std::array<const char*, 3> kCategories = {"Обычный", "Льготный", "Корпоративный"};
const std::array<const char*, 3> kRoles = {"Администратор", "Оператор", "Начальник отделения"};
const std::array<const char*, 6> kActions = {"Приём",   "Движение", "Вручение",
                                             "Возврат", "Правка",   "Удаление"};

// Шаблон функции: поиск названия в таблице любого перечисления.
template <typename Enum, std::size_t N>
Enum parse(const std::array<const char*, N>& names, const std::string& text, const char* what) {
    for (std::size_t i = 0; i < N; ++i) {
        if (text == names[i]) {
            return static_cast<Enum>(i);
        }
    }
    throw core::ValidationError(std::string("Неизвестное значение (") + what + "): «" + text + "»");
}

}  // namespace

std::string toString(Kind value) { return kKinds.at(static_cast<std::size_t>(value)); }
std::string toString(Status value) { return kStatuses.at(static_cast<std::size_t>(value)); }
std::string toString(Category value) { return kCategories.at(static_cast<std::size_t>(value)); }
std::string toString(Role value) { return kRoles.at(static_cast<std::size_t>(value)); }
std::string toString(Action value) { return kActions.at(static_cast<std::size_t>(value)); }

Kind parseKind(const std::string& text) { return parse<Kind>(kKinds, text, "вид"); }
Status parseStatus(const std::string& text) { return parse<Status>(kStatuses, text, "статус"); }
Category parseCategory(const std::string& text) {
    return parse<Category>(kCategories, text, "категория");
}
Role parseRole(const std::string& text) { return parse<Role>(kRoles, text, "роль"); }
Action parseAction(const std::string& text) { return parse<Action>(kActions, text, "действие"); }

}  // namespace post::model
