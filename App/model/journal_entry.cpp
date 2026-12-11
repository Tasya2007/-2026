#include "model/journal_entry.hpp"

#include <utility>

#include "core/errors.hpp"
#include "core/text.hpp"

namespace post::model {

namespace text = core::text;

JournalEntry::JournalEntry(int id, const core::Date& date, std::string login, Action action,
                           std::string track, core::Money amount, std::string comment)
    : id_(id),
      date_(date),
      login_(std::move(login)),
      action_(action),
      track_(std::move(track)),
      amount_(amount),
      comment_(std::move(comment)) {}

std::string JournalEntry::serialize() const {
    return std::to_string(id_) + '|' + date_.toIso() + '|' + text::escape(login_) + '|' +
           toString(action_) + '|' + text::escape(track_) + '|' +
           std::to_string(amount_.kopecks()) + '|' + text::escape(comment_);
}

void JournalEntry::deserialize(const std::string& line) {
    std::vector<std::string> f = text::split(line, '|');
    if (f.size() != 7 || !text::isDigits(f[0]) || f[0].size() > 9) {
        throw core::StorageError("Повреждена запись журнала");
    }
    // Сумма может быть отрицательной (возврат сбора).
    std::string digits = !f[5].empty() && f[5][0] == '-' ? f[5].substr(1) : f[5];
    if (!text::isDigits(digits) || digits.size() > 12) {
        throw core::StorageError("Неверная сумма в записи журнала");
    }
    *this = JournalEntry(std::stoi(f[0]), core::Date::parse(f[1]), text::unescape(f[2]),
                         parseAction(f[3]), text::unescape(f[4]),
                         core::Money(std::stoll(f[5])), text::unescape(f[6]));
}

}  // namespace post::model
