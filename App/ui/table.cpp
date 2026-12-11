#include "ui/table.hpp"

#include <ostream>

#include "core/text.hpp"

namespace post::ui {

namespace text = core::text;

void Table::print(std::ostream& out) const {
    // Шапка выравнивается по левому краю, числа в строках – по правому.
    auto printRow = [this, &out](const std::vector<std::string>& row, bool header) {
        for (std::size_t i = 0; i < columns_.size(); ++i) {
            const Column& column = columns_[i];
            const std::string cell =
                text::cut(i < row.size() ? row[i] : "", column.width);
            if (i > 0) {
                out << ' ';
            }
            if (column.right && !header) {
                out << text::padLeft(cell, column.width);
            } else if (i + 1 < columns_.size()) {
                out << text::padRight(cell, column.width);
            } else {
                out << cell;  // без пробелов в конце строки
            }
        }
        out << '\n';
    };

    std::vector<std::string> titles;
    std::size_t width = columns_.empty() ? 0 : columns_.size() - 1;
    for (const Column& column : columns_) {
        titles.push_back(column.title);
        width += column.width;
    }
    printRow(titles, true);
    out << text::repeat("─", width) << '\n';
    for (const auto& row : rows_) {
        printRow(row, false);
    }
}

}  // namespace post::ui
