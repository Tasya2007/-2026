#include "model/mailing.hpp"

#include <array>
#include <istream>
#include <ostream>
#include <sstream>

#include "core/errors.hpp"
#include "core/text.hpp"

namespace post::model {

using core::Money;
using core::ValidationError;
namespace text = core::text;

namespace {

constexpr int kMaxSizeCm = 120;       // предел суммы трёх измерений посылки
constexpr int kSerialBase = 10000000;  // восьмизначный серийный номер S10

std::string flag(bool value) {
    return value ? "1" : "0";
}

void expectFields(const std::vector<std::string>& values, std::size_t count) {
    if (values.size() != count) {
        throw ValidationError("Неверное число полей вида отправления");
    }
}

// Часть списка полей от начала: поля, добавленные классом-предком.
std::vector<std::string> head(const std::vector<std::string>& values, std::size_t count) {
    if (values.size() < count) {
        throw ValidationError("Неверное число полей вида отправления");
    }
    return {values.begin(), values.begin() + static_cast<std::ptrdiff_t>(count)};
}

}  // namespace

// ---------------------------------------------------------------------
// Mailing: общие правила всех видов

int Mailing::storageDays(const Tariff& tariff) const {
    return tariff.storageDays;
}

void Mailing::validate(const Tariff& tariff) const {
    if (recipientName_.empty() || recipientAddress_.empty()) {
        throw ValidationError("Укажите получателя и адрес доставки");
    }
    if (weightGrams_ <= 0 || weightGrams_ > weightLimit(tariff)) {
        throw ValidationError("Вес должен быть от 1 до " +
                              std::to_string(weightLimit(tariff)) + " г");
    }
    if (declared_ < Money(0) || declared_ > Money(100LL * tariff.maxDeclaredRubles)) {
        throw ValidationError("Объявленная ценность вне допустимых пределов");
    }
}

void Mailing::applyDraft(const Draft& draft) {
    setSenderId(draft.senderId);
    setRecipient(draft.recipientName, draft.recipientAddress);
    setWeight(draft.weightGrams);
    setDeclared(draft.declared);
    setNote(text::trim(draft.note));
}

Draft Mailing::toDraft() const {
    Draft draft;
    draft.kind = kind();
    draft.senderId = senderId_;
    draft.recipientName = recipientName_;
    draft.recipientAddress = recipientAddress_;
    draft.weightGrams = weightGrams_;
    draft.declared = declared_;
    draft.note = note_;
    return draft;
}

void Mailing::loadExtra(const std::vector<std::string>& values) {
    expectFields(values, 0);
}

void Mailing::assignId(int id) {
    id_ = id;
    track_ = makeTrack(kind(), kSerialBase + id);
}

void Mailing::setRecipient(std::string name, std::string address) {
    recipientName_ = text::trim(name);
    recipientAddress_ = text::trim(address);
}

void Mailing::setWeight(int grams) {
    if (grams <= 0) {
        throw ValidationError("Вес должен быть положительным");
    }
    weightGrams_ = grams;
}

void Mailing::setDeclared(core::Money value) {
    if (value < Money(0)) {
        throw ValidationError("Объявленная ценность не может быть отрицательной");
    }
    declared_ = value;
}

void Mailing::setStatus(Status status, const core::Date& date) noexcept {
    status_ = status;
    statusOn_ = date;
}

int Mailing::checkDigit(const std::string& serial) {
    static const std::array<int, 8> weights = {8, 6, 4, 2, 3, 5, 9, 7};  // стандарт S10
    if (serial.size() != weights.size() || !text::isDigits(serial)) {
        throw ValidationError("Серийный номер должен состоять из восьми цифр");
    }
    int sum = 0;
    for (std::size_t i = 0; i < weights.size(); ++i) {
        sum += (serial[i] - '0') * weights[i];
    }
    int digit = 11 - sum % 11;
    if (digit == 10) {
        return 0;
    }
    return digit == 11 ? 5 : digit;
}

std::string Mailing::makeTrack(Kind kind, int serial) {
    static const std::array<const char*, 5> prefixes = {"LA", "RR", "CP", "VV", "EE"};
    std::string digits = std::to_string(serial);
    if (digits.size() < 8) {
        digits.insert(0, 8 - digits.size(), '0');
    }
    return prefixes.at(static_cast<std::size_t>(kind)) + digits +
           std::to_string(checkDigit(digits)) + "BY";
}

std::strong_ordering Mailing::operator<=>(const Mailing& other) const {
    if (auto c = acceptedOn_ <=> other.acceptedOn_; c != 0) {
        return c;
    }
    return id_ <=> other.id_;
}

int Mailing::toInt(const std::string& source) {
    if (!text::isDigits(source) || source.size() > 9) {
        throw ValidationError("Ожидалось целое число: «" + source + "»");
    }
    return std::stoi(source);
}

bool Mailing::toBool(const std::string& source) {
    if (source != "0" && source != "1") {
        throw ValidationError("Ожидался признак 0 или 1: «" + source + "»");
    }
    return source == "1";
}

std::ostream& operator<<(std::ostream& out, const Mailing& m) {
    out << toString(m.kind()) << '|' << m.id_ << '|' << m.track_ << '|' << m.senderId_
        << '|' << text::escape(m.recipientName_) << '|'
        << text::escape(m.recipientAddress_) << '|' << m.weightGrams_ << '|'
        << m.declared_.kopecks() << '|' << m.fee_.kopecks() << '|'
        << toString(m.status_) << '|' << m.acceptedOn_.toIso() << '|'
        << m.statusOn_.toIso() << '|' << text::escape(m.operatorLogin_) << '|'
        << text::escape(m.note_);
    for (const std::string& extra : m.extraFields()) {
        out << '|' << extra;
    }
    return out;
}

std::istream& operator>>(std::istream& in, Mailing& m) {
    std::string line;
    if (!std::getline(in, line)) {
        return in;
    }
    try {
        std::vector<std::string> f = text::split(line, '|');
        if (f.size() < 14 || parseKind(f[0]) != m.kind()) {
            throw ValidationError("Неверная запись отправления");
        }
        m.id_ = Mailing::toInt(f[1]);
        m.track_ = f[2];
        m.senderId_ = Mailing::toInt(f[3]);
        m.recipientName_ = text::unescape(f[4]);
        m.recipientAddress_ = text::unescape(f[5]);
        m.weightGrams_ = Mailing::toInt(f[6]);
        m.declared_ = Money(Mailing::toInt(f[7]));
        m.fee_ = Money(Mailing::toInt(f[8]));
        m.status_ = parseStatus(f[9]);
        m.acceptedOn_ = core::Date::parse(f[10]);
        m.statusOn_ = core::Date::parse(f[11]);
        m.operatorLogin_ = text::unescape(f[12]);
        m.note_ = text::unescape(f[13]);
        m.loadExtra({f.begin() + 14, f.end()});  // поля конкретного вида
    } catch (const core::PostError&) {
        in.setstate(std::ios::failbit);  // ошибка формата – сбой потока
    }
    return in;
}

// ---------------------------------------------------------------------
// Letter

Money Letter::postageFee(const Tariff& tariff) const {
    Money fee = tariff.letterBase;
    if (weightGrams() > 20) {
        int steps = (weightGrams() - 20 + 19) / 20;  // каждые начатые 20 г
        fee += tariff.letterPer20g * steps;
    }
    if (oversize_) {
        fee += fee.percent(tariff.oversizePercent);
    }
    return fee;
}

Money Letter::calculateFee(const Tariff& tariff) const {
    return postageFee(tariff);
}

int Letter::weightLimit(const Tariff& tariff) const {
    return tariff.maxLetterGrams;
}

std::unique_ptr<Mailing> Letter::clone() const {
    return std::make_unique<Letter>(*this);
}

void Letter::applyDraft(const Draft& draft) {
    Mailing::applyDraft(draft);
    oversize_ = draft.oversize;
}

Draft Letter::toDraft() const {
    Draft draft = Mailing::toDraft();
    draft.oversize = oversize_;
    return draft;
}

std::vector<std::string> Letter::extraFields() const {
    return {flag(oversize_)};
}

void Letter::loadExtra(const std::vector<std::string>& values) {
    expectFields(values, 1);
    oversize_ = toBool(values[0]);
}

std::string Letter::describeExtra() const {
    return oversize_ ? "нестандартный формат" : "–";
}

// ---------------------------------------------------------------------
// RegisteredLetter

Money RegisteredLetter::calculateFee(const Tariff& tariff) const {
    Money fee = Letter::calculateFee(tariff) + tariff.registeredFee;
    if (acknowledgement_) {
        fee += tariff.acknowledgementFee;
    }
    return fee;
}

std::unique_ptr<Mailing> RegisteredLetter::clone() const {
    return std::make_unique<RegisteredLetter>(*this);
}

void RegisteredLetter::applyDraft(const Draft& draft) {
    Letter::applyDraft(draft);
    acknowledgement_ = draft.acknowledgement;
}

Draft RegisteredLetter::toDraft() const {
    Draft draft = Letter::toDraft();
    draft.acknowledgement = acknowledgement_;
    return draft;
}

std::vector<std::string> RegisteredLetter::extraFields() const {
    std::vector<std::string> result = Letter::extraFields();
    result.push_back(flag(acknowledgement_));
    return result;
}

void RegisteredLetter::loadExtra(const std::vector<std::string>& values) {
    expectFields(values, 2);
    Letter::loadExtra(head(values, 1));
    acknowledgement_ = toBool(values[1]);
}

std::string RegisteredLetter::describeExtra() const {
    std::string result = oversize() ? "нестандартный формат" : "";
    if (acknowledgement_) {
        result += std::string(result.empty() ? "" : ", ") + "с уведомлением";
    }
    return result.empty() ? "–" : result;
}

// ---------------------------------------------------------------------
// Parcel

Money Parcel::postageFee(const Tariff& tariff) const {
    int kilograms = (weightGrams() + 999) / 1000;  // каждый начатый килограмм
    Money fee = tariff.parcelBase + tariff.parcelPerKg * (kilograms - 1);
    if (fragile_) {
        fee += fee.percent(tariff.fragilePercent);
    }
    return fee;
}

Money Parcel::calculateFee(const Tariff& tariff) const {
    return postageFee(tariff);
}

int Parcel::weightLimit(const Tariff& tariff) const {
    return tariff.maxParcelGrams;
}

std::unique_ptr<Mailing> Parcel::clone() const {
    return std::make_unique<Parcel>(*this);
}

void Parcel::validate(const Tariff& tariff) const {
    Mailing::validate(tariff);
    if (sizeCm_ < 1 || sizeCm_ > kMaxSizeCm) {
        throw ValidationError("Сумма измерений должна быть от 1 до " +
                              std::to_string(kMaxSizeCm) + " см");
    }
}

void Parcel::applyDraft(const Draft& draft) {
    Mailing::applyDraft(draft);
    fragile_ = draft.fragile;
    sizeCm_ = draft.sizeCm;
}

Draft Parcel::toDraft() const {
    Draft draft = Mailing::toDraft();
    draft.fragile = fragile_;
    draft.sizeCm = sizeCm_;
    return draft;
}

std::vector<std::string> Parcel::extraFields() const {
    return {std::to_string(sizeCm_), flag(fragile_)};
}

void Parcel::loadExtra(const std::vector<std::string>& values) {
    expectFields(values, 2);
    sizeCm_ = toInt(values[0]);
    fragile_ = toBool(values[1]);
}

std::string Parcel::describeExtra() const {
    return std::to_string(sizeCm_) + " см" + (fragile_ ? ", хрупкая" : "");
}

// ---------------------------------------------------------------------
// InsuredParcel

Money InsuredParcel::calculateFee(const Tariff& tariff) const {
    return Parcel::calculateFee(tariff) +
           declared().permille(tariff.insurancePermille) +
           cashOnDelivery_.permille(tariff.codPermille);
}

std::unique_ptr<Mailing> InsuredParcel::clone() const {
    return std::make_unique<InsuredParcel>(*this);
}

void InsuredParcel::validate(const Tariff& tariff) const {
    Parcel::validate(tariff);
    if (declared() <= Money(0)) {
        throw ValidationError("Для ценной посылки укажите объявленную ценность");
    }
    if (cashOnDelivery_ > declared()) {
        throw ValidationError("Наложенный платёж не может превышать ценность");
    }
}

void InsuredParcel::applyDraft(const Draft& draft) {
    Parcel::applyDraft(draft);
    cashOnDelivery_ = draft.cashOnDelivery;
}

Draft InsuredParcel::toDraft() const {
    Draft draft = Parcel::toDraft();
    draft.cashOnDelivery = cashOnDelivery_;
    return draft;
}

std::vector<std::string> InsuredParcel::extraFields() const {
    std::vector<std::string> result = Parcel::extraFields();
    result.push_back(std::to_string(cashOnDelivery_.kopecks()));
    return result;
}

void InsuredParcel::loadExtra(const std::vector<std::string>& values) {
    expectFields(values, 3);
    Parcel::loadExtra(head(values, 2));
    cashOnDelivery_ = Money(toInt(values[2]));
}

std::string InsuredParcel::describeExtra() const {
    std::string result = Parcel::describeExtra();
    if (cashOnDelivery_ > Money(0)) {
        result += ", наложенный платёж " + cashOnDelivery_.toString() + " р.";
    }
    return result;
}

// ---------------------------------------------------------------------
// ExpressParcel

Money ExpressParcel::calculateFee(const Tariff& tariff) const {
    Money insured = InsuredParcel::calculateFee(tariff);
    return insured.percent(tariff.expressPercent);
}

int ExpressParcel::storageDays(const Tariff& tariff) const {
    return tariff.storageDays / 2;  // экспресс-отправления хранятся вдвое меньше
}

std::unique_ptr<Mailing> ExpressParcel::clone() const {
    return std::make_unique<ExpressParcel>(*this);
}

void ExpressParcel::applyDraft(const Draft& draft) {
    InsuredParcel::applyDraft(draft);
    guaranteedDays_ = draft.guaranteedDays;
}

Draft ExpressParcel::toDraft() const {
    Draft draft = InsuredParcel::toDraft();
    draft.guaranteedDays = guaranteedDays_;
    return draft;
}

std::vector<std::string> ExpressParcel::extraFields() const {
    std::vector<std::string> result = InsuredParcel::extraFields();
    result.push_back(std::to_string(guaranteedDays_));
    return result;
}

void ExpressParcel::loadExtra(const std::vector<std::string>& values) {
    expectFields(values, 4);
    InsuredParcel::loadExtra(head(values, 3));
    guaranteedDays_ = toInt(values[3]);
}

std::string ExpressParcel::describeExtra() const {
    return InsuredParcel::describeExtra() + ", доставка за " + std::to_string(guaranteedDays_) +
           " дн.";
}

// ---------------------------------------------------------------------
// MailingFactory

std::unique_ptr<Mailing> MailingFactory::create(Kind kind) {
    switch (kind) {
        case Kind::Letter:
            return std::make_unique<Letter>();
        case Kind::Registered:
            return std::make_unique<RegisteredLetter>();
        case Kind::Parcel:
            return std::make_unique<Parcel>();
        case Kind::Insured:
            return std::make_unique<InsuredParcel>();
        case Kind::Express:
            return std::make_unique<ExpressParcel>();
    }
    throw ValidationError("Неизвестный вид отправления");
}

std::unique_ptr<Mailing> MailingFactory::create(const Draft& draft) {
    std::unique_ptr<Mailing> mailing = create(draft.kind);
    mailing->applyDraft(draft);
    return mailing;
}

std::unique_ptr<Mailing> MailingFactory::fromLine(const std::string& line) {
    std::size_t bar = line.find('|');
    if (bar == std::string::npos) {
        throw core::StorageError("Строка отправления без разделителей");
    }
    std::unique_ptr<Mailing> mailing = create(parseKind(line.substr(0, bar)));
    std::istringstream stream(line);
    stream >> *mailing;
    if (stream.fail()) {
        throw core::StorageError("Повреждена запись отправления: " + line);
    }
    return mailing;
}

}  // namespace post::model
