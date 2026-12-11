// Перечисления модели и их русские названия (они же пишутся в файлы).
#pragma once

#include <string>

namespace post::model {

enum class Kind { Letter, Registered, Parcel, Insured, Express };
enum class Status { Accepted, InTransit, Arrived, Delivered, Returned };
enum class Category { Regular, Preferential, Corporate };
enum class Role { Admin, Operator, Chief };
enum class Action { Accept, Move, Deliver, Return, Edit, Remove };

// Перегрузка: компилятор выбирает функцию по типу перечисления.
std::string toString(Kind value);
std::string toString(Status value);
std::string toString(Category value);
std::string toString(Role value);
std::string toString(Action value);

// Обратный разбор; неизвестное название – ValidationError.
Kind parseKind(const std::string& text);
Status parseStatus(const std::string& text);
Category parseCategory(const std::string& text);
Role parseRole(const std::string& text);
Action parseAction(const std::string& text);

}  // namespace post::model
