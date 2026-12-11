#include "data/database.hpp"

#include <fstream>
#include <memory>
#include <sstream>
#include <system_error>

#include "core/errors.hpp"
#include "core/text.hpp"

namespace post::data {

namespace fs = std::filesystem;

namespace {

const char* const kMailings = "mailings.txt";
const char* const kCustomers = "customers.txt";
const char* const kUsers = "users.txt";
const char* const kJournal = "journal.txt";
const char* const kTariff = "tariff.txt";

// Непустые строки файла. Отсутствующий файл считается пустым.
std::vector<std::string> readLines(const fs::path& path) {
    std::vector<std::string> lines;
    if (!fs::exists(path)) {
        return lines;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw core::StorageError("Не удалось открыть файл " + path.filename().string());
    }
    std::string line;
    while (std::getline(in, line)) {
        if (lines.empty() && line.rfind("\xEF\xBB\xBF", 0) == 0) {
            line.erase(0, 3);  // метка UTF-8, которую добавляют редакторы
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (!line.empty()) {
            lines.push_back(line);
        }
    }
    if (in.bad()) {
        throw core::StorageError("Сбой чтения файла " + path.filename().string());
    }
    return lines;
}

std::string warning(const fs::path& path, std::size_t number, const std::string& reason) {
    return path.filename().string() + ", запись " + std::to_string(number) + ": " + reason;
}

// Шаблон функции: загрузка репозитория записей, у которых есть deserialize().
template <typename T>
void loadRecords(const fs::path& path, Repository<T>& repository,
                 std::vector<std::string>& warnings, std::size_t& skipped) {
    repository.clear();
    std::size_t number = 0;
    for (const std::string& line : readLines(path)) {
        ++number;
        try {
            auto item = std::make_shared<T>();
            item->deserialize(line);
            repository.add(item);
        } catch (const core::PostError& e) {
            ++skipped;
            warnings.push_back(warning(path, number, e.what()));
        }
    }
}

template <typename T>
std::string serializeAll(const Repository<T>& repository) {
    std::string content;
    for (const auto& item : repository.all()) {
        content += item->serialize() + '\n';
    }
    return content;
}

// Копия файла с повреждёнными строками, чтобы они не пропали при сохранении.
void keepDamaged(const fs::path& path) {
    std::error_code error;
    fs::copy_file(path, fs::path(path.string() + ".bad"), fs::copy_options::overwrite_existing,
                  error);
}

}  // namespace

Database::Database(fs::path directory) : directory_(std::move(directory)) {}

void Database::load() {
    std::error_code error;
    fs::create_directories(directory_, error);
    if (error) {
        throw core::StorageError("Не удалось создать каталог данных " + directory_.string());
    }
    warnings_.clear();
    skipped_ = 0;

    std::size_t before = 0;
    // Лямбда запоминает копию файла, если при его чтении были пропуски.
    auto check = [this, &before](const char* name) {
        if (skipped_ > before) {
            keepDamaged(directory_ / name);
            before = skipped_;
        }
    };
    loadMailings();
    check(kMailings);
    loadRecords(directory_ / kCustomers, customers, warnings_, skipped_);
    check(kCustomers);
    loadRecords(directory_ / kUsers, users, warnings_, skipped_);
    check(kUsers);
    loadRecords(directory_ / kJournal, journal, warnings_, skipped_);
    check(kJournal);
    loadTariff();
}

void Database::loadMailings() {
    const fs::path path = directory_ / kMailings;
    mailings.clear();
    std::size_t number = 0;
    for (const std::string& line : readLines(path)) {
        ++number;
        try {
            // Вид записан первым полем: фабрика выбирает класс до разбора остальных.
            mailings.add(model::MailingFactory::fromLine(line));
        } catch (const core::PostError& e) {
            ++skipped_;
            warnings_.push_back(warning(path, number, e.what()));
        }
    }
}

void Database::loadTariff() {
    tariff = model::Tariff::defaults();
    const fs::path path = directory_ / kTariff;
    if (!fs::exists(path)) {
        return;
    }
    // Повреждённый тариф прерывает загрузку: иначе суммы были бы неверными.
    const std::string broken = "Повреждён файл тарифов " + path.string();
    std::ifstream in(path);
    if (!in) {
        throw core::StorageError("Не удалось открыть файл тарифов");
    }
    try {
        in >> tariff;
    } catch (const core::ValidationError& e) {
        throw core::StorageError(broken + ": " + e.what());
    }
    if (in.fail()) {
        throw core::StorageError(broken);
    }
}

void Database::writeFile(const fs::path& path, const std::string& content) {
    const fs::path temporary = path.string() + ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out << content;
        out.flush();
        if (!out) {
            throw core::StorageError("Не удалось записать файл " + path.filename().string());
        }
    }  // файл закрыт до переименования
    std::error_code error;
    fs::rename(temporary, path, error);
    if (error) {
        throw core::StorageError("Не удалось заменить файл " + path.filename().string() + ": " +
                                 error.message());
    }
}

void Database::save() const {
    std::error_code error;
    fs::create_directories(directory_, error);

    std::ostringstream mailingText;
    for (const auto& mailing : mailings.all()) {
        mailingText << *mailing << '\n';  // оператор << выбирает поля по виду
    }
    std::ostringstream tariffText;
    tariffText << tariff;

    writeFile(directory_ / kMailings, mailingText.str());
    writeFile(directory_ / kCustomers, serializeAll(customers));
    writeFile(directory_ / kUsers, serializeAll(users));
    writeFile(directory_ / kJournal, serializeAll(journal));
    writeFile(directory_ / kTariff, tariffText.str());
}

fs::path Database::backup(const std::string& label) const {
    save();
    const fs::path target = directory_ / "backups" / label;
    std::error_code error;
    fs::create_directories(target, error);
    for (const char* name : {kMailings, kCustomers, kUsers, kJournal, kTariff}) {
        if (!error) {
            fs::copy_file(directory_ / name, target / name,
                          fs::copy_options::overwrite_existing, error);
        }
    }
    if (error) {
        throw core::StorageError("Не удалось создать резервную копию: " + error.message());
    }
    return target;
}

}  // namespace post::data
