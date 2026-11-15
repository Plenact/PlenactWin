#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <system_error>
#include <windows.h>

namespace demo::ui
{
    // Keep this catalog aligned with PlenactiOS TodayEncouragement.swift.
    inline constexpr std::array<std::wstring_view, 60> todaySlogans{
        L"small steps today, bringing your plans to life",
        L"a fresh page today, with room for what matters",
        L"begin where you are, and grow from here",
        L"one kind step forward, one brighter day ahead",
        L"breathe in this morning, and begin with hope",
        L"your next chapter starts with one small step",
        L"make a little space for the life you imagine",
        L"let today be a beginning you can believe in",
        L"plant a little hope, and give it time to grow",
        L"bring a brave heart to a brand new page",
        L"a quieter start, a clearer path ahead",
        L"choose one good thing, and begin there today",
        L"your plans take shape in the steps you take",
        L"leave room for wonder in the work of today",
        L"let a small beginning open a new possibility",
        L"build a day that feels a little more like you",
        L"take a deeper breath, then take your next step",
        L"give your hopes a little time on the calendar",
        L"begin gently today, and let momentum follow",
        L"one thoughtful choice can brighten your day",
        L"make today a place where your hopes can grow",
        L"let yesterday rest, and meet today with care",
        L"bring your attention back to what matters now",
        L"your future has room for a small step today",
        L"find a little courage in the next thing you do",
        L"a new morning, a little more room to begin",
        L"turn a little intention into something real",
        L"let your next step be a promise to yourself",
        L"create a little calm, then follow your purpose",
        L"give the life you love a little care today",
        L"begin again today, with patience on your side",
        L"one clear intention, a day of possibilities",
        L"leave a little room for joy along the way",
        L"your hopes deserve a place in today’s plans",
        L"let a gentle reset lead to a meaningful start",
        L"build from this moment, one small choice at a time",
        L"bring your dreams closer with something small",
        L"a little focus today, a little more possibility",
        L"choose a steady pace, and make room to grow",
        L"this day is yours to shape with care",
        L"let the next page hold a little more hope",
        L"begin with what matters, and let that guide you",
        L"give a small idea the chance to become real",
        L"make space for a beginning that feels like you",
        L"follow a little hope into your next step",
        L"you can begin anew without beginning from nothing",
        L"let progress be gentle, and let it be yours",
        L"a little care today can change what comes next",
        L"bring your best hopes into the everyday",
        L"one honest effort, one new reason to believe",
        L"let today hold both purpose and breathing room",
        L"grow a life you love through the things you choose",
        L"a fresh start can be as small as this moment",
        L"give yourself room to try a different path",
        L"begin with a breath, continue with a little courage",
        L"make one small move toward what feels meaningful",
        L"let your plans grow with the person you are becoming",
        L"there is room in this day for a hopeful beginning",
        L"take the next kind step toward a life you love",
        L"close today knowing you gave something good a start"
    };

    inline std::int64_t localDayNumber(SYSTEMTIME date)
    {
        date.wHour = 0;
        date.wMinute = 0;
        date.wSecond = 0;
        date.wMilliseconds = 0;

        FILETIME fileTime{};
        if (!SystemTimeToFileTime(&date, &fileTime)) {
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
                                    "Could not resolve a calendar day for the daily slogan.");
        }

        ULARGE_INTEGER ticks{};
        ticks.LowPart = fileTime.dwLowDateTime;
        ticks.HighPart = fileTime.dwHighDateTime;
        constexpr std::uint64_t ticksPerDay = 864000000000ULL;
        return static_cast<std::int64_t>(ticks.QuadPart / ticksPerDay);
    }

    inline std::wstring_view sloganOn(SYSTEMTIME date)
    {
        SYSTEMTIME anchor{};
        anchor.wYear = 2026;
        anchor.wMonth = 10;
        anchor.wDay = 15;

        auto const days = localDayNumber(date) - localDayNumber(anchor);
        auto const cycle = static_cast<std::int64_t>(todaySlogans.size());
        auto const index = ((days % cycle) + cycle) % cycle;
        return todaySlogans[static_cast<std::size_t>(index)];
    }

    inline std::wstring_view todaySlogan()
    {
        SYSTEMTIME today{};
        GetLocalTime(&today);
        return sloganOn(today);
    }
}
