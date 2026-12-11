#include "ui/menu.hpp"

#include "core/errors.hpp"

namespace post::ui {

using core::InputClosed;
using core::OperationCancelled;
using core::PostError;

void Menu::add(std::string text, std::function<void()> action, bool visible) {
    if (visible) {
        items_.push_back(Item{std::move(text), std::move(action)});
    }
}

void Menu::run(const std::function<void()>& afterAction) {
    const int count = static_cast<int>(items_.size());
    while (true) {
        console_.title(title_);
        for (std::size_t i = 0; i < items_.size(); ++i) {
            console_.info("  " + std::to_string(i + 1) + ". " + items_[i].text);
        }
        console_.info("  0. " + backText_);

        int choice = 0;
        try {
            choice = console_.readInt("Ваш выбор (0–" + std::to_string(count) + "): ", 0, count);
        } catch (const OperationCancelled&) {
            return;  // «/» в меню означает «назад»
        }
        if (choice == 0) {
            return;
        }
        try {
            items_[static_cast<std::size_t>(choice) - 1].action();
            afterAction();
        } catch (const OperationCancelled&) {
            console_.info("Действие отменено");
        } catch (const InputClosed&) {
            throw;
        } catch (const PostError& e) {
            console_.error(std::string(e.category()) + ": " + e.what());
        }
    }
}

}  // namespace post::ui
