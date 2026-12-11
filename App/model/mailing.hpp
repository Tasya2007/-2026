// Иерархия почтовых отправлений.
//
//   Mailing (абстрактный)
//     ├─ Letter ── RegisteredLetter
//     └─ Parcel ── InsuredParcel ── ExpressParcel
//
// Уровней наследования – до четырёх; чисто виртуальные функции Mailing
// переопределяются в наследниках (полиморфизм).
#pragma once

#include <compare>
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

#include "core/date.hpp"
#include "core/money.hpp"
#include "model/enums.hpp"
#include "model/tariff.hpp"

namespace post::model {

// Набор значений для создания и правки отправления любого вида; лишние
// для данного вида поля игнорируются.
struct Draft {
    Kind kind = Kind::Letter;
    int senderId = 0;
    std::string recipientName;
    std::string recipientAddress;
    int weightGrams = 0;
    core::Money declared;
    bool oversize = false;
    bool acknowledgement = false;
    bool fragile = false;
    int sizeCm = 0;
    core::Money cashOnDelivery;
    int guaranteedDays = 3;
    std::string note;
};

class Mailing {
public:
    virtual ~Mailing() = default;

    // ---- чисто виртуальные функции: у каждого вида своё поведение ----
    virtual Kind kind() const = 0;
    virtual core::Money calculateFee(const Tariff& tariff) const = 0;
    virtual int weightLimit(const Tariff& tariff) const = 0;
    virtual std::unique_ptr<Mailing> clone() const = 0;

    // ---- виртуальные функции с реализацией по умолчанию ----
    virtual bool needsSignature() const { return false; }
    virtual int storageDays(const Tariff& tariff) const;
    virtual void validate(const Tariff& tariff) const;
    virtual void applyDraft(const Draft& draft);
    virtual Draft toDraft() const;
    virtual std::vector<std::string> extraFields() const { return {}; }
    virtual void loadExtra(const std::vector<std::string>& values);
    virtual std::string describeExtra() const { return "–"; }

    // ---- встроенные (inline) функции доступа ----
    int id() const noexcept { return id_; }
    const std::string& track() const noexcept { return track_; }
    int senderId() const noexcept { return senderId_; }
    const std::string& recipientName() const noexcept { return recipientName_; }
    const std::string& recipientAddress() const noexcept { return recipientAddress_; }
    int weightGrams() const noexcept { return weightGrams_; }
    core::Money declared() const noexcept { return declared_; }
    core::Money fee() const noexcept { return fee_; }
    Status status() const noexcept { return status_; }
    const core::Date& acceptedOn() const noexcept { return acceptedOn_; }
    const core::Date& statusOn() const noexcept { return statusOn_; }
    const std::string& operatorLogin() const noexcept { return operatorLogin_; }
    const std::string& note() const noexcept { return note_; }
    std::string kindName() const { return toString(kind()); }

    // ---- изменяющие функции с проверкой значений (инкапсуляция) ----
    void assignId(int id);  // заодно формирует трек-номер
    void setSenderId(int id) noexcept { senderId_ = id; }
    void setRecipient(std::string name, std::string address);
    void setWeight(int grams);
    void setDeclared(core::Money value);
    void setFee(core::Money value) noexcept { fee_ = value; }
    void setStatus(Status status, const core::Date& date) noexcept;
    void setAcceptedOn(const core::Date& date) noexcept { acceptedOn_ = date; }
    void setOperator(std::string login) { operatorLogin_ = std::move(login); }
    void setNote(std::string note) { note_ = std::move(note); }

    // ---- статические члены ----
    static int instances() noexcept { return Counter::alive; }
    static int checkDigit(const std::string& serial);     // контрольная цифра S10
    static std::string makeTrack(Kind kind, int serial);  // «RR100000017BY»

    // ---- операторы сравнения ----
    bool operator==(const Mailing& other) const { return track_ == other.track_; }
    std::strong_ordering operator<=>(const Mailing& other) const;

    // Дружественные операторы потока работают с закрытыми полями.
    friend std::ostream& operator<<(std::ostream& out, const Mailing& mailing);
    friend std::istream& operator>>(std::istream& in, Mailing& mailing);

protected:
    Mailing() = default;
    Mailing(const Mailing&) = default;
    Mailing& operator=(const Mailing&) = default;

    // Общий разбор целого числа и логического значения из файла.
    static int toInt(const std::string& text);
    static bool toBool(const std::string& text);

private:
    int id_ = 0;
    std::string track_;
    int senderId_ = 0;
    std::string recipientName_;
    std::string recipientAddress_;
    int weightGrams_ = 0;
    core::Money declared_;
    core::Money fee_;
    Status status_ = Status::Accepted;
    core::Date acceptedOn_;
    core::Date statusOn_;
    std::string operatorLogin_;
    std::string note_;

    // Счётчик живых объектов: увеличивается и при создании, и при копировании.
    struct Counter {
        inline static int alive = 0;  // статическое поле
        Counter() { ++alive; }
        Counter(const Counter&) { ++alive; }
        ~Counter() { --alive; }
    } counter_;
};

// ---------------------------------------------------------------------
// Письма
class Letter : public Mailing {
public:
    Kind kind() const override { return Kind::Letter; }
    core::Money calculateFee(const Tariff& tariff) const override;
    int weightLimit(const Tariff& tariff) const override;
    std::unique_ptr<Mailing> clone() const override;
    void applyDraft(const Draft& draft) override;
    Draft toDraft() const override;
    std::vector<std::string> extraFields() const override;
    void loadExtra(const std::vector<std::string>& values) override;
    std::string describeExtra() const override;

    bool oversize() const noexcept { return oversize_; }

protected:
    // Сбор за вес и формат без сборов за услуги; нужен наследникам.
    core::Money postageFee(const Tariff& tariff) const;

private:
    bool oversize_ = false;
};

class RegisteredLetter : public Letter {
public:
    Kind kind() const override { return Kind::Registered; }
    core::Money calculateFee(const Tariff& tariff) const override;
    bool needsSignature() const override { return true; }
    std::unique_ptr<Mailing> clone() const override;
    void applyDraft(const Draft& draft) override;
    Draft toDraft() const override;
    std::vector<std::string> extraFields() const override;
    void loadExtra(const std::vector<std::string>& values) override;
    std::string describeExtra() const override;

    bool acknowledgement() const noexcept { return acknowledgement_; }

private:
    bool acknowledgement_ = false;
};

// ---------------------------------------------------------------------
// Посылки
class Parcel : public Mailing {
public:
    Kind kind() const override { return Kind::Parcel; }
    core::Money calculateFee(const Tariff& tariff) const override;
    int weightLimit(const Tariff& tariff) const override;
    std::unique_ptr<Mailing> clone() const override;
    void validate(const Tariff& tariff) const override;
    void applyDraft(const Draft& draft) override;
    Draft toDraft() const override;
    std::vector<std::string> extraFields() const override;
    void loadExtra(const std::vector<std::string>& values) override;
    std::string describeExtra() const override;

    bool fragile() const noexcept { return fragile_; }
    int sizeCm() const noexcept { return sizeCm_; }

protected:
    core::Money postageFee(const Tariff& tariff) const;

private:
    bool fragile_ = false;
    int sizeCm_ = 0;  // сумма трёх измерений
};

class InsuredParcel : public Parcel {
public:
    Kind kind() const override { return Kind::Insured; }
    core::Money calculateFee(const Tariff& tariff) const override;
    bool needsSignature() const override { return true; }
    std::unique_ptr<Mailing> clone() const override;
    void validate(const Tariff& tariff) const override;
    void applyDraft(const Draft& draft) override;
    Draft toDraft() const override;
    std::vector<std::string> extraFields() const override;
    void loadExtra(const std::vector<std::string>& values) override;
    std::string describeExtra() const override;

    core::Money cashOnDelivery() const noexcept { return cashOnDelivery_; }

private:
    core::Money cashOnDelivery_;
};

class ExpressParcel : public InsuredParcel {
public:
    Kind kind() const override { return Kind::Express; }
    core::Money calculateFee(const Tariff& tariff) const override;
    int storageDays(const Tariff& tariff) const override;
    std::unique_ptr<Mailing> clone() const override;
    void applyDraft(const Draft& draft) override;
    Draft toDraft() const override;
    std::vector<std::string> extraFields() const override;
    void loadExtra(const std::vector<std::string>& values) override;
    std::string describeExtra() const override;

    int guaranteedDays() const noexcept { return guaranteedDays_; }

private:
    int guaranteedDays_ = 3;
};

// ---------------------------------------------------------------------
// Паттерн «Фабричный метод»: создание объекта нужного класса по виду.
class MailingFactory {
public:
    static std::unique_ptr<Mailing> create(Kind kind);
    static std::unique_ptr<Mailing> create(const Draft& draft);  // перегрузка
    static std::unique_ptr<Mailing> fromLine(const std::string& line);
};

}  // namespace post::model
