// Базовые средства: SHA-256, деньги, даты, текст, буфер, наблюдатель.
#include <memory>
#include <sstream>
#include <string>
#include <utility>

#include "core/action_log.hpp"
#include "core/date.hpp"
#include "core/errors.hpp"
#include "core/money.hpp"
#include "core/observer.hpp"
#include "core/ring_buffer.hpp"
#include "core/sha256.hpp"
#include "core/text.hpp"
#include "framework.hpp"

using namespace post::core;

TEST(sha256_empty_string) {
    CHECK_EQ(sha256Hex(""),
             "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

TEST(sha256_abc) {
    CHECK_EQ(sha256Hex("abc"),
             "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST(sha256_long_message) {
    CHECK_EQ(sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
             "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}

TEST(password_hash_depends_on_salt) {
    const std::string first = makeSalt();
    const std::string second = makeSalt();
    CHECK(first != second);
    CHECK_EQ(hashPassword("secret1", first), hashPassword("secret1", first));
    CHECK(hashPassword("secret1", first) != hashPassword("secret1", second));
}

TEST(money_parse_and_format) {
    CHECK_EQ(Money::parse("12").kopecks(), 1200);
    CHECK_EQ(Money::parse("12,5").kopecks(), 1250);
    CHECK_EQ(Money::parse("12.05").kopecks(), 1205);
    CHECK_EQ(Money(1250).toString(), "12,50");
    CHECK_EQ(Money(-5).toString(), "-0,05");
}

TEST(money_rejects_bad_input) {
    CHECK_THROWS(Money::parse(""), ValidationError);
    CHECK_THROWS(Money::parse("abc"), ValidationError);
    CHECK_THROWS(Money::parse("-1"), ValidationError);
    CHECK_THROWS(Money::parse("1,234"), ValidationError);
}

TEST(money_arithmetic_and_compare) {
    Money sum(100);
    sum += Money(50);
    CHECK_EQ(sum, Money(150));
    CHECK_EQ(sum - Money(30), Money(120));
    CHECK_EQ(Money(25) * 4, Money(100));
    CHECK(Money(99) < Money(100));
}

TEST(money_percent_rounding) {
    CHECK_EQ(Money(135).percent(50), Money(68));      // 67,5 копейки вверх
    CHECK_EQ(Money(14325).percent(10), Money(1433));  // 1432,5 вверх
    CHECK_EQ(Money(8000).permille(30), Money(240));
}

TEST(money_stream_operators) {
    std::stringstream stream;
    stream << Money(970);
    CHECK_EQ(stream.str(), "9,70");
    Money value;
    stream >> value;
    CHECK_EQ(value, Money(970));
}

TEST(date_parse_both_formats) {
    CHECK_EQ(Date::parse("06.12.2026"), Date::parse("2026-12-06"));
    CHECK_EQ(Date(2026, 12, 6).toString(), "06.12.2026");
    CHECK_EQ(Date(2026, 12, 6).toIso(), "2026-12-06");
}

TEST(date_rejects_invalid) {
    CHECK_THROWS(Date::parse("31.02.2026"), ValidationError);
    CHECK_THROWS(Date::parse("вчера"), ValidationError);
    CHECK_THROWS(Date(2026, 13, 1), ValidationError);
}

TEST(date_difference_and_plus_days) {
    const Date start(2026, 11, 24);
    CHECK_EQ(Date(2026, 12, 6) - start, 12);
    CHECK_EQ(start.plusDays(7), Date(2026, 12, 1));
    CHECK_EQ(Date(2026, 12, 6).firstDayOfMonth(), Date(2026, 12, 1));
    CHECK(start < Date(2026, 12, 1));
}

TEST(date_today_can_be_fixed) {
    Date::fixToday(Date(2026, 12, 6));
    CHECK_EQ(Date::today(), Date(2026, 12, 6));
    Date::releaseToday();
    CHECK(Date::today() != Date());
}

TEST(text_trim_split) {
    CHECK_EQ(text::trim("  почта \t"), "почта");
    const auto parts = text::split("a||b", '|');
    CHECK_EQ(parts.size(), 3u);
    CHECK_EQ(parts[1], "");
}

TEST(text_escape_roundtrip) {
    const std::string source = "ул. A|B \\ дом";
    CHECK(text::escape(source).find('|') == std::string::npos);
    CHECK_EQ(text::unescape(text::escape(source)), source);
}

TEST(text_lower_cyrillic_search) {
    CHECK_EQ(text::toLower("ЁЖИК Abc"), "ёжик abc");
    CHECK(text::containsNoCase("Соколов Павел", "сОКОЛ"));
    CHECK(!text::containsNoCase("Петрова", "сокол"));
}

TEST(text_padding_counts_symbols) {
    CHECK_EQ(text::length("почта"), 5u);
    CHECK_EQ(text::padRight("да", 4), "да  ");
    CHECK_EQ(text::padLeft("да", 4), "  да");
    CHECK_EQ(text::cut("Гринкевич", 5), "Грин…");
}

TEST(ring_buffer_keeps_last_items) {
    RingBuffer<int> buffer(3);
    for (int i = 1; i <= 5; ++i) {
        buffer.push(i);
    }
    CHECK_EQ(buffer.size(), 3u);
    CHECK_EQ(buffer[0], 3);
    CHECK_EQ(buffer[2], 5);
}

TEST(ring_buffer_copy_is_independent) {
    RingBuffer<std::string> first(2);
    first.push("а");
    RingBuffer<std::string> second(first);
    second.push("б");
    CHECK_EQ(first.size(), 1u);
    CHECK_EQ(second.size(), 2u);
    first = second;
    CHECK_EQ(first.size(), 2u);
}

TEST(ring_buffer_move_transfers_memory) {
    RingBuffer<int> first(2);
    first.push(7);
    RingBuffer<int> second(std::move(first));
    CHECK_EQ(second[0], 7);
    RingBuffer<int> third(1);
    third = std::move(second);
    CHECK_EQ(third[0], 7);
}

TEST(ring_buffer_index_out_of_range) {
    RingBuffer<int> buffer(2);
    CHECK(buffer.empty());
    CHECK_THROWS(buffer.at(0), ValidationError);
}

namespace {

struct Counter : IObserver<int> {
    int sum = 0;
    void notify(const int& value) override { sum += value; }
};

}  // namespace

TEST(observer_notifies_subscribers) {
    Subject<int> subject;
    auto first = std::make_shared<Counter>();
    auto second = std::make_shared<Counter>();
    subject.subscribe(first);
    subject.subscribe(second);
    subject.publish(5);
    CHECK_EQ(first->sum, 5);
    CHECK_EQ(second->sum, 5);
}

TEST(observer_drops_destroyed_subscriber) {
    Subject<int> subject;
    auto keep = std::make_shared<Counter>();
    subject.subscribe(keep);
    {
        auto temporary = std::make_shared<Counter>();
        subject.subscribe(temporary);
    }
    subject.publish(1);
    CHECK_EQ(subject.count(), 1u);
}

TEST(action_log_is_single_and_limited) {
    ActionLog& log = ActionLog::instance();
    CHECK(&log == &ActionLog::instance());
    log.clear();
    for (int i = 0; i < 25; ++i) {
        log.add("событие " + std::to_string(i));
    }
    CHECK_EQ(log.recent().size(), ActionLog::kCapacity);
    CHECK_EQ(log.total(), 25u);
    log.clear();
}

TEST(error_codes_and_categories) {
    const ValidationError error("плохо");
    const PostError& base = error;
    CHECK_EQ(base.code(), 2);
    CHECK_EQ(std::string(base.category()), "Ошибка ввода");
    CHECK_EQ(std::string(base.what()), "плохо");
}
