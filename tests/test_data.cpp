// Хранилище: репозиторий, файлы, повреждённые строки, резервная копия.
#include <filesystem>
#include <fstream>
#include <memory>

#include "core/errors.hpp"
#include "data/database.hpp"
#include "demo.hpp"
#include "framework.hpp"

namespace fs = std::filesystem;
using post::core::NotFoundError;
using post::core::StorageError;
using post::data::Database;
using post::data::Repository;
using post::test::TempDir;

namespace {

struct Item {
    int number;
    int id() const { return number; }
};

}  // namespace

TEST(repository_add_find_remove) {
    Repository<Item> repository;
    CHECK(repository.empty());
    repository.add(std::make_shared<Item>(Item{1}));
    CHECK_EQ(repository.get(1)->number, 1);
    CHECK(repository.find(2) == nullptr);
    CHECK_THROWS(repository.get(2), NotFoundError);
    CHECK(repository.remove(1));
    CHECK(!repository.remove(1));
}

TEST(repository_select_count_and_ids) {
    Repository<Item> repository;
    for (int i = 1; i <= 5; ++i) {
        repository.add(std::make_shared<Item>(Item{i}));
    }
    auto even = [](const std::shared_ptr<Item>& item) { return item->number % 2 == 0; };
    CHECK_EQ(repository.select(even).size(), 2u);
    CHECK_EQ(repository.count(even), 2u);
    repository.remove(5);
    CHECK_EQ(repository.nextId(), 6);  // номер удалённой записи не повторяется
}

TEST(database_save_and_load) {
    TempDir dir;
    Database source(dir.path());
    post::seedDemo(source);
    source.tariff.storageDays = 25;
    source.save();

    Database loaded(dir.path());
    loaded.load();
    CHECK(loaded.warnings().empty());
    CHECK_EQ(loaded.mailings.size(), 25u);
    CHECK_EQ(loaded.customers.size(), 8u);
    CHECK_EQ(loaded.users.size(), 3u);
    CHECK_EQ(loaded.journal.size(), source.journal.size());
    CHECK_EQ(loaded.tariff.storageDays, 25);
    CHECK_EQ(loaded.mailings.get(3)->recipientName(), "Соколов Игорь Павлович");
}

TEST(database_skips_damaged_lines) {
    TempDir dir;
    Database source(dir.path());
    post::seedDemo(source);
    source.save();
    {
        std::ofstream out(dir.path() / "mailings.txt", std::ios::app);
        out << "мусор без разделителей\n1|2|3\n";
    }
    Database loaded(dir.path());
    loaded.load();
    CHECK_EQ(loaded.mailings.size(), 25u);
    CHECK_EQ(loaded.skipped(), 2u);
    CHECK_EQ(loaded.warnings().size(), 2u);
    CHECK(fs::exists(dir.path() / "mailings.txt.bad"));
}

TEST(database_broken_tariff_stops_loading) {
    TempDir dir;
    {
        std::ofstream out(dir.path() / "tariff.txt");
        out << "letterBase=дорого\n";
    }
    Database db(dir.path());
    CHECK_THROWS(db.load(), StorageError);
}

TEST(database_backup_copies_files) {
    TempDir dir;
    Database db(dir.path());
    post::seedDemo(db);
    const fs::path copy = db.backup("2026-12-06_120000");
    CHECK(fs::exists(copy / "mailings.txt"));
    CHECK(fs::exists(copy / "tariff.txt"));
    CHECK_EQ(fs::file_size(copy / "users.txt"), fs::file_size(dir.path() / "users.txt"));
}
