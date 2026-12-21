#pragma once

// Tiny self-contained test runner (no dependencies). Usage:
//   TEST(Name) { CHECK(x == y); CHECK_EQ(a, b); }
// Build target EBMTests; run by scripts/build.ps1 after every build.

#include <functional>
#include <type_traits>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace test
{
    struct Case
    {
        const char*           name;
        std::function<void()> fn;
    };

    inline std::vector<Case>& Registry()
    {
        static std::vector<Case> cases;
        return cases;
    }

    inline int& Failures()
    {
        static int failures = 0;
        return failures;
    }

    struct Registrar
    {
        Registrar(const char* a_name, std::function<void()> a_fn) { Registry().push_back({ a_name, std::move(a_fn) }); }
    };

    inline void Fail(const char* a_file, int a_line, const std::string& a_msg)
    {
        ++Failures();
        std::cerr << a_file << "(" << a_line << "): FAILED " << a_msg << "\n";
    }

    template <class T>
    std::string Show(const T& a_value)
    {
        if constexpr (std::is_same_v<T, std::u16string>) {
            std::string s;
            for (char16_t c : a_value) {
                if (c == u'\n') {
                    s += "\\n";
                } else if (c == u'\f') {
                    s += "\\f";
                } else if (c < 0x80) {
                    s += static_cast<char>(c);
                } else {
                    s += "?";
                }
            }
            return "u\"" + s + "\"";
        } else if constexpr (requires(std::ostream& o) { o << a_value; }) {
            std::ostringstream o;
            o << a_value;
            return o.str();
        } else {
            return "<value>";
        }
    }
}

#define TEST_CONCAT2(a, b) a##b
#define TEST_CONCAT(a, b) TEST_CONCAT2(a, b)
#define TEST(name)                                                                     \
    static void            name();                                                     \
    static test::Registrar TEST_CONCAT(reg_, name)(#name, name);                       \
    static void            name()

#define CHECK(expr) \
    do { if (!(expr)) test::Fail(__FILE__, __LINE__, #expr); } while (0)

#define CHECK_EQ(a, b)                                                                                     \
    do {                                                                                                   \
        const auto va_ = (a); /* copies: (a) may refer into a temporary */                                \
        const auto vb_ = (b);                                                                              \
        if (!(va_ == vb_)) test::Fail(__FILE__, __LINE__, std::string(#a " == " #b "  (") +               \
                                                              test::Show(va_) + " vs " + test::Show(vb_) + ")"); \
    } while (0)
