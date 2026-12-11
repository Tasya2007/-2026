// Абстрактный класс записи, умеющей сохранять себя в строку файла.
#pragma once

#include <string>

namespace post::model {

class Record {
public:
    virtual ~Record() = default;

    virtual int id() const = 0;
    virtual std::string serialize() const = 0;
    virtual void deserialize(const std::string& line) = 0;
};

}  // namespace post::model
