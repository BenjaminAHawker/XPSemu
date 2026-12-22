// Tiny host-side test harness for XPSemu's PS5 layer (tests/ps5). GPL-3.0-or-later.
#pragma once
#include <stdio.h>
#include <string>
#include <vector>

struct Ps5Test {
    const char *name;
    void (*fn)();
};
std::vector<Ps5Test> &Ps5Tests();
extern int g_ps5_failures;

struct Ps5TestAdd {
    Ps5TestAdd(const char *name, void (*fn)()) { Ps5Tests().push_back({ name, fn }); }
};

#define TEST(name)                                         \
    static void name();                                    \
    static Ps5TestAdd name##_add(#name, name);             \
    static void name()

#define CHECK(c)                                                              \
    do {                                                                      \
        if (!(c)) {                                                           \
            fprintf(stderr, "  %s:%d: CHECK(%s)\n", __FILE__, __LINE__, #c);  \
            g_ps5_failures++;                                                 \
        }                                                                     \
    } while (0)

#define CHECK_EQ(a, b)                                                                     \
    do {                                                                                   \
        const auto _a = (a);                                                               \
        const auto _b = (b);                                                               \
        if (!(_a == _b)) {                                                                 \
            fprintf(stderr, "  %s:%d: %s == %s\n    got:      %s\n    expected: %s\n",     \
                    __FILE__, __LINE__, #a, #b, Ps5Show(_a).c_str(), Ps5Show(_b).c_str()); \
            g_ps5_failures++;                                                              \
        }                                                                                  \
    } while (0)

inline std::string Ps5Show(const std::string &s) { return "\"" + s + "\""; }
inline std::string Ps5Show(const char *s) { return Ps5Show(std::string(s ? s : "(null)")); }
inline std::string Ps5Show(long long v) { return std::to_string(v); }
inline std::string Ps5Show(int v) { return std::to_string(v); }
inline std::string Ps5Show(bool v) { return v ? "true" : "false"; }

// A fresh, empty folder for this test (ends with '/'), standing in for /data/xpsemu/.
std::string Ps5TempDir();
