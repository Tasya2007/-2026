// Паттерн «Наблюдатель»: издатель рассылает события подписчикам.
#pragma once

#include <algorithm>
#include <memory>
#include <vector>

namespace post::core {

template <typename Event>
class IObserver {
public:
    virtual ~IObserver() = default;
    virtual void notify(const Event& event) = 0;
};

// Издатель хранит слабые ссылки: подписчик, уничтоженный раньше издателя,
// не мешает освобождению памяти и просто удаляется из списка.
template <typename Event>
class Subject {
public:
    void subscribe(const std::shared_ptr<IObserver<Event>>& observer) {
        observers_.push_back(observer);
    }

    void publish(const Event& event) {
        for (auto& weak : observers_) {
            if (auto observer = weak.lock()) {
                observer->notify(event);
            }
        }
        observers_.erase(std::remove_if(observers_.begin(), observers_.end(),
                                        [](const std::weak_ptr<IObserver<Event>>& w) {
                                            return w.expired();
                                        }),
                         observers_.end());
    }

    std::size_t count() const noexcept { return observers_.size(); }

private:
    std::vector<std::weak_ptr<IObserver<Event>>> observers_;
};

}  // namespace post::core
