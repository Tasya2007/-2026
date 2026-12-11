// Меню: список пунктов, цикл выбора и обработка исключений действий.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "ui/console.hpp"

namespace post::ui {

class Menu {
public:
    Menu(Console& console, std::string title, std::string backText = "Назад")
        : console_(console), title_(std::move(title)), backText_(std::move(backText)) {}

    // Невидимые пункты (нет прав) в меню не попадают.
    void add(std::string text, std::function<void()> action, bool visible = true);
    // afterAction вызывается после каждого успешного действия.
    void run(const std::function<void()>& afterAction);

private:
    struct Item {
        std::string text;
        std::function<void()> action;
    };

    Console& console_;
    std::string title_;
    std::string backText_;
    std::vector<Item> items_;
};

}  // namespace post::ui
