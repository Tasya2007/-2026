// Запись журнала операций.
#pragma once

#include <string>

#include "core/date.hpp"
#include "core/money.hpp"
#include "model/enums.hpp"
#include "model/record.hpp"

namespace post::model {

class JournalEntry : public Record {
public:
    JournalEntry() = default;
    JournalEntry(int id, const core::Date& date, std::string login, Action action,
                 std::string track, core::Money amount, std::string comment);

    int id() const override { return id_; }
    const core::Date& date() const noexcept { return date_; }
    const std::string& login() const noexcept { return login_; }
    Action action() const noexcept { return action_; }
    const std::string& track() const noexcept { return track_; }
    core::Money amount() const noexcept { return amount_; }
    const std::string& comment() const noexcept { return comment_; }

    std::string serialize() const override;
    void deserialize(const std::string& line) override;

private:
    int id_ = 0;
    core::Date date_;
    std::string login_;
    Action action_ = Action::Accept;
    std::string track_;  // ссылка по трек-номеру переживает удаление отправления
    core::Money amount_;
    std::string comment_;
};

}  // namespace post::model
