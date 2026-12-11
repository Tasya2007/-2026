// Таблица фиксированной ширины для вывода в консоль.
#pragma once

#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>

namespace post::ui {

struct Column {
    std::string title;
    std::size_t width;
    bool right = false;  // числа выравниваются по правому краю
};

class Table {
public:
    explicit Table(std::vector<Column> columns) : columns_(std::move(columns)) {}

    void add(std::vector<std::string> row) { rows_.push_back(std::move(row)); }
    void print(std::ostream& out) const;
    std::size_t size() const noexcept { return rows_.size(); }

private:
    std::vector<Column> columns_;
    std::vector<std::vector<std::string>> rows_;
};

}  // namespace post::ui
