// Паттерн «Одиночка»: единственный на программу журнал последних действий.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "core/ring_buffer.hpp"

namespace post::core {

class ActionLog {
public:
    static constexpr std::size_t kCapacity = 20;  // сколько событий помнить

    static ActionLog& instance();

    ActionLog(const ActionLog&) = delete;
    ActionLog& operator=(const ActionLog&) = delete;

    void add(const std::string& message);
    std::vector<std::string> recent() const { return entries_.toVector(); }
    std::size_t total() const noexcept { return total_; }
    void clear();

private:
    ActionLog() : entries_(kCapacity) {}

    RingBuffer<std::string> entries_;
    std::size_t total_ = 0;  // всего действий за сеанс
};

}  // namespace post::core
