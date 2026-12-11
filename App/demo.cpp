#include "demo.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "core/date.hpp"
#include "core/money.hpp"
#include "model/discount.hpp"

namespace post {

using core::Date;
using core::Money;
using model::Action;
using model::Category;
using model::Kind;
using model::Role;
using model::Status;

namespace {

struct DemoCustomer {
    const char* name;
    const char* phone;
    const char* address;
    Category category;
    int month;
    int day;
};

struct DemoMailing {
    Kind kind;
    int sender;
    const char* recipient;
    const char* address;
    int grams;
    Status status;
    int month;
    int day;
    // Особенности: формат, уведомление, хрупкость, измерения, суммы в рублях.
    bool oversize = false;
    bool acknowledgement = false;
    bool fragile = false;
    int sizeCm = 0;
    int declared = 0;
    int cashOnDelivery = 0;
    const char* note = "";
};

const DemoCustomer kCustomers[] = {
    {"Ковалёв Андрей Петрович", "+375 29 611-24-08", "г. Минск, ул. Гикало, 9-14",
     Category::Regular, 9, 1},
    {"Петрова Ольга Николаевна", "+375 33 342-17-55", "г. Минск, ул. Платонова, 22-7",
     Category::Preferential, 9, 3},
    {"ООО «Вектор»", "+375 17 290-45-12", "г. Минск, пр. Независимости, 58",
     Category::Corporate, 9, 7},
    {"Сидоренко Павел Игоревич", "+375 25 704-93-30", "г. Минск, ул. Якуба Коласа, 41-3",
     Category::Regular, 9, 10},
    {"Жук Наталья Валерьевна", "+375 29 855-06-71", "г. Минск, ул. Сурганова, 5-28",
     Category::Preferential, 9, 14},
    {"ЗАО «Альфа-Трейд»", "+375 17 331-78-20", "г. Минск, ул. Тимирязева, 67",
     Category::Corporate, 9, 18},
    {"Новик Дмитрий Александрович", "+375 44 519-62-04", "г. Минск, ул. Богдановича, 80-52",
     Category::Regular, 9, 22},
    {"ИП Лис Марина Геннадьевна", "+375 29 127-39-86", "г. Минск, ул. Кальварийская, 21",
     Category::Corporate, 9, 28},
};

const DemoMailing kMailings[] = {
    {Kind::Letter, 1, "Гринкевич Анна Юрьевна", "г. Гродно, ул. Ожешко, 17-5", 18,
     Status::Delivered, 10, 9},
    {Kind::Registered, 3, "Белстат, отдел отчётности", "г. Минск, пр. Партизанский, 12", 85,
     Status::Delivered, 10, 10, false, true},
    {Kind::Parcel, 2, "Соколов Игорь Павлович", "г. Брест, ул. Московская, 190", 3200,
     Status::Delivered, 10, 12, false, false, false, 70, 0, 0, "Книги"},
    {Kind::Insured, 4, "Кравчук Светлана Ивановна", "г. Витебск, ул. Ленина, 26-11", 2400,
     Status::Delivered, 10, 15, false, false, false, 60, 297},
    {Kind::Express, 6, "ЗАО «Белагро»", "г. Могилёв, ул. Первомайская, 34", 6500,
     Status::Arrived, 10, 17, false, false, false, 90, 1200},
    {Kind::Letter, 5, "Мазуренко Тамара Петровна", "г. Лида, ул. Соколова, 3-8", 25,
     Status::Returned, 10, 19},
    {Kind::Parcel, 7, "Дубровская Елена Викторовна", "г. Орша, ул. Мира, 15-40", 5100,
     Status::Arrived, 10, 23, false, false, false, 100},
    {Kind::Registered, 1, "Жилинский Владимир Антонович", "г. Слуцк, ул. Копыльская, 7", 40,
     Status::Delivered, 10, 26},
    {Kind::Insured, 4, "Тимошенко Роман Александрович", "г. Гомель, ул. Советская, 48-19", 1800,
     Status::Delivered, 10, 30, false, false, false, 50, 200, 136},
    {Kind::Letter, 2, "Мартынова Нина Фёдоровна", "г. Пинск, ул. Брестская, 61-2", 22,
     Status::Delivered, 11, 3, true},
    {Kind::Parcel, 7, "Романович Игорь Андреевич", "г. Борисов, ул. Гагарина, 70-33", 1400,
     Status::Delivered, 11, 6, false, false, true, 45},
    {Kind::Registered, 8, "Налоговая инспекция по г. Минску", "г. Минск, ул. Советская, 9", 120,
     Status::Delivered, 11, 10, false, true},
    {Kind::Express, 3, "ОАО «Гомельстекло»", "г. Гомель, ул. Гомельская, 25", 4200,
     Status::Delivered, 11, 15, false, false, false, 80, 1000, 250},
    {Kind::Letter, 1, "Иванов Сергей Николаевич", "г. Молодечно, ул. Притыцкого, 4-16", 45,
     Status::Delivered, 11, 18},
    {Kind::Parcel, 5, "Соколов Павел Игоревич", "г. Барановичи, ул. Ленина, 59-71", 2700,
     Status::Arrived, 11, 21, false, false, false, 65},
    {Kind::Insured, 7, "Левченко Марина Олеговна", "г. Жлобин, ул. Карла Маркса, 28-6", 900,
     Status::Arrived, 11, 24, false, false, false, 40, 250},
    {Kind::Registered, 4, "РЭУ Борисовского района", "г. Борисов, ул. Чапаева, 18", 60,
     Status::Returned, 11, 26},
    {Kind::Letter, 1, "Карпович Елена Васильевна", "г. Новополоцк, ул. Молодёжная, 101-9", 12,
     Status::Delivered, 11, 27},
    {Kind::Parcel, 6, "Склад «Полесьеторг» №3", "г. Мозырь, ул. Пролетарская, 114", 14800,
     Status::InTransit, 11, 29, false, false, false, 115},
    {Kind::Express, 8, "ООО «Техносервис»", "г. Солигорск, ул. Козлова, 31", 3300,
     Status::InTransit, 12, 1, false, false, false, 75, 600},
    {Kind::Letter, 2, "Мартынов Алексей Фёдорович", "г. Кобрин, ул. Суворова, 12-45", 30,
     Status::InTransit, 12, 2},
    {Kind::Registered, 7, "Кредитный союз «Сбережения»", "г. Минск, ул. Казинца, 52", 75,
     Status::Accepted, 12, 3, false, true},
    {Kind::Parcel, 4, "Романович Татьяна Андреевна", "г. Светлогорск, м-н Шатилки, 6-24", 2300,
     Status::Accepted, 12, 4, false, false, false, 55},
    {Kind::Insured, 1, "Бондарь Артём Сергеевич", "г. Бобруйск, ул. Минская, 92-3", 1500,
     Status::Accepted, 12, 5, false, false, false, 50, 500, 359},
    {Kind::Letter, 7, "Ковалёва Анастасия Петровна", "г. Полоцк, ул. Гоголя, 8-17", 15,
     Status::Accepted, 12, 6},
};

void addUser(data::Database& db, const char* login, const char* name, Role role,
             const char* password) {
    auto user = std::make_shared<model::User>(db.users.nextId(), login, name, role);
    user->setPassword(password, false);
    db.users.add(user);
}

// Событие журнала: даты у демонстрационных записей прошедшие.
struct Event {
    Date date;
    Action action;
    std::string track;
    Money amount;
    std::string comment;
};

std::string step(Status from, Status to) {
    return toString(from) + " → " + toString(to);
}

}  // namespace

void seedDemo(data::Database& db) {
    db.mailings.clear();
    db.customers.clear();
    db.users.clear();
    db.journal.clear();
    db.tariff = model::Tariff::defaults();

    // Учебные пароли для демонстрации; в рабочей системе их заменяют.
    addUser(db, "admin", "Администратор системы", Role::Admin, "admin123");
    addUser(db, "oper", "Иванова Мария Сергеевна", Role::Operator, "oper123");
    addUser(db, "boss", "Козлова Елена Викторовна", Role::Chief, "boss123");

    for (const DemoCustomer& c : kCustomers) {
        db.customers.add(std::make_shared<model::Customer>(db.customers.nextId(), c.name,
                                                           c.phone, c.address, c.category,
                                                           Date(2026, c.month, c.day)));
    }

    std::vector<Event> events;
    for (const DemoMailing& d : kMailings) {
        model::Draft draft;
        draft.kind = d.kind;
        draft.senderId = d.sender;
        draft.recipientName = d.recipient;
        draft.recipientAddress = d.address;
        draft.weightGrams = d.grams;
        draft.oversize = d.oversize;
        draft.acknowledgement = d.acknowledgement;
        draft.fragile = d.fragile;
        draft.sizeCm = d.sizeCm;
        draft.declared = Money(100LL * d.declared);
        draft.cashOnDelivery = Money(100LL * d.cashOnDelivery);
        draft.note = d.note;

        std::shared_ptr<model::Mailing> mailing = model::MailingFactory::create(draft);
        mailing->validate(db.tariff);
        auto policy = model::makeDiscount(db.customers.get(d.sender)->category());
        const Money fee = policy->apply(mailing->calculateFee(db.tariff));
        mailing->assignId(db.mailings.nextId());
        mailing->setFee(fee);
        mailing->setOperator("oper");
        const Date accepted(2026, d.month, d.day);
        mailing->setAcceptedOn(accepted);
        mailing->setStatus(Status::Accepted, accepted);

        const std::string track = mailing->track();
        events.push_back({accepted, Action::Accept, track, fee,
                          mailing->kindName() + ", " + policy->name()});

        // Движение: отправка через сутки, прибытие через трое, выдача через четверо.
        if (d.status != Status::Accepted) {
            const Date sent = accepted.plusDays(1);
            events.push_back({sent, Action::Move, track, Money(),
                              step(Status::Accepted, Status::InTransit)});
            mailing->setStatus(Status::InTransit, sent);
        }
        if (d.status == Status::Arrived || d.status == Status::Delivered ||
            d.status == Status::Returned) {
            const Date arrived = accepted.plusDays(3);
            events.push_back({arrived, Action::Move, track, Money(),
                              step(Status::InTransit, Status::Arrived)});
            mailing->setStatus(Status::Arrived, arrived);
        }
        if (d.status == Status::Delivered) {
            const Date delivered = accepted.plusDays(4);
            events.push_back({delivered, Action::Deliver, track, draft.cashOnDelivery,
                              step(Status::Arrived, Status::Delivered)});
            mailing->setStatus(Status::Delivered, delivered);
        }
        if (d.status == Status::Returned) {
            // Старое отправление вернули по окончании срока хранения, новое – раньше.
            const Date returned = accepted.plusDays(d.month == 10 ? 34 : 6);
            events.push_back({returned, Action::Return, track, Money(),
                              step(Status::Arrived, Status::Returned)});
            mailing->setStatus(Status::Returned, returned);
        }
        db.mailings.add(mailing);
    }

    std::stable_sort(events.begin(), events.end(),
                     [](const Event& a, const Event& b) { return a.date < b.date; });
    for (const Event& e : events) {
        db.journal.add(std::make_shared<model::JournalEntry>(
            db.journal.nextId(), e.date, "oper", e.action, e.track, e.amount, e.comment));
    }
}

}  // namespace post
