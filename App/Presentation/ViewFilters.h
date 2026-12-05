/**************************************************************************************************/
/** @file       ViewFilters.h
 *  @brief      Session-only Card and Activity filters shared by desktop presentations.
 */
/**************************************************************************************************/
#pragma once
#include "../Workspace/DemoWorkspace.h"
#include <algorithm>
#include <cwctype>


/**************************************************************************************************/
/** @namespace  demo::ui
 *  @brief      Non-mutating filter predicates; model identity and ordering remain unchanged.
 */
/**************************************************************************************************/

namespace demo::ui
{
    /** @struct     CardFilter
     *  @brief      Temporary discovery criteria; empty values include all Cards.
     */
    struct CardFilter
    {
        std::wstring query;   /* Title or Notes substring. */
        std::wstring label;   /* Label substring, case insensitive. */
        std::wstring member;  /* Manual member substring, case insensitive. */
        std::wstring boardId; /* Library Board scope, empty for all Boards. */
        int dates{};          /* Any, overdue, today, next seven days, or no due date. */
        int completion{};     /* Any, incomplete, or complete. */


        /** @fn         bool cardCriteria() const
         *  @brief      Whether Card-level narrowing is active.
         */
        bool cardCriteria() const
        {
            return !query.empty() || !label.empty() || !member.empty() || dates || completion;
        }


        /** @fn         bool active() const
         *  @brief      Whether any temporary criterion is active.
         */
        bool active() const
        {
            return cardCriteria() || !boardId.empty();
        }


    };


    /** @fn         bool filterContains(std::wstring value, std::wstring query)
     *  @brief      Case-insensitive substring matching for local authored text.
     */
    inline bool filterContains(std::wstring value, std::wstring query)
    {
        auto lower = [](wchar_t c) {

            return static_cast<wchar_t>(std::towlower(c));
        }; /* Character fold. */

        std::transform(value.begin(), value.end(), value.begin(), lower);
        std::transform(query.begin(), query.end(), query.begin(), lower);

        return value.find(query) != std::wstring::npos;
    }


    /** @fn         bool matchesCard(Card const&, CardFilter const&, std::wstring const&, std::wstring const&)
     *  @brief      Match independent criteria with AND; dates use an exclusive seven-day horizon.
     */
    inline bool matchesCard(Card const& card, CardFilter const& filter, std::wstring const& today, std::wstring const& horizon)
    {
        if (!filterContains(card.title, filter.query) && !filterContains(card.description, filter.query))

            return false;
        auto any = [](std::vector<std::wstring> const& values, std::wstring const& query) {

            return query.empty() || std::any_of(values.begin(), values.end(), [&](auto const& value) {

                       return filterContains(value, query);
                   });

        }; /* Label and member matches can occur anywhere within the stored name. */

        if (!any(card.labels, filter.label) || !any(card.members, filter.member))

            return false;

        if ((filter.completion == 1 && card.completed) || (filter.completion == 2 && !card.completed))

            return false;
        auto due   = card.due.substr(0, 10);   /* Local calendar prefix; optional time is immaterial. */
        bool dated = isValidCalendarDate(due); /* Malformed imported dates do not become scheduled work. */

        if (filter.dates == 1)

            return dated && due < today && !card.completed;

        if (filter.dates == 2)

            return dated && due == today;

        if (filter.dates == 3)

            return dated && due >= today && due < horizon;

        if (filter.dates == 4)

            return card.due.empty();

        return true;
    }


    /** @fn         int activityCategory(std::wstring const& description)
     *  @brief      Classify recorded action prefixes without interpreting words inside authored titles.
     */
    inline int activityCategory(std::wstring const& description)
    {
        auto starts = [&](wchar_t const* prefix) {

            return description.rfind(prefix, 0) == 0;
        }; /* Exact recorded verb. */

        if (starts(L"Created ") || starts(L"Added ") || starts(L"Copied "))

            return 1;

        if (starts(L"Updated ") || starts(L"Edited ") || starts(L"Renamed "))

            return 2;

        if (starts(L"Moved "))

            return 3;

        if (starts(L"Archived ") || starts(L"Deleted ") || starts(L"Restored "))

            return 4;

        return 5;
    }
}
