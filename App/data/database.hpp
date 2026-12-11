// Хранилище: репозитории в памяти и текстовые файлы на диске.
#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "data/repository.hpp"
#include "model/customer.hpp"
#include "model/journal_entry.hpp"
#include "model/mailing.hpp"
#include "model/tariff.hpp"
#include "model/user.hpp"

namespace post::data {

class Database {
public:
    explicit Database(std::filesystem::path directory);

    Repository<model::Mailing> mailings;
    Repository<model::Customer> customers;
    Repository<model::User> users;
    Repository<model::JournalEntry> journal;
    model::Tariff tariff;

    void load();  // повреждённые строки пропускаются с предупреждением
    void save() const;
    // Копирует файлы данных в backups/<label> и возвращает путь к копии.
    std::filesystem::path backup(const std::string& label) const;

    const std::filesystem::path& directory() const noexcept { return directory_; }
    const std::vector<std::string>& warnings() const noexcept { return warnings_; }
    std::size_t skipped() const noexcept { return skipped_; }

    // Безопасная запись: сначала временный файл, затем переименование.
    static void writeFile(const std::filesystem::path& path, const std::string& content);

private:
    void loadMailings();
    void loadTariff();

    std::filesystem::path directory_;
    std::vector<std::string> warnings_;
    std::size_t skipped_ = 0;
};

}  // namespace post::data
