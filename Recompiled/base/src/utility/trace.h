#pragma once

#include <iostream>
#include <string>
#include <tuple>

// Set once at startup by -console / -log. Tracing and sp_log cost nothing noticeable while it is false.
extern bool g_log_enabled;

struct trace_obj {
    std::string m_func_name;
    bool m_active;
    static inline int m_indent{0};

    trace_obj(const char *func_name) : m_active(g_log_enabled)
    {
        if (m_active) {
            m_func_name = func_name;
            this->enter();
        }
    }

    ~trace_obj()
    {
        if (m_active) {
            this->leave();
        }
    }

private:
    void enter() const;
    void leave() const;
};

#define TRACE(func_name, ...)                                                      \
    trace_obj tr{func_name};                                                       \
    if (g_log_enabled) {                                                           \
        [](auto &&...args) {                                                       \
            const auto t = std::make_tuple(std::forward<decltype(args)>(args)...); \
            constexpr auto N = std::tuple_size<decltype(t)>::value;                \
                                                                                   \
            if constexpr (N != 0) {                                                \
                ((std::cout << ' ' << std::forward<decltype(args)>(args)), ...);   \
            }                                                                      \
                                                                                   \
            std::cout << '\n';                                                     \
        }(__VA_ARGS__);                                                            \
    }
