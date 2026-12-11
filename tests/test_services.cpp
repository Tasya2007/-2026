// Службы: права, вход, приём, статусы, поиск, сортировка, отчёты.
#include <filesystem>
#include <string>
#include <vector>

#include "core/errors.hpp"
#include "fixtures.hpp"

using namespace post::service;
using post::core::AccessError;
using post::core::ConflictError;
using post::core::Date;
using post::core::Money;
using post::core::ValidationError;
using post::model::Category;
using post::model::Kind;
using post::model::Role;
using post::model::Status;
using post::test::Office;

namespace {

Money sumFees(const std::vector<MailingPtr>& list) {
    Money total;
    for (const auto& mailing : list) {
        total += mailing->fee();
    }
    return total;
}

}  // namespace

TEST(access_rights_by_role) {
    CHECK(can(Role::Operator, Permission::AcceptMailing));
    CHECK(!can(Role::Chief, Permission::AcceptMailing));
    CHECK(can(Role::Chief, Permission::ViewReports));
    CHECK(!can(Role::Admin, Permission::ViewReports));
    CHECK(can(Role::Admin, Permission::ManageUsers));
    CHECK(!can(Role::Operator, Permission::EditTariff));
}

TEST(login_success_and_failure) {
    Office office;
    CHECK_EQ(office.auth.login("oper", "oper123")->role(), Role::Operator);
    CHECK_THROWS(office.auth.login("oper", "oper124"), AccessError);
    CHECK_THROWS(office.auth.login("nobody", "oper123"), AccessError);
}

TEST(login_locks_after_three_attempts) {
    Office office;
    for (int i = 0; i < AuthService::kMaxAttempts; ++i) {
        CHECK_THROWS(office.auth.login("boss", "wrong1"), AccessError);
    }
    CHECK_THROWS(office.auth.login("boss", "boss123"), AccessError);
}

TEST(blocked_user_cannot_login) {
    Office office;
    office.auth.setActive(office.admin(), 2, false);
    CHECK_THROWS(office.auth.login("oper", "oper123"), AccessError);
    office.auth.setActive(office.admin(), 2, true);
    CHECK(office.auth.login("oper", "oper123") != nullptr);
}

TEST(change_password_rules) {
    Office office;
    CHECK_THROWS(office.auth.changePassword(office.oper(), "wrong1", "newpass1"), AccessError);
    CHECK_THROWS(office.auth.changePassword(office.oper(), "oper123", "oper123"),
                 ValidationError);
    CHECK_THROWS(office.auth.changePassword(office.oper(), "oper123", "12345"),
                 ValidationError);
    office.auth.changePassword(office.oper(), "oper123", "newpass1");
    CHECK(office.oper().checkPassword("newpass1"));
}

TEST(admin_manages_users) {
    Office office;
    auto user = office.auth.addUser(office.admin(), "oper2", "Новый Сотрудник",
                                    Role::Operator, "temp123");
    CHECK(user->mustChangePassword());
    CHECK_THROWS(office.auth.addUser(office.admin(), "oper2", "Другой", Role::Chief,
                                     "temp123"),
                 ConflictError);
    CHECK_THROWS(office.auth.addUser(office.oper(), "x123", "Имя", Role::Chief, "temp123"),
                 AccessError);
    office.auth.removeUser(office.admin(), user->id());
    CHECK_EQ(office.db.users.size(), 3u);
}

TEST(admin_cannot_remove_self) {
    Office office;
    CHECK_THROWS(office.auth.removeUser(office.admin(), 1), ConflictError);
    CHECK_THROWS(office.auth.setActive(office.admin(), 1, false), ConflictError);
}

TEST(default_admin_created_once) {
    post::test::TempDir dir;
    post::data::Database db(dir.path());
    AuthService auth(db);
    CHECK(auth.ensureDefaultAdmin());
    CHECK(!auth.ensureDefaultAdmin());
    CHECK(db.users.get(1)->mustChangePassword());
}

TEST(customer_add_update_remove) {
    Office office;
    auto added = office.customers.add(office.oper(), "Тестов Тест", "+375 29 000-00-00",
                                      "г. Минск", Category::Regular);
    CHECK_EQ(added->id(), 9);
    CHECK_THROWS(office.customers.update(office.oper(), 9, "Тестов", "abc", "г. Минск",
                                         Category::Regular),
                 ValidationError);
    CHECK_EQ(office.db.customers.get(9)->name(), "Тестов Тест");  // запись не испорчена
    office.customers.remove(office.oper(), 9);
    CHECK_EQ(office.db.customers.size(), 8u);
}

TEST(customer_with_mailings_not_removed) {
    Office office;
    CHECK_THROWS(office.customers.remove(office.oper(), 1), ConflictError);
    CHECK_THROWS(office.customers.remove(office.admin(), 1), AccessError);
}

TEST(customer_search_and_sort) {
    Office office;
    CHECK_EQ(office.customers.search("ковал").size(), 1u);
    CHECK_EQ(office.customers.byCategory(Category::Corporate).size(), 3u);
    auto list = office.db.customers.all();
    CustomerService::sort(list, CustomerSort::Name, true);
    CHECK(*list.front() < *list.back());
}

TEST(accept_assigns_track_and_fee) {
    Office office;
    const MailingPtr mailing = office.mailings.accept(office.insured(), office.oper());
    CHECK_EQ(mailing->id(), 26);
    CHECK_EQ(mailing->track(), "VV100000269BY");
    CHECK_EQ(mailing->fee(), Money(970));
    CHECK_EQ(mailing->status(), Status::Accepted);
    CHECK_EQ(mailing->operatorLogin(), "oper");
}

TEST(accept_requires_operator) {
    Office office;
    CHECK_THROWS(office.mailings.accept(office.insured(), office.boss()), AccessError);
    CHECK_EQ(office.db.mailings.size(), 25u);
}

TEST(status_transitions_table) {
    CHECK(MailingService::canMove(Status::Accepted, Status::InTransit));
    CHECK(MailingService::canMove(Status::Arrived, Status::Delivered));
    CHECK(!MailingService::canMove(Status::Accepted, Status::Delivered));
    CHECK(!MailingService::canMove(Status::Delivered, Status::Returned));
    CHECK_EQ(MailingService::transitions().size(), 5u);
}

TEST(advance_full_cycle_and_invalid_step) {
    Office office;
    const int id = office.mailings.accept(office.insured(), office.oper())->id();
    CHECK_THROWS(office.mailings.advance(id, Status::Delivered, office.oper()), ConflictError);
    office.mailings.advance(id, Status::InTransit, office.oper());
    office.mailings.advance(id, Status::Arrived, office.oper());
    office.mailings.advance(id, Status::Delivered, office.oper());
    CHECK_EQ(office.db.mailings.get(id)->status(), Status::Delivered);
    CHECK_THROWS(office.mailings.advance(id, Status::Returned, office.oper()), ConflictError);
}

TEST(delivery_records_cash_on_delivery) {
    Office office;
    office.mailings.advance(24, Status::InTransit, office.oper());
    office.mailings.advance(24, Status::Arrived, office.oper());
    office.mailings.advance(24, Status::Delivered, office.oper());
    CHECK_EQ(office.reports.cashDay(Date::today()).cashOnDelivery, Money(35900));
}

TEST(update_only_before_sending) {
    Office office;
    auto draft = office.db.mailings.get(23)->toDraft();
    draft.weightGrams = 3500;
    office.mailings.update(23, draft, office.oper());
    CHECK_EQ(office.db.mailings.get(23)->fee(), Money(1290));
    CHECK_THROWS(office.mailings.update(19, office.db.mailings.get(19)->toDraft(),
                                        office.oper()),
                 ConflictError);
}

TEST(remove_returns_fee_to_journal) {
    Office office;
    const int id = office.mailings.accept(office.insured(), office.oper())->id();
    CHECK_EQ(office.reports.cashDay(Date::today()).total, Money(1080));
    CHECK_THROWS(office.mailings.remove(id, office.oper()), AccessError);
    office.mailings.remove(id, office.boss());
    CHECK(office.db.mailings.find(id) == nullptr);
    const CashDay day = office.reports.cashDay(Date::today());
    CHECK_EQ(day.total, Money(110));
    CHECK_EQ(day.byOperator.at("oper"), Money(110));
}

TEST(search_by_name_address_note) {
    Office office;
    const auto found = office.mailings.search("Соколов");
    CHECK_EQ(found.size(), 3u);
    CHECK_EQ(sumFees(found), Money(1948));
    CHECK_EQ(office.mailings.search("книги").size(), 1u);
    CHECK_EQ(office.mailings.findByTrack("la100000017by")->id(), 1);
}

TEST(filter_by_kind_status_dates) {
    Office office;
    Filter filter;
    filter.kind = Kind::Parcel;
    filter.status = Status::Arrived;
    const auto found = office.mailings.filter(filter);
    CHECK_EQ(found.size(), 2u);
    CHECK_EQ(sumFees(found), Money(2658));
    Filter period;
    period.from = Date(2026, 12, 1);
    period.to = Date(2026, 12, 6);
    CHECK_EQ(office.mailings.filter(period).size(), 6u);
}

TEST(sort_by_keys) {
    Office office;
    auto list = office.db.mailings.all();
    MailingService::sort(list, SortKey::Fee, false);
    CHECK_EQ(list.front()->id(), 5);
    MailingService::sort(list, SortKey::Weight, true);
    CHECK_EQ(list.front()->id(), 18);
    MailingService::sort(list, SortKey::Date, false);
    CHECK_EQ(list.front()->id(), 25);
    CHECK_EQ(MailingService::sortName(SortKey::Weight), "весу");
}

TEST(overdue_list) {
    Office office;
    const auto late = office.mailings.overdue(Date::today());
    CHECK_EQ(late.size(), 2u);
    CHECK_EQ(late[0]->id(), 5);
    CHECK_EQ(late[1]->id(), 7);
    const std::string report = office.reports.renderOverdue(office.boss(), Date::today());
    CHECK(report.find("на 32 дн.") != std::string::npos);
    CHECK(report.find("на 11 дн.") != std::string::npos);
}

TEST(report_period_totals) {
    Office office;
    const auto rows = office.reports.periodRows(Date(2026, 12, 1), Date(2026, 12, 6));
    CHECK_EQ(rows.at(Kind::Letter).count, 2);
    CHECK_EQ(rows.at(Kind::Express).fees, Money(6952));
    const std::string report =
        office.reports.period(office.boss(), Date(2026, 12, 1), Date(2026, 12, 6));
    CHECK(report.find("116,83") != std::string::npos);
    CHECK(report.find("7,2") != std::string::npos);
    CHECK_THROWS(office.reports.periodRows(Date(2026, 12, 6), Date(2026, 12, 1)),
                 ValidationError);
}

TEST(report_cash_day) {
    Office office;
    CHECK_EQ(office.reports.cashDay(Date(2026, 12, 6)).total, Money(110));
    const std::string report = office.reports.cash(office.boss(), Date::today());
    CHECK(report.find("Оператор oper") != std::string::npos);
    CHECK_THROWS(office.reports.cash(office.oper(), Date::today()), AccessError);
}

TEST(report_status_top_and_save) {
    Office office;
    CHECK(office.reports.statusSummary(office.boss()).find("Всего") != std::string::npos);
    const std::string top = office.reports.topCustomers(office.boss(), 5);
    CHECK(top.find("1. ЗАО «Альфа-Трейд»") != std::string::npos);
    const auto path = office.reports.save("top", top);
    CHECK(std::filesystem::exists(path));
    CHECK(path.parent_path() == office.dir.path() / "reports");
}

TEST(demo_data_counts) {
    Office office;
    CHECK_EQ(office.db.users.size(), 3u);
    CHECK_EQ(office.db.customers.size(), 8u);
    CHECK_EQ(office.db.mailings.size(), 25u);
    CHECK_EQ(sumFees(office.db.mailings.all()), Money(51735));
    const auto delivered = office.db.mailings.count(
        [](const MailingPtr& m) { return m->status() == Status::Delivered; });
    CHECK_EQ(delivered, 12u);
}

TEST(tariff_change_by_chief_only) {
    Office office;
    CHECK_THROWS(changeTariff(office.db, office.oper(), "letterBase", "150"), AccessError);
    CHECK_THROWS(changeTariff(office.db, office.boss(), "letterBase", "много"),
                 ValidationError);
    changeTariff(office.db, office.boss(), "letterBase", "150");
    CHECK_EQ(office.db.tariff.letterBase, Money(150));
}
