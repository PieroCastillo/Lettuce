/*
Created by @PieroCastillo on 2026-11-29
*/
#ifndef SAMPLES_CONSOLE_HPP
#define SAMPLES_CONSOLE_HPP

#include <format>
#include <string>
#include <string_view>
#include <mutex>
#include <cstdio>
#include <print>
#include <utility>

class Console
{
    struct State
    {
        std::mutex mutex;
        bool statusActive = false;
        bool atLineStart = true;
        int statusLines = 0;

        ~State()
        {
            if (statusActive) {
                std::print("\n");
                std::fflush(stdout);
            }
        }
    };

    static State& state()
    {
        static State instance;
        return instance;
    }

    static void write(std::string_view text)
    {
        std::print("{}", text);

        if (!text.empty())
            state().atLineStart = text.back() == '\n';
    }

    static void finalizeStatus()
    {
        // finalize the dynamic line before writing ordinary output
        auto& s = state();

        if (s.statusActive)
        {
            std::print("\n");
            s.statusActive = false;
            s.statusLines = 0;
            s.atLineStart = true;
        }
    }

    static void updateStatus(std::string msg)
    {
        auto& s = state();

        // keep the status message on a single logical line
        for (char& c : msg) {
            if (c == '\n' || c == '\r')
                c = ' ';
        }

        if (s.statusActive)
            std::print("\r\033[2K");
        else if (!s.atLineStart)
            std::print("\n");

        write(msg);
        s.statusActive = true;
        s.atLineStart = false;

        std::fflush(stdout);
    }

    static void updateStatusLines(std::string msg)
    {
        auto& s = state();

        if (s.statusActive) {
            // Return to the beginning of the status block
            std::print("\r");

            if (s.statusLines > 1)
                std::print("\033[{}A", s.statusLines - 1);

            // Clear every previous status line
            for (int i = 0; i < s.statusLines; ++i) {
                std::print("\033[2K");

                if (i + 1 < s.statusLines)
                    std::print("\033[1B");
            }

            // Return to the first line
            if (s.statusLines > 1)
                std::print("\033[{}A", s.statusLines - 1);

            std::print("\r");
        }
        else if (!s.atLineStart) {
            std::print("\n");
        }

        write(msg);

        s.statusLines = 1;
        for (char c : msg) {
            if (c == '\n')
                ++s.statusLines;
        }

        s.statusActive = true;
        s.atLineStart = false;

        std::fflush(stdout);
    }
public:
    template <typename... Args>
    static void print(std::format_string<Args...> fmt, Args&&... args)
    {
        auto msg = std::format(fmt, std::forward<Args>(args)...);

        auto& s = state();
        std::lock_guard lock(s.mutex);

        finalizeStatus();
        write(msg);

        std::fflush(stdout);
    }

    template <typename... Args>
    static void println(std::format_string<Args...> fmt, Args&&... args)
    {
        auto msg = std::format(fmt, std::forward<Args>(args)...);

        auto& s = state();
        std::lock_guard lock(s.mutex);

        finalizeStatus();
        write(msg);

        if (msg.empty() || msg.back() != '\n') {
            std::print("\n");
            s.atLineStart = true;
        }

        std::fflush(stdout);
    }

    template <typename... Args>
    static void printOnLastLine(std::format_string<Args...> fmt, Args&&... args)
    {
        auto msg = std::format(fmt, std::forward<Args>(args)...);

        auto& s = state();
        std::lock_guard lock(s.mutex);

        updateStatus(std::move(msg));
    }

    template <typename... Args>
    static void printOnLastLines(std::format_string<Args...> fmt, Args&&... args)
    {
        auto msg = std::format(fmt, std::forward<Args>(args)...);

        auto& s = state();
        std::lock_guard lock(s.mutex);

        updateStatusLines(std::move(msg));
    }
};
#endif // SAMPLES_CONSOLE_HPP