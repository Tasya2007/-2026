// Шаблон класса «Репозиторий»: хранит записи любого типа, у которого есть id().
#pragma once

#include <algorithm>
#include <concepts>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "core/errors.hpp"

namespace post::data {

// Ограничение шаблона (концепт C++20): у типа должна быть функция id().
template <typename T>
concept HasId = requires(const T& item) {
    { item.id() } -> std::convertible_to<int>;
};

template <HasId T>
class Repository {
public:
    using Ptr = std::shared_ptr<T>;

    void add(Ptr item) { items_.push_back(std::move(item)); }

    // Поиск по номеру; nullptr, если записи нет.
    Ptr find(int id) const {
        auto it = std::find_if(items_.begin(), items_.end(),
                               [id](const Ptr& p) { return p->id() == id; });
        return it == items_.end() ? nullptr : *it;
    }

    // Поиск, при неудаче – исключение.
    Ptr get(int id) const {
        Ptr item = find(id);
        if (!item) {
            throw core::NotFoundError("Запись №" + std::to_string(id) +
                                      " не найдена");
        }
        return item;
    }

    bool remove(int id) {
        auto it = std::remove_if(items_.begin(), items_.end(),
                                 [id](const Ptr& p) { return p->id() == id; });
        bool removed = it != items_.end();
        if (removed) {
            lastId_ = std::max(lastId_, id);  // номер удалённой записи не повторяется
        }
        items_.erase(it, items_.end());
        return removed;
    }

    // Выборка по условию: шаблон метода принимает любой вызываемый объект.
    template <typename Predicate>
    std::vector<Ptr> select(Predicate predicate) const {
        std::vector<Ptr> result;
        std::copy_if(items_.begin(), items_.end(), std::back_inserter(result),
                     predicate);
        return result;
    }

    template <typename Predicate>
    std::size_t count(Predicate predicate) const {
        return static_cast<std::size_t>(
            std::count_if(items_.begin(), items_.end(), predicate));
    }

    // Новый номер на единицу больше наибольшего из выданных за сеанс.
    int nextId() const {
        int maxId = lastId_;
        for (const Ptr& item : items_) {
            maxId = std::max(maxId, item->id());
        }
        return maxId + 1;
    }

    const std::vector<Ptr>& all() const noexcept { return items_; }
    std::size_t size() const noexcept { return items_.size(); }
    bool empty() const noexcept { return items_.empty(); }
    void clear() {
        items_.clear();
        lastId_ = 0;
    }

private:
    std::vector<Ptr> items_;
    int lastId_ = 0;
};

}  // namespace post::data
