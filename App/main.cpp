// Автоматизированная система почтового отделения: точка входа.
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

#include "core/date.hpp"
#include "core/errors.hpp"
#include "data/database.hpp"
#include "demo.hpp"
#include "ui/app.hpp"
#include "ui/console.hpp"

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#define IS_TTY(fd) (_isatty(fd) != 0)
#else
#include <unistd.h>
#define IS_TTY(fd) (isatty(fd) != 0)
#endif

namespace {

struct Options {
    std::filesystem::path dataDir = "data";
    bool demo = false;
    bool help = false;
    std::string today;
};

Options parseArguments(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--demo") {
            options.demo = true;
        } else if (arg == "--help" || arg == "-h") {
            options.help = true;
        } else if (arg == "--data" && i + 1 < argc) {
            options.dataDir = argv[++i];
        } else if (arg == "--today" && i + 1 < argc) {
            options.today = argv[++i];
        } else {
            throw post::core::ValidationError("Неизвестный параметр: " + arg);
        }
    }
    return options;
}

void printHelp() {
    std::cout
        << "Использование: post [--data КАТАЛОГ] [--demo] [--today дд.мм.гггг]\n"
           "  --data КАТАЛОГ  каталог файлов данных (по умолчанию ./data)\n"
           "  --demo          заменить данные демонстрационными\n"
           "  --today ДАТА    считать текущей указанную дату\n";
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    try {
        Options options = parseArguments(argc, argv);
        if (options.help) {
            printHelp();
            return 0;
        }
        if (!options.today.empty()) {
            post::core::Date::fixToday(post::core::Date::parse(options.today));
        }
        post::data::Database db(options.dataDir);
        db.load();
        if (options.demo) {
            post::seedDemo(db);
            db.save();
        }
        post::ui::Console console(std::cin, std::cout, IS_TTY(0));
        post::ui::App app(db, console);
        return app.run();
    } catch (const post::core::PostError& e) {
        std::cerr << e.category() << ": " << e.what() << "\n";
        return e.code();
    } catch (const std::exception& e) {
        std::cerr << "Непредвиденная ошибка: " << e.what() << "\n";
        return 100;
    }
}
