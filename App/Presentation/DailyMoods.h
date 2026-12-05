/**************************************************************************************************/
/** @file       DailyMoods.h
 *  @brief      Local daily appearance preferences, defaults, and schedule selection.
 */
/**************************************************************************************************/
#pragma once
#include <array>
#include <string>
#include <vector>
#include <stdexcept>
#include <sstream>
#include <cwctype>


/**************************************************************************************************/
/** @namespace  demo
 *  @brief      Persisted daily mood values independent of desktop controls.
 */
/**************************************************************************************************/

namespace demo
{

    /** @struct DailyMood
     *  @brief  One editable phase of the local day.
     */
    struct DailyMood
    {

        int startMinute{};                   /* Inclusive local start, measured from midnight. */
        std::wstring firstColor;             /* Opaque upper-left background, #RRGGBB. */
        std::wstring lastColor;              /* Opaque lower-right background, #RRGGBB. */
        std::wstring title;                  /* Window phrase; the Board name remains unchanged. */
        std::vector<std::wstring> subtitles; /* Encouragement choices, stable during each day. */
    };


    /** @struct DailyAppearance
     *  @brief  Automatic schedule or a fixed mood with four editable palettes.
     */
    struct DailyAppearance
    {

        int mode{}; /* Zero follows the day; one through four select a fixed mood. */
        std::array<DailyMood, 4> moods{{{360,
                                         L"#EAD5C5",
                                         L"#B5C9BB",
                                         L"A little space to begin",
                                         {L"begin gently, with what matters to you", L"a small beginning is enough"}},
                                        {600,
                                         L"#DFC5A4",
                                         L"#8DA99C",
                                         L"A calm place, bringing your plans into action",
                                         {L"make room for the things you choose", L"grow a life you love through the things you choose"}},
                                        {1020,
                                         L"#B99585",
                                         L"#788878",
                                         L"Gather your day, leave room for tomorrow",
                                         {L"notice what moved forward today", L"leave a little room to unwind"}},
                                        {1260,
                                         L"#243A3B",
                                         L"#39354C",
                                         L"A quiet place to leave your plans",
                                         {L"tomorrow can wait here for you",
                                          L"leave your plans here, and take a little rest"}}}}; /* Morning, Day, Evening, Night defaults. */
    };


    /** @fn     std::vector<std::wstring> splitMoodSubtitles(std::wstring lines)
     *  @brief  Accepts native TextBox carriage returns, CRLF, and newline-separated subtitles.
     */
    inline std::vector<std::wstring> splitMoodSubtitles(std::wstring lines)
    {

        for (auto& character : lines) {

            if (character == L'\r')
                character = L'\n';
        }

        std::wistringstream stream(lines); /* Normalized editor contents. */
        std::vector<std::wstring> result;  /* Nonempty authored lines in order. */
        std::wstring line;                 /* Current subtitle. */

        while (std::getline(stream, line)) {

            if (!line.empty())
                result.push_back(line);
        }

        return result;
    }


    /** @fn     bool moodColor(std::wstring const& value)
     *  @brief  Checks the supported opaque color notation.
     */
    inline bool moodColor(std::wstring const& value)
    {

        if (value.size() != 7 || value[0] != L'#')

            return false;

        for (size_t i = 1; i < value.size(); ++i) {

            if (!((value[i] >= L'0' && value[i] <= L'9') || (value[i] >= L'a' && value[i] <= L'f')
                  || (value[i] >= L'A' && value[i] <= L'F')))

                return false;
        }

        return true;
    }


    /** @fn     void verifyAppearance(DailyAppearance const& settings)
     *  @brief  Rejects ambiguous schedules, invalid colors, and empty or oversized wording.
     */
    inline void verifyAppearance(DailyAppearance const& settings)
    {

        if (settings.mode < 0 || settings.mode > 4)

            throw std::runtime_error("Choose Follow the day or one of the four moods.");
        int previous = -1; /* Earlier phase must begin before the next phase. */

        for (auto const& mood : settings.moods) {

            if (mood.startMinute < 0 || mood.startMinute >= 1440 || mood.startMinute <= previous)

                throw std::runtime_error("Start times must be in Morning, Day, Evening, Night order.");
            previous = mood.startMinute;

            if (!moodColor(mood.firstColor) || !moodColor(mood.lastColor))

                throw std::runtime_error("Use colors in #RRGGBB format.");

            if (mood.title.empty() || mood.title.size() > 160 || mood.title.find_first_not_of(L" \t\r\n") == std::wstring::npos
                || mood.title.find_first_of(L"\r\n") != std::wstring::npos)

                throw std::runtime_error("Give each mood a single-line title of 1 to 160 characters.");

            if (mood.subtitles.empty() || mood.subtitles.size() > 20)

                throw std::runtime_error("Give each mood 1 to 20 subtitles, one per line.");

            for (auto const& text : mood.subtitles) {

                if (text.empty() || text.size() > 240 || text.find_first_not_of(L" \t\r\n") == std::wstring::npos
                    || text.find_first_of(L"\r\n") != std::wstring::npos)

                    throw std::runtime_error("Each subtitle needs 1 to 240 characters on one line.");
            }
        }
    }


    /** @fn     size_t dailyMoodIndex(DailyAppearance const& settings, int minute)
     *  @brief  Selects the local phase, wrapping the final phase across midnight.
     */
    inline size_t dailyMoodIndex(DailyAppearance const& settings, int minute)
    {

        if (settings.mode)

            return static_cast<size_t>(settings.mode - 1);
        size_t selected = 3; /* Night continues until Morning starts. */

        for (size_t i = 0; i < settings.moods.size(); ++i) {

            if (minute >= settings.moods[i].startMinute)
                selected = i;
        }

        return selected;
    }
}
