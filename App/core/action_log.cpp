#include "core/action_log.hpp"

namespace post::core {

ActionLog& ActionLog::instance() {
    static ActionLog log;
    return log;
}

void ActionLog::add(const std::string& message) {
    entries_.push(message);
    ++total_;
}

void ActionLog::clear() {
    entries_.clear();
    total_ = 0;
}

}  // namespace post::core
