// Модель: перечисления, тарифы, сборы, полиморфизм, сериализация, записи.
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "core/errors.hpp"
#include "framework.hpp"
#include "model/customer.hpp"
#include "model/discount.hpp"
#include "model/journal_entry.hpp"
#include "model/mailing.hpp"
#include "model/user.hpp"

using namespace post::model;
using post::core::Date;
using post::core::Money;
using post::core::StorageError;
using post::core::ValidationError;

namespace {

const std::vector<Kind> kAll = {Kind::Letter, Kind::Registered, Kind::Parcel, Kind::Insured,
                                Kind::Express};

Draft draft(Kind kind, int grams) {
    Draft d;
    d.kind = kind;
    d.senderId = 1;
    d.recipientName = "Получатель";
    d.recipientAddress = "Адрес";
    d.weightGrams = grams;
    d.sizeCm = 60;
    d.declared = Money(8000);
    return d;
}

Money fee(const Draft& d) {
    return MailingFactory::create(d)->calculateFee(Tariff::defaults());
}

}  // namespace

TEST(enum_names_roundtrip) {
    CHECK_EQ(parseKind(toString(Kind::Express)), Kind::Express);
    CHECK_EQ(parseStatus(toString(Status::InTransit)), Status::InTransit);
    CHECK_EQ(parseCategory(toString(Category::Corporate)), Category::Corporate);
    CHECK_EQ(parseRole(toString(Role::Chief)), Role::Chief);
    CHECK_EQ(parseAction(toString(Action::Deliver)), Action::Deliver);
}

TEST(enum_unknown_value_rejected) {
    CHECK_THROWS(parseKind("1"), ValidationError);
    CHECK_THROWS(parseStatus(""), ValidationError);
}

TEST(tariff_defaults_and_stream_roundtrip) {
    Tariff tariff = Tariff::defaults();
    CHECK_EQ(tariff.letterBase, Money(110));
    tariff.storageDays = 20;
    std::stringstream stream;
    stream << tariff;
    Tariff loaded;
    stream >> loaded;
    CHECK(!stream.fail());
    CHECK_EQ(loaded.storageDays, 20);
    CHECK_EQ(fieldOrder().size(), 15u);
}

TEST(tariff_rejects_bad_values) {
    Tariff tariff;
    CHECK_THROWS(fields().at("storageDays").set(tariff, "0"), ValidationError);
    CHECK_THROWS(fields().at("letterBase").set(tariff, "-5"), ValidationError);
    std::istringstream broken("unknown=1\n");
    broken >> tariff;
    CHECK(broken.fail());
}

TEST(letter_fee_by_weight_steps) {
    CHECK_EQ(fee(draft(Kind::Letter, 20)), Money(110));
    CHECK_EQ(fee(draft(Kind::Letter, 21)), Money(135));
    CHECK_EQ(fee(draft(Kind::Letter, 45)), Money(160));
    Draft oversize = draft(Kind::Letter, 22);
    oversize.oversize = true;
    CHECK_EQ(fee(oversize), Money(203));
}

TEST(registered_letter_adds_services) {
    Draft d = draft(Kind::Registered, 40);
    CHECK_EQ(fee(d), Money(375));
    d.acknowledgement = true;
    CHECK_EQ(fee(d), Money(505));
}

TEST(parcel_fee_and_fragile) {
    CHECK_EQ(fee(draft(Kind::Parcel, 1000)), Money(450));
    CHECK_EQ(fee(draft(Kind::Parcel, 5100)), Money(1850));
    Draft d = draft(Kind::Parcel, 1400);
    d.fragile = true;
    CHECK_EQ(fee(d), Money(876));
}

TEST(insured_parcel_fee) {
    Draft d = draft(Kind::Insured, 1500);
    CHECK_EQ(fee(d), Money(970));
    d.cashOnDelivery = Money(5000);
    CHECK_EQ(fee(d), Money(1070));
}

TEST(express_parcel_fee_and_storage) {
    const Draft d = draft(Kind::Express, 1500);
    CHECK_EQ(fee(d), Money(2425));
    const Tariff tariff = Tariff::defaults();
    CHECK_EQ(MailingFactory::create(d)->storageDays(tariff), 15);
    CHECK_EQ(MailingFactory::create(Kind::Parcel)->storageDays(tariff), 30);
}

TEST(track_number_check_digit) {
    CHECK_EQ(Mailing::checkDigit("10000001"), 7);
    CHECK_EQ(Mailing::makeTrack(Kind::Letter, 10000001), "LA100000017BY");
    CHECK_EQ(Mailing::makeTrack(Kind::Insured, 10000026), "VV100000269BY");
    CHECK_THROWS(Mailing::checkDigit("123"), ValidationError);
}

TEST(factory_creates_every_kind) {
    for (Kind kind : kAll) {
        CHECK_EQ(MailingFactory::create(kind)->kind(), kind);
    }
}

TEST(polymorphic_fee_through_base) {
    std::vector<std::unique_ptr<Mailing>> list;
    for (Kind kind : kAll) {
        list.push_back(MailingFactory::create(draft(kind, 100)));
    }
    Money total;
    for (const auto& mailing : list) {
        total += mailing->calculateFee(Tariff::defaults());
    }
    // 2,10 + 4,50 + 4,50 + 6,90 + 17,25
    CHECK_EQ(total, Money(3525));
    CHECK(!list[0]->needsSignature());
    CHECK(list[1]->needsSignature());
    CHECK(list[4]->needsSignature());
}

TEST(validate_weight_limits) {
    const Tariff tariff = Tariff::defaults();
    CHECK_THROWS(MailingFactory::create(draft(Kind::Letter, 2001))->validate(tariff),
                 ValidationError);
    MailingFactory::create(draft(Kind::Parcel, 2001))->validate(tariff);
    Draft large = draft(Kind::Parcel, 100);
    large.sizeCm = 121;
    CHECK_THROWS(MailingFactory::create(large)->validate(tariff), ValidationError);
}

TEST(validate_insured_requires_value) {
    const Tariff tariff = Tariff::defaults();
    Draft d = draft(Kind::Insured, 100);
    d.declared = Money(0);
    CHECK_THROWS(MailingFactory::create(d)->validate(tariff), ValidationError);
    d.declared = Money(1000);
    d.cashOnDelivery = Money(1001);
    CHECK_THROWS(MailingFactory::create(d)->validate(tariff), ValidationError);
}

TEST(clone_copies_derived_fields) {
    Draft d = draft(Kind::Express, 100);
    d.guaranteedDays = 2;
    d.cashOnDelivery = Money(100);
    const auto source = MailingFactory::create(d);
    const auto copy = source->clone();
    CHECK_EQ(copy->kind(), Kind::Express);
    CHECK_EQ(copy->toDraft().guaranteedDays, 2);
    CHECK_EQ(copy->toDraft().cashOnDelivery, Money(100));
}

TEST(instance_counter_tracks_objects) {
    const int before = Mailing::instances();
    {
        const auto first = MailingFactory::create(Kind::Letter);
        const auto second = first->clone();
        CHECK_EQ(Mailing::instances(), before + 2);
    }
    CHECK_EQ(Mailing::instances(), before);
}

TEST(mailing_serialization_roundtrip_all_kinds) {
    for (Kind kind : kAll) {
        Draft d = draft(kind, 100);
        d.fragile = true;
        d.oversize = true;
        d.note = "примечание";
        auto source = MailingFactory::create(d);
        source->assignId(3);
        source->setAcceptedOn(Date(2026, 12, 1));
        source->setStatus(Status::Arrived, Date(2026, 12, 4));
        std::ostringstream out;
        out << *source;
        const auto loaded = MailingFactory::fromLine(out.str());
        std::ostringstream again;
        again << *loaded;
        CHECK_EQ(again.str(), out.str());
        CHECK(*loaded == *source);
    }
}

TEST(mailing_escapes_separator) {
    Draft d = draft(Kind::Letter, 10);
    d.recipientName = "A|B";
    d.note = "c\\d";
    auto source = MailingFactory::create(d);
    source->assignId(1);
    std::ostringstream out;
    out << *source;
    const auto loaded = MailingFactory::fromLine(out.str());
    CHECK_EQ(loaded->recipientName(), "A|B");
    CHECK_EQ(loaded->note(), "c\\d");
}

TEST(mailing_broken_line_rejected) {
    CHECK_THROWS(MailingFactory::fromLine("мусор"), StorageError);
    CHECK_THROWS(MailingFactory::fromLine("Посылка|1|x"), StorageError);
    CHECK_THROWS(MailingFactory::fromLine("1|2"), ValidationError);
}

TEST(discounts_by_category) {
    CHECK_EQ(makeDiscount(Category::Regular)->apply(Money(1000)), Money(1000));
    CHECK_EQ(makeDiscount(Category::Preferential)->apply(Money(1000)), Money(800));
    CHECK_EQ(makeDiscount(Category::Corporate)->apply(Money(999)), Money(949));
    CHECK_EQ(makeDiscount(Category::Corporate)->apply(Money(1000)), Money(900));
}

TEST(customer_roundtrip_and_validation) {
    const Customer source(4, "ООО «Вектор»", "+375 17 290-45-12", "г. Минск",
                          Category::Corporate, Date(2026, 9, 7));
    Customer loaded;
    loaded.deserialize(source.serialize());
    CHECK_EQ(loaded.serialize(), source.serialize());
    CHECK(loaded == source);
    CHECK_THROWS(loaded.setPhone("телефон"), ValidationError);
    CHECK_THROWS(loaded.setName("  "), ValidationError);
}

TEST(user_password_and_rules) {
    User user(1, "oper", "Иванова М. С.", Role::Operator);
    user.setPassword("qwerty1", true);
    CHECK(user.checkPassword("qwerty1"));
    CHECK(!user.checkPassword("qwerty2"));
    CHECK(user.serialize().find("qwerty1") == std::string::npos);
    CHECK_THROWS(user.setPassword("short", false), ValidationError);
    CHECK_THROWS(user.setPassword("onlyletters", false), ValidationError);
    CHECK_THROWS(User(2, "a b", "Имя", Role::Admin), ValidationError);
    User loaded;
    loaded.deserialize(user.serialize());
    CHECK(loaded.mustChangePassword());
    CHECK(loaded.checkPassword("qwerty1"));
}

TEST(journal_entry_roundtrip) {
    const JournalEntry source(5, Date(2026, 12, 6), "oper", Action::Remove, "LA100000017BY",
                              Money(-110), "возврат сбора");
    JournalEntry loaded;
    loaded.deserialize(source.serialize());
    CHECK_EQ(loaded.amount(), Money(-110));
    CHECK_EQ(loaded.serialize(), source.serialize());
}
