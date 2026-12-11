// Собственный каркас тестирования без внешних библиотек.
#pragma once

#include <filesystem>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace post::test {

struct TestCase {
    const char* name;
    void (*body)();
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;  // создаётся при первом обращении
    return tests;
}

// Объект этого типа добавляет тест в список ещё до запуска main().
struct Registrar {
    Registrar(const char* name, void (*body)()) { registry().push_back({name, body}); }
};

struct Failure : std::runtime_error {
    using std::runtime_error::runtime_error;
};

inline void fail(const char* file, int line, const std::string& what) {
    std::ostringstream out;
    out << std::filesystem::path(file).filename().string() << ':' << line << ": " << what;
    throw Failure(out.str());
}

template <typename T>
std::string show(const T& value) {
    if constexpr (requires(std::ostream& out) { out << value; }) {
        std::ostringstream out;
        out << value;
        return out.str();
    } else {
        return "<значение>";
    }
}

// Временный каталог: удаляется, когда тест заканчивается.
class TempDir {
public:
    TempDir() {
        std::random_device random;
        path_ = std::filesystem::temp_directory_path() /
                ("post_test_" + std::to_string(random()) + std::to_string(random()));
        std::filesystem::create_directories(path_);
    }
    ~TempDir() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

}  // namespace post::test

#define TEST(name)                                                       \
    static void name();                                                  \
    static const post::test::Registrar name##_registrar{#name, &name};   \
    static void name()

#define CHECK(...)                                                       \
    do {                                                                 \
        if (!(__VA_ARGS__)) {                                            \
            post::test::fail(__FILE__, __LINE__, "CHECK(" #__VA_ARGS__ ")"); \
        }                                                                \
    } while (false)

#define CHECK_EQ(actual, expected)                                       \
    do {                                                                 \
        const auto& a_ = (actual);                                       \
        const auto& e_ = (expected);                                     \
        if (!(a_ == e_)) {                                               \
            post::test::fail(__FILE__, __LINE__,                         \
                             "CHECK_EQ(" #actual ", " #expected "): " +  \
                                 post::test::show(a_) + " != " +         \
                                 post::test::show(e_));                  \
        }                                                                \
    } while (false)

#define CHECK_THROWS(expression, Type)                                   \
    do {                                                                 \
        bool caught_ = false;                                            \
        try {                                                            \
            (void)(expression);                                          \
        } catch (const Type&) {                                          \
            caught_ = true;                                              \
        }                                                                \
        if (!caught_) {                                                  \
            post::test::fail(__FILE__, __LINE__,                         \
                             "нет исключения " #Type ": " #expression);  \
        }                                                                \
    } while (false)
