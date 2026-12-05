/**************************************************************************************************/
/** @file       DemoWorkspaceTest.cpp
 *  @brief      Model test suite for the Plenact workspace
 *  @details    Exercises the DemoWorkspace model without any UI: slogans, weekday ordering, ISO
 *              work-week titles, fixture decoding, store persistence and compatibility, week-Board
 *              identity, Today List migration, custom-view creation and validation, scheduling,
 *              moves, deletions, and invalid input. Run by Build.ps1 -Test with the fixture path
 */
/**************************************************************************************************/

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

//Library Includes
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

//Project Includes
#include "..\..\App\Workspace\DemoWorkspace.h"
#include "..\..\App\Presentation\TodaySlogan.h"
#include "..\..\App\Presentation\ViewFilters.h"

//Standard Library Includes
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <utility>

using namespace winrt;
using namespace Windows::Data::Json;


//************************************************************************************************//
//                                       PRIVATE COMPONENTS                                       //
//************************************************************************************************//

/**************************************************************************************************/
/** @name       Anonymous namespace (DemoWorkspaceTest.cpp)
 *  @brief      Workspace regression assertion and calendar helpers
 *  @details    Supports model regression assertions and calendar fixtures without launching the desktop interface.
 */
/**************************************************************************************************/

namespace
{
    /**********************************************************************************************/
    /** @fn         void require(bool condition, char const* message)
     *  @brief      Fails the test run when a condition does not hold
     *
     *  @param    [in]  condition   condition that must be true
     *  @param    [in]  message     failure description
     *
     *  @post   throws std::runtime_error carrying the message on failure
     */
    /**********************************************************************************************/
    void require(bool condition, char const* message)
    {
        if (!condition) {

            throw std::runtime_error(message);
        }
    }


    /**********************************************************************************************/
    /** @fn         template<typename Function> void requireFailure(Function const& operation,
     *                                                              char const* message)
     *  @brief      Requires an operation to throw
     *  @details    Accepts hresult_error or std::exception as the expected failure
     *
     *  @param    [in]  operation   callable expected to throw
     *  @param    [in]  message     failure description when it does not
     *
     *  @post   throws std::runtime_error when the operation succeeds unexpectedly
     */
    /**********************************************************************************************/
    template<typename Function>
    void requireFailure(Function const& operation, char const* message)
    {
        try {

            operation();
        } catch (hresult_error const&) {

            return;
        } catch (std::exception const&) {

            return;
        }

        throw std::runtime_error(message);
    }


    /**********************************************************************************************/
    /** @fn         SYSTEMTIME calendarDate(WORD year, WORD month, WORD day, WORD hour = 0)
     *  @brief      Builds a test calendar date
     *
     *  @param    [in]  year    calendar year
     *  @param    [in]  month   calendar month (1-12)
     *  @param    [in]  day     calendar day
     *  @param    [in]  hour    optional hour of day (default 0)
     *
     *  @return   (SYSTEMTIME) date with remaining fields zeroed
     */
    /**********************************************************************************************/
    SYSTEMTIME calendarDate(WORD year, WORD month, WORD day, WORD hour = 0)
    {
        SYSTEMTIME result{}; /* Result accumulated for the caller of this operation */

        result.wYear  = year;
        result.wMonth = month;
        result.wDay   = day;
        result.wHour  = hour;

        return result;
    }
}


//************************************************************************************************//
//                                      FUNCTION DEFINITIONS                                      //
//************************************************************************************************//

// Whole-workspace export regressions share the native fixture runner.
void runUserDataExportTests(std::wstring const& fixturePath);


/**************************************************************************************************/
/** @fn         int wmain(int argc, wchar_t** argv)
 *  @brief      Test program entry point
 *  @details    Runs the complete model test sequence against the fixture passed as the only
 *              argument, printing the first failure; temporary store files are created under the
 *              system temp directory and removed
 *
 *  @param    [in]  argc    argument count; must be 2
 *  @param    [in]  argv    argv[1] is the fixture path
 *
 *  @return   (int) 0 when every test passes, 1 on the first failure
 */
/**************************************************************************************************/
int wmain(int argc, wchar_t** argv)
{
    try {

        require(argc == 2, "Pass the fixture path as the only argument.");
        init_apartment();
        runUserDataExportTests(argv[1]);
        require(demo::ui::sloganOn(calendarDate(2026, 10, 15)) == L"small steps today, bringing your plans to life",
                "The daily slogan must start at the iOS catalog anchor.");
        require(demo::ui::sloganOn(calendarDate(2026, 11, 14, 23)) == L"begin again today, with patience on your side"
                    && demo::ui::sloganOn(calendarDate(2026, 11, 14, 0)) == demo::ui::sloganOn(calendarDate(2026, 11, 14, 23)),
                "The daily slogan must match the iOS sequence and remain stable all day.");
        require(demo::ui::sloganOn(calendarDate(2026, 10, 14)) == demo::ui::todaySlogans.back()
                    && demo::ui::sloganOn(calendarDate(2026, 12, 14)) == demo::ui::todaySlogans.front(),
                "The daily slogan cycle must wrap correctly around its anchor.");
        require(
            demo::weekDayTitles(false)
                    == std::vector<std::wstring>{L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday", L"Sunday"}
                && demo::weekDayTitles(true)
                       == std::vector<std::wstring>{L"Sunday", L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday"},
            "The week-start preference must determine weekday order.");
        require(demo::currentWeekTitle(calendarDate(2026, 11, 15, 23)) == L"11/9-11/15 (WW46)"
                    && demo::currentWeekTitle(calendarDate(2026, 11, 9)) == L"11/9-11/15 (WW46)"
                    && demo::currentWeekTitle(calendarDate(2026, 11, 16)) == L"11/16-11/22 (WW47)",
                "The work-week title must match the requested format and roll over on Monday.");
        require(demo::currentWeekTitle(calendarDate(2026, 11, 1)) == L"10/26-11/1 (WW44)"
                    && demo::currentWeekTitle(calendarDate(2024, 2, 29)) == L"2/26-3/3 (WW9)",
                "Work-week titles must span months and handle leap days.");
        require(demo::currentWeekTitle(calendarDate(2021, 1, 1)) == L"12/28-1/3 (WW53)"
                    && demo::currentWeekTitle(calendarDate(2021, 1, 4)) == L"1/4-1/10 (WW1)"
                    && demo::currentWeekTitle(calendarDate(2025, 12, 29)) == L"12/29-1/4 (WW1)",
                "ISO work-week numbers must use the correct week year at New Year.");
        requireFailure(
            [&] {

                demo::currentWeekTitle(calendarDate(2026, 13, 1));
            },
            "An invalid date must not produce a work-week title.");

        std::ifstream file(argv[1], std::ios::binary);

        require(file.is_open(), "Could not open fixture.");

        /* Serialized workspace document used for decoding or persistence */
        std::string json{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

        auto board = demo::parseWorkspace(json); /* Board record owning the current Lists */

        require(board.title == L"Synthetic board" && board.lists.size() == 1, "Board mismatch.");
        auto const& list = board.lists.at(0); /* List record or identity used to locate the selected content */

        require(list.title == L"Today" && list.cards.size() == 1, "List mismatch.");
        auto const& card = list.cards.at(0); /* Card record being inspected or updated in this operation */

        require(card.title == L"Gym — synthetic sample", "Card title mismatch.");
        require(card.start == L"2026-10-24T07:00:00.000 (America/Chicago)", "Start mismatch.");
        require(card.due == L"2026-10-24", "Due mismatch.");
        require(card.labels.size() == 1 && card.labels[0] == L"Example label", "Label mismatch.");
        require(card.checklists.size() == 1 && card.checklists[0].items.size() == 4, "Checklist mismatch.");
        require(card.checklists[0].items[2].kind == L"Action detail", "Checklist kind mismatch.");

        auto demoBoard   = demo::makeDemoBoard(board); /* Regression fixture for demo Board; independent of the normal user workspace */
        auto renamedWeek = demoBoard;                  /* Regression fixture for renamed Week; independent of the normal user workspace */

        renamedWeek.title              = L"My weekly routine";
        renamedWeek.followsCurrentWeek = false;

        demo::Workspace renamedWeekStore{renamedWeek.id, {renamedWeek}};

        auto appearanceStore = renamedWeekStore; /* Isolated daily appearance persistence and compatibility fixture. */

        demo::DailyAppearance defaults; /* Four phase baseline. */
        demo::verifyAppearance(defaults);
        require(demo::splitMoodSubtitles(L"First\rSecond\r\nThird\n\nFourth")
                    == std::vector<std::wstring>{L"First", L"Second", L"Third", L"Fourth"},
                "Native TextBox and file line endings must preserve individual subtitles.");
        require(demo::dailyMoodIndex(defaults, 0) == 3 && demo::dailyMoodIndex(defaults, 359) == 3
                    && demo::dailyMoodIndex(defaults, 360) == 0 && demo::dailyMoodIndex(defaults, 599) == 0
                    && demo::dailyMoodIndex(defaults, 600) == 1 && demo::dailyMoodIndex(defaults, 1019) == 1
                    && demo::dailyMoodIndex(defaults, 1020) == 2 && demo::dailyMoodIndex(defaults, 1259) == 2
                    && demo::dailyMoodIndex(defaults, 1260) == 3 && demo::dailyMoodIndex(defaults, 1439) == 3,
                "Automatic moods must change at exact boundaries and wrap across midnight.");

        for (int mode = 1; mode <= 4; ++mode) {

            defaults.mode = mode;
            require(demo::dailyMoodIndex(defaults, 0) == static_cast<size_t>(mode - 1)
                        && demo::dailyMoodIndex(defaults, 800) == static_cast<size_t>(mode - 1),
                    "A fixed mood must ignore the clock.");
        }

        appearanceStore.appearance.mode                 = 4;
        appearanceStore.appearance.moods[3].title       = L"A personal quiet place";
        appearanceStore.appearance.moods[3].firstColor  = L"#123aBC";
        appearanceStore.appearance.moods[3].subtitles   = {L"Keep a little space", L"Tomorrow awaits"};
        appearanceStore.appearance.moods[0].startMinute = 330;
        auto appearanceRoundTrip = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(appearanceStore)); /* Saved customization. */

        require(appearanceRoundTrip.appearance.mode == 4 && appearanceRoundTrip.appearance.moods[3].title == L"A personal quiet place"
                    && appearanceRoundTrip.appearance.moods[3].firstColor == L"#123aBC"
                    && appearanceRoundTrip.appearance.moods[3].subtitles.size() == 2
                    && appearanceRoundTrip.appearance.moods[0].startMinute == 330,
                "Mood customizations must round-trip without losing wording or schedule.");
        auto legacyAppearance =
            JsonObject::Parse(to_hstring(demo::serializeWorkspaceStore(appearanceStore))); /* Store from before appearance support. */
        legacyAppearance.Remove(L"daily_appearance");
        auto legacyMoodStore =
            demo::parseWorkspaceStore(to_string(legacyAppearance.Stringify())); /* Defaults migrate without touching Boards. */
        require(legacyMoodStore.appearance.mode == 0 && legacyMoodStore.appearance.moods[0].startMinute == 360
                    && legacyMoodStore.boards.size() == appearanceStore.boards.size(),
                "Older stores must receive default moods and preserve planning data.");
        auto invalidAppearance = appearanceStore; /* Reject bad persisted values before writing. */

        invalidAppearance.appearance.moods[0].firstColor = L"#xyz123";
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(invalidAppearance);
            },
            "Invalid mood colors must fail.");
        invalidAppearance                                 = appearanceStore;
        invalidAppearance.appearance.moods[1].startMinute = invalidAppearance.appearance.moods[0].startMinute;
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(invalidAppearance);
            },
            "Overlapping mood boundaries must fail.");
        invalidAppearance = appearanceStore;
        invalidAppearance.appearance.moods[2].subtitles.clear();
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(invalidAppearance);
            },
            "Empty subtitle sets must fail.");
        legacyAppearance.SetNamedValue(L"daily_appearance", JsonObject());
        requireFailure(
            [&] {

                demo::parseWorkspaceStore(to_string(legacyAppearance.Stringify()));
            },
            "Malformed mood objects must fail explicitly.");

        auto historyStore = renamedWeekStore; /* Isolated old/new history compatibility fixture. */

        historyStore.activity.push_back({demo::createId(), L"2026-12-04 08:00:00", L"Earlier change"});
        historyStore.activity.push_back({demo::createId(),
                                         L"2026-12-04 09:00:00",
                                         L"Moved Card: Example",
                                         {renamedWeek.id, L"deleted-board-id"},
                                         L"Weekly routine · Removed project"});
        const auto historyRoundTrip = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(historyStore)); /* Reload scoped history. */

        require(historyRoundTrip.activity[0].boardIds.empty() && historyRoundTrip.activity[0].boardContext.empty(),
                "Legacy history must remain unassigned rather than inheriting the selected Board.");
        require(historyRoundTrip.activity[1].boardIds == historyStore.activity[1].boardIds
                    && historyRoundTrip.activity[1].boardContext == historyStore.activity[1].boardContext,
                "Cross-board and deleted-Board history context must survive serialization.");
        auto legacyHistory =
            JsonObject::Parse(to_hstring(demo::serializeWorkspaceStore(historyStore))); /* Older store without scope fields. */
        auto legacyEntries = legacyHistory.GetNamedArray(L"activity");                  /* Remove only the new optional metadata. */

        for (auto const& value : legacyEntries) {

            value.GetObject().Remove(L"board_ids");
            value.GetObject().Remove(L"board_context");
        }

        const auto legacyReload = demo::parseWorkspaceStore(to_string(legacyHistory.Stringify())); /* Preserve original action/time/id. */

        require(legacyReload.activity.size() == 2 && legacyReload.activity[1].boardIds.empty()
                    && legacyReload.activity[1].description == historyStore.activity[1].description
                    && legacyReload.activity[1].timestamp == historyStore.activity[1].timestamp
                    && legacyReload.activity[1].id == historyStore.activity[1].id,
                "Pre-scope history must remain readable without fabricating Board membership or losing its original data.");

        require(demo::parseWorkspaceStore(demo::serializeWorkspaceStore(renamedWeekStore)).boards[0].isWeekBoard,
                "Renaming a week Board must preserve its saved week identity.");

        /* Regression fixture for custom View Board; independent of the normal user workspace */
        auto customViewBoard = demo::createBoard(L"View examples");
        /* Regression fixture for first View List; independent of the normal user workspace */
        auto firstViewList = demo::createList(L"First");

        firstViewList.cards.push_back(demo::createCard(L"Shared Card", L"Keep these Notes."));
        firstViewList.cards.push_back(demo::createCard(L"Another Card", L""));

        /* Regression fixture for second View List; independent of the normal user workspace */
        auto secondViewList  = demo::createList(L"Second");
        auto firstViewListId = firstViewList.id; /* Regression fixture for first View List Id; independent of the normal user workspace */
        /* Regression fixture for second View List Id; independent of the normal user workspace */
        auto secondViewListId = secondViewList.id;

        customViewBoard.lists = {firstViewList, secondViewList};

        /* Custom view definition or associated navigation control */
        auto view = demo::createBoardView(customViewBoard, L"Focus", {secondViewListId, firstViewListId});

        auto viewId = view.id; /* Regression fixture for view Id; independent of the normal user workspace */

        customViewBoard.views.push_back(std::move(view));
        require(!customViewBoard.isWeekBoard && demo::viewListIndices(customViewBoard, viewId) == std::vector<std::size_t>{1, 0},
                "Custom views must select only their referenced Lists in the saved order.");
        customViewBoard.lists[0].title = L"Renamed First";
        demo::moveList(customViewBoard, 0, 2);
        require(demo::viewListIndices(customViewBoard, viewId) == std::vector<std::size_t>{0, 1},
                "Renaming or reordering source Lists must not break custom view identity.");

        /* Regression fixture for source Index; independent of the normal user workspace */
        auto sourceIndex = demo::viewListIndices(customViewBoard, viewId)[1];

        demo::moveCard(customViewBoard, sourceIndex, 0, sourceIndex, 2);
        require(customViewBoard.lists[sourceIndex].cards.back().title == L"Shared Card"
                    && customViewBoard.lists[sourceIndex].cards.back().description == L"Keep these Notes.",
                "Custom views must resolve the same source Card order and details as Plans.");
        customViewBoard.lists[sourceIndex].cards.push_back(demo::createCard(L"Added", L""));
        demo::deleteCard(customViewBoard, firstViewListId, customViewBoard.lists[sourceIndex].cards.front().id);

        demo::Workspace customViewStore{customViewBoard.id, {customViewBoard, demoBoard}};
        /* Regression fixture for restored Views; independent of the normal user workspace */
        auto restoredViews = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(customViewStore));

        require(restoredViews.boards[0].views[0].id == viewId && restoredViews.boards[0].views[0].title == L"Focus"
                    && demo::viewListIndices(restoredViews.boards[0], viewId) == std::vector<std::size_t>{0, 1}
                    && restoredViews.boards[0].lists[1].cards.size() == 2
                    && restoredViews.boards[0].lists[1].cards[0].title == L"Shared Card" && restoredViews.boards[1].views.empty(),
                "Board-specific views and shared Card changes must survive persistence "
                "without adding views to other Boards.");
        requireFailure(
            [&] {

                demo::createBoardView(customViewBoard, L"focus", {firstViewListId});
            },
            "Duplicate view names must fail without case sensitivity.");
        requireFailure(
            [&] {

                demo::createBoardView(customViewBoard, L"Plans", {firstViewListId});
            },
            "Built-in view names must not be reused.");
        requireFailure(
            [&] {

                demo::createBoardView(customViewBoard, L" ", {firstViewListId});
            },
            "Blank view names must fail.");
        requireFailure(
            [&] {

                demo::createBoardView(customViewBoard, L"Empty", {});
            },
            "A custom view must select at least one List.");
        requireFailure(
            [&] {

                demo::createBoardView(customViewBoard, L"Duplicate Lists", {firstViewListId, firstViewListId});
            },
            "Repeated List references must fail.");
        requireFailure(
            [&] {

                demo::createBoardView(customViewBoard, L"Other Board", {demoBoard.lists[0].id});
            },
            "A view must not reference another Board's Lists.");
        requireFailure(
            [&] {

                demo::createBoardView(demoBoard, L"Week custom", {demoBoard.lists[0].id});
            },
            "Week Boards must not create non-week custom views.");
        requireFailure(
            [&] {

                demo::viewListIndices(demoBoard, viewId);
            },
            "A custom view must not resolve on another Board.");

        auto invalidViewStore = restoredViews; /* Regression fixture for invalid View Store; independent of the normal user workspace */

        invalidViewStore.boards[0].views[0].listIds.push_back(L"missing-list");
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(invalidViewStore);
            },
            "Invalid persisted view references must fail explicitly.");

        /* Regression fixture for legacy View Store; independent of the normal user workspace */
        auto legacyViewStore = JsonObject::Parse(to_hstring(demo::serializeWorkspaceStore(customViewStore)));

        /* Current value from legacyViewStore.GetNamedArray(L"boards"); iteration preserves collection order */
        for (auto const& value : legacyViewStore.GetNamedArray(L"boards")) {

            value.GetObject().Remove(L"is_week_board");
            value.GetObject().Remove(L"views");
        }

        /* Regression fixture for loaded Legacy Views; independent of the normal user workspace */
        auto loadedLegacyViews = demo::parseWorkspaceStore(to_string(legacyViewStore.Stringify()));

        require(!loadedLegacyViews.boards[0].isWeekBoard && loadedLegacyViews.boards[0].views.empty()
                    && loadedLegacyViews.boards[1].isWeekBoard,
                "Older stores must infer existing automatic week identity and default to no custom views.");
        require(board.lists.size() == 1, "The fixture Board must remain unchanged.");
        require(demoBoard.lists.size() == 12 && demoBoard.lists[0].cards[0].id == card.id,
                "The demo must preserve fixture membership and add sample Lists.");
        require(!demoBoard.lists[1].cards.empty() && !demoBoard.lists[1].cards[0].checklists.empty(),
                "The additional sample Cards must include usable detail.");
        require(demoBoard.lists[5].title == L"Monday" && demoBoard.lists[11].title == L"Sunday" && demoBoard.lists[5].cards.size() == 3
                    && demoBoard.lists[11].cards.size() == 3,
                "The demo must add Cards to all seven weekday Lists.");

        auto migratedBoard = board; /* Regression fixture for migrated Board; independent of the normal user workspace */

        require(demo::ensureDemoWeekLists(migratedBoard) && migratedBoard.lists.size() == 8 && !demo::ensureDemoWeekLists(migratedBoard)
                    && migratedBoard.lists.size() == 8,
                "Adding weekday sample Lists to an older Board must be additive and idempotent.");

        auto customizedBoard = board; /* Regression fixture for customized Board; independent of the normal user workspace */
        /* Regression fixture for personal Monday; independent of the normal user workspace */
        auto personalMonday   = demo::createList(L"Monday");
        auto personalMondayId = personalMonday.id; /* Regression fixture for personal Monday Id; independent of the normal user workspace */

        personalMonday.cards.push_back(demo::createCard(L"My Monday plan", L"Keep this content."));
        customizedBoard.lists.push_back(std::move(personalMonday));
        require(demo::ensureDemoWeekLists(customizedBoard), "Missing sample weekdays must be added alongside user Lists.");

        /* Regression fixture for preserved Monday; independent of the normal user workspace */
        auto preservedMonday = std::find_if(customizedBoard.lists.begin(), customizedBoard.lists.end(), [](auto const& value) {

            return value.title == L"Monday";
        });

        require(preservedMonday != customizedBoard.lists.end() && preservedMonday->id == personalMondayId
                    && preservedMonday->cards.size() == 1 && preservedMonday->cards[0].title == L"My Monday plan"
                    && preservedMonday->cards[0].description == L"Keep this content.",
                "Weekday migration must preserve existing user Lists and Cards.");

        demo::Workspace sampleBoards{demoBoard.id, {demoBoard}};
        auto sharedDayBoard = demoBoard; /* Regression fixture for shared Day Board; independent of the normal user workspace */
        /* Regression fixture for sunday Id; independent of the normal user workspace */
        auto const sundayId = sharedDayBoard.lists[11].id;
        /* Regression fixture for sunday First Card; independent of the normal user workspace */
        auto const sundayFirstCard = sharedDayBoard.lists[11].cards[0].id;

        require(demo::ensureCurrentDayList(sharedDayBoard, calendarDate(2026, 11, 15)) && sharedDayBoard.todayUsesWeekday
                    && sharedDayBoard.lists.size() == 11 && demo::currentDayTitle(calendarDate(2026, 11, 15)) == L"Sunday",
                "Today must use the actual local weekday and migrate the old Today List.");

        /* Regression fixture for day Index; independent of the normal user workspace */
        auto dayIndex = [&sharedDayBoard](std::wstring const& title) {

            /* Regression fixture for found; independent of the normal user workspace */
            auto found = std::find_if(sharedDayBoard.lists.begin(), sharedDayBoard.lists.end(), [&title](auto const& value) {

                return value.title == title;
            });

            require(found != sharedDayBoard.lists.end(), "The shared weekday List must exist.");

            return static_cast<std::size_t>(found - sharedDayBoard.lists.begin());
        };

        auto sundayIndex = dayIndex(L"Sunday"); /* Regression fixture for sunday Index; independent of the normal user workspace */

        require(sharedDayBoard.lists[sundayIndex].id == sundayId && sharedDayBoard.lists[sundayIndex].cards.size() == 4
                    && sharedDayBoard.lists[sundayIndex].cards.front().id == sundayFirstCard
                    && sharedDayBoard.lists[sundayIndex].cards.back().id == card.id
                    && sharedDayBoard.lists[sundayIndex].cards.back().checklists.size() == card.checklists.size()
                    && !demo::ensureCurrentDayList(sharedDayBoard, calendarDate(2026, 11, 15)),
                "Migration must append old Today Cards in order without copying or replacing "
                "weekday identities and details.");

        /* Regression fixture for added Day Card; independent of the normal user workspace */
        auto addedDayCard   = demo::createCard(L"Shared addition", L"Visible in both views.");
        auto addedDayCardId = addedDayCard.id; /* Regression fixture for added Day Card Id; independent of the normal user workspace */

        sharedDayBoard.lists[sundayIndex].cards.push_back(std::move(addedDayCard));
        require(demo::moveCard(sharedDayBoard, sundayIndex, 4, sundayIndex, 0)
                    && sharedDayBoard.lists[sundayIndex].cards.front().id == addedDayCardId,
                "The shared List must support additions and persistent Card ordering.");
        require(demo::deleteCard(sharedDayBoard, sundayId, addedDayCardId) == L"Shared addition"
                    && sharedDayBoard.lists[sundayIndex].cards.size() == 4
                    && sharedDayBoard.lists[sundayIndex].cards.front().id == sundayFirstCard,
                "Deleting a shared Card must preserve the remaining Card order.");
        requireFailure(
            [&] {

                demo::deleteCard(sharedDayBoard, sundayId, addedDayCardId);
            },
            "Deleting a missing Card must fail.");
        requireFailure(
            [&] {

                demo::deleteCard(sharedDayBoard, L"missing-list", card.id);
            },
            "Deleting from a missing List must fail.");

        demo::Workspace sharedDayWorkspace{sharedDayBoard.id, {sharedDayBoard}};
        /* Regression fixture for shared Day Json; independent of the normal user workspace */
        auto sharedDayJson = demo::serializeWorkspaceStore(sharedDayWorkspace);
        /* Regression fixture for shared Reload; independent of the normal user workspace */
        auto sharedReload = demo::parseWorkspaceStore(sharedDayJson);

        require(sharedReload.boards[0].todayUsesWeekday && !demo::ensureCurrentDayList(sharedReload.boards[0], calendarDate(2026, 11, 15))
                    && demo::serializeWorkspaceStore(sharedReload) == sharedDayJson,
                "Shared weekday membership, migration, deletion, and ordering must survive reload.");
        require(!demo::ensureCurrentDayList(sharedDayBoard, calendarDate(2026, 11, 16))
                    && demo::currentDayTitle(calendarDate(2026, 11, 16)) == L"Monday"
                    && sharedDayBoard.lists[dayIndex(L"Monday")].cards.size() == 3 && sharedDayBoard.lists[sundayIndex].cards.size() == 4,
                "Day rollover must change the viewed weekday without carrying Sunday Cards to Monday.");

        /* Regression fixture for empty Day Board; independent of the normal user workspace */
        auto emptyDayBoard = demo::createBoard(L"New shared Board");

        require(demo::ensureCurrentDayList(emptyDayBoard, calendarDate(2026, 11, 15)) && emptyDayBoard.lists.size() == 1
                    && emptyDayBoard.lists[0].title == L"Sunday" && demo::ensureCurrentDayList(emptyDayBoard, calendarDate(2026, 11, 16))
                    && emptyDayBoard.lists.size() == 2 && emptyDayBoard.lists[1].title == L"Monday",
                "Boards missing a current weekday must receive an empty shared List on each new day.");

        auto todayBoard = board; /* Regression fixture for today Board; independent of the normal user workspace */
        /* Regression fixture for existing Queue; independent of the normal user workspace */
        auto existingQueue = demo::createList(L"In the Queue");

        existingQueue.cards.push_back(demo::createCard(L"Keep this idea", L"My existing Notes."));

        auto const queueId = existingQueue.id; /* Regression fixture for queue Id; independent of the normal user workspace */

        todayBoard.lists.push_back(std::move(existingQueue));
        require(demo::ensureTodayLists(todayBoard) && todayBoard.lists.size() == 4 && todayBoard.lists[0].cards[0].id == card.id
                    && todayBoard.lists[1].id == queueId && todayBoard.lists[1].cards[0].description == L"My existing Notes."
                    && todayBoard.lists[2].title == L"On the Table" && todayBoard.lists[2].cards.empty()
                    && todayBoard.lists[3].title == L"Scheduled" && todayBoard.lists[3].cards.empty(),
                "Today migration must add only missing empty Lists and preserve existing content.");

        demo::Workspace todayWorkspace{todayBoard.id, {todayBoard}};
        /* Regression fixture for today Json; independent of the normal user workspace */
        auto const todayJson = demo::serializeWorkspaceStore(todayWorkspace);
        /* Regression fixture for restored Today; independent of the normal user workspace */
        auto restoredToday = demo::parseWorkspaceStore(todayJson);

        require(!demo::ensureTodayLists(restoredToday.boards[0]) && demo::serializeWorkspaceStore(restoredToday) == todayJson,
                "Today List identities and content must persist without duplication on reload.");

        /* Regression fixture for new Today Board; independent of the normal user workspace */
        auto newTodayBoard = demo::createBoard(L"New Board");

        require(demo::ensureTodayLists(newTodayBoard) && newTodayBoard.lists.size() == 3 && newTodayBoard.lists[0].title == L"On the Table"
                    && newTodayBoard.lists[1].title == L"In the Queue" && newTodayBoard.lists[2].title == L"Scheduled"
                    && !demo::ensureTodayLists(newTodayBoard),
                "A new Board must receive all three permanent Today Lists exactly once.");
        todayBoard.lists[2].cards.push_back(demo::createCard(L"Ready to do", L"Keep the detail."));
        require(demo::moveCard(todayBoard, 2, 0, 1, 1) && todayBoard.lists[1].cards.back().description == L"Keep the detail."
                    && todayBoard.lists[2].cards.empty() && !demo::ensureTodayLists(todayBoard),
                "Moving Cards between Today Lists must preserve details without refilling empty Lists.");
        sampleBoards.weekStartsOnSunday = true;
        sampleBoards.activity.push_back({demo::createId(), L"2026-11-15 09:00:00", L"An existing change"});
        require(demo::ensureDemoBoards(sampleBoards) && sampleBoards.boards.size() == 3 && sampleBoards.boards[1].title == L"Projects"
                    && sampleBoards.boards[2].title == L"Study" && sampleBoards.selectedBoardId == demoBoard.id
                    && sampleBoards.weekStartsOnSunday && sampleBoards.activity.size() == 1
                    && sampleBoards.boards[0].lists[0].cards[0].id == card.id,
                "Sample Boards must be added without changing selection, preferences, "
                "Activity, or existing content.");

        /* Traversal index index; loop continues while index < sampleBoards.boards.size() */
        for (std::size_t index = 1; index < sampleBoards.boards.size(); ++index) {

            auto const& sample = sampleBoards.boards[index]; /* Built-in Board or Card being inspected for safe additive seeding */

            require(sample.lists.size() == 4 && !sample.followsCurrentWeek,
                    "Each custom demo Board must have four Lists and a stable title.");

            std::size_t cardCount = 0;     /* Regression fixture for card Count; independent of the normal user workspace */
            bool hasChecklist     = false; /* Regression fixture for has Checklist; independent of the normal user workspace */

            for (auto const& sampleList : sample.lists) { /* Current sampleList from sample.lists; iteration preserves collection order */

                require(!sampleList.cards.empty(), "Every sample List must have Cards to explore.");

                /* Current sampleCard from sampleList.cards; iteration preserves collection order */
                for (auto const& sampleCard : sampleList.cards) {

                    ++cardCount;
                    require(!sampleCard.description.empty() && !sampleCard.labels.empty(),
                            "Sample Cards must include useful Notes and labels.");
                    hasChecklist = hasChecklist || !sampleCard.checklists.empty();
                }
            }

            require(cardCount == 8 && hasChecklist, "Each sample Board must offer eight Cards and checklist detail.");
        }

        /* Regression fixture for rich Samples; independent of the normal user workspace */
        auto richSamples = demo::Workspace{demoBoard.id, {demoBoard}};

        demo::ensureDemoBoards(richSamples);
        /* Regression fixture for customized; independent of the normal user workspace */
        auto& customized = richSamples.boards[1].lists[0].cards[0];

        customized.description = L"My edited project Notes must survive.";
        auto customId          = customized.id; /* Regression fixture for custom Id; independent of the normal user workspace */
        /* Regression fixture for removed Id; independent of the normal user workspace */
        auto removedId = richSamples.boards[2].lists[0].cards[0].id;

        richSamples.boards[2].lists[0].cards.erase(richSamples.boards[2].lists[0].cards.begin());
        /* Regression fixture for blank; independent of the normal user workspace */
        auto blank   = demo::createCard(L"My own new Card", L"");
        auto blankId = blank.id; /* Regression fixture for blank Id; independent of the normal user workspace */

        richSamples.boards[1].lists[0].cards.push_back(blank);
        /* Regression fixture for personal Template; independent of the normal user workspace */
        auto personalTemplate = demo::createList(L"My own template");

        personalTemplate.cards.push_back(demo::createCard(L"A personal template Card", L"Keep my instructions."));
        richSamples.listTemplates.push_back(personalTemplate);
        /* Regression fixture for before Selection; independent of the normal user workspace */
        auto beforeSelection = richSamples.selectedBoardId;

        require(demo::ensureRichSampleContent(richSamples, demoBoard) && richSamples.richSampleContentSeeded
                    && richSamples.selectedBoardId == beforeSelection && richSamples.listTemplates.size() == 4,
                "Rich sample content must seed once without changing selection and must retain custom templates.");
        /* Regression fixture for protected Edit; independent of the normal user workspace */
        bool protectedEdit = false, /* Whether a user-edited sample was preserved */
            protectedBlank = false, /* Whether a deliberately blank sample was preserved */
            foundRemoved   = false, /* Whether removed sample content was recognized */
            foundRich      = false; /* Whether enriched sample content was found */

        for (auto const& b : richSamples.boards) { /* Current b from richSamples.boards; iteration preserves collection order */

            for (auto const& l : b.lists) { /* Current l from b.lists; iteration preserves collection order */

                for (auto const& c : l.cards) { /* Current c from l.cards; iteration preserves collection order */

                    if (c.id == customId) {

                        protectedEdit = c.description == L"My edited project Notes must survive." && c.attachments.empty();
                    }

                    if (c.id == blankId) {

                        protectedBlank = c.description.empty() && c.checklists.empty() && c.members.empty() && c.attachments.empty();
                    }

                    foundRemoved = foundRemoved || c.id == removedId;

                    if (c.id == L"demo-next-1") {

                        foundRich = !c.coverAttachmentId.empty() && c.labels.size() >= 2 && !c.members.empty()
                                 && c.checklists.back().items.size() >= 5 && !c.comments.empty() && c.comments[0].timestamp.empty()
                                 && c.comments[0].author == L"Plenact example guide"
                                 && c.description.find(L"Outcome") != std::wstring::npos;
                    }
                }
            }
        }

        require(
            protectedEdit && protectedBlank && !foundRemoved && foundRich
                && richSamples.listTemplates[0].cards[0].description == L"Keep my instructions.",
            "Only pristine built-in Cards may be enriched; edits, deleted Cards, blank new Cards, and custom templates must be preserved.");
        /* Regression fixture for rich Sample Round Trip; independent of the normal user workspace */
        auto richSampleRoundTrip = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(richSamples));
        /* Regression fixture for rich Sample Json; independent of the normal user workspace */
        auto richSampleJson = demo::serializeWorkspaceStore(richSampleRoundTrip);

        require(!demo::ensureRichSampleContent(richSampleRoundTrip, demoBoard)
                    && demo::serializeWorkspaceStore(richSampleRoundTrip) == richSampleJson,
                "Relaunch must not duplicate sample checklists, comments, attachments, or templates.");
        auto examples = demo::planningExamples(); /* Independent built-in examples used for preview and fresh copies */

        require(examples.size() == 3, "The rich Library catalog must include all three example collections.");
        /* Regression fixture for bundled Media; independent of the normal user workspace */
        auto bundledMedia = std::filesystem::path(argv[1]).parent_path() / L"SampleMedia";
        /* Regression fixture for sample Media Root; independent of the normal user workspace */
        auto sampleMediaRoot = std::filesystem::temp_directory_path() / (L"plenact-sample-media-" + demo::createId());
        /* Regression fixture for sample Media Store; independent of the normal user workspace */
        auto sampleMediaStore = sampleMediaRoot / L"workspace.json";

        require(demo::installSampleMedia(sampleMediaStore.wstring(), bundledMedia.wstring()), "All bundled media must install offline.");

        for (auto const& collection : examples) { /* Current collection from examples; iteration preserves collection order */

            /* Current example from collection.cards; iteration preserves collection order */
            for (auto const& example : collection.cards) {

                require(!example.coverAttachmentId.empty() && !example.members.empty() && !example.labels.empty()
                            && !example.comments.empty() && example.checklists.back().items.size() >= 5,
                        "Every example Card must carry a cover, tags, members, discussion, and a detailed checklist.");

                /* Current attachment from example.attachments; iteration preserves collection order */
                for (auto const& attachment : example.attachments) {

                    require(std::filesystem::is_regular_file(sampleMediaRoot / L"attachments" / attachment.fileName),
                            "Every example attachment must have real bundled original bytes.");
                }
            }
        }

        /* Regression fixture for retained Asset; independent of the normal user workspace */
        auto retainedAsset = sampleMediaRoot / L"attachments" / L"plenact-sample-project-v1.md";

        {
            /* Regression fixture for customized Asset; independent of the normal user workspace */
            std::ofstream customizedAsset(retainedAsset);
            customizedAsset << "Retain the existing local bytes.";
        }

        require(demo::installSampleMedia(sampleMediaStore.wstring(), bundledMedia.wstring()), "Media installation must be repeatable.");
        {
            std::ifstream retainedFile(retainedAsset); /* Regression fixture for retained File; independent of the normal user workspace */
            std::string value;                         /* Current decoded value or display object being prepared for its caller */

            std::getline(retainedFile, value);
            require(value == "Retain the existing local bytes.", "Sample media installation must never overwrite existing files.");
        }

        std::error_code sampleMediaCleanup; /* Regression fixture for sample Media Cleanup; independent of the normal user workspace */
        /* Regression fixture for resolved Sample Media Root; independent of the normal user workspace */
        const auto resolvedSampleMediaRoot = std::filesystem::weakly_canonical(sampleMediaRoot);

        require(resolvedSampleMediaRoot.parent_path() == std::filesystem::canonical(std::filesystem::temp_directory_path())
                    && resolvedSampleMediaRoot.filename().wstring().rfind(L"plenact-sample-media-", 0) == 0,
                "Temporary sample cleanup must remain inside its generated test directory.");
        std::filesystem::remove_all(resolvedSampleMediaRoot, sampleMediaCleanup);

        /* Regression fixture for seeded Json; independent of the normal user workspace */
        auto const seededJson = demo::serializeWorkspaceStore(sampleBoards);

        require(!demo::ensureDemoBoards(sampleBoards) && demo::serializeWorkspaceStore(sampleBoards) == seededJson,
                "Repeated sample seeding must not duplicate or modify any content.");
        sampleBoards.boards[1].title                         = L"My Projects";
        sampleBoards.boards[1].lists[0].cards[0].description = L"My own project notes.";
        sampleBoards.boards[2].lists[0].cards.clear();

        /* Regression fixture for customized Samples Json; independent of the normal user workspace */
        auto const customizedSamplesJson = demo::serializeWorkspaceStore(sampleBoards);

        require(!demo::ensureDemoBoards(sampleBoards) && demo::serializeWorkspaceStore(sampleBoards) == customizedSamplesJson,
                "Renamed sample Boards and edited or removed sample content must stay unchanged.");

        /* Regression fixture for existing Projects; independent of the normal user workspace */
        auto existingProjects = demo::createBoard(L"Projects");
        /* Regression fixture for existing Project List; independent of the normal user workspace */
        auto existingProjectList = demo::createList(L"My work");

        existingProjectList.cards.push_back(demo::createCard(L"My project", L"Keep my Notes."));
        existingProjects.lists.push_back(std::move(existingProjectList));

        demo::Workspace sameNameBoards{existingProjects.id, {demoBoard, existingProjects}};

        require(demo::ensureDemoBoards(sameNameBoards) && sameNameBoards.boards.size() == 3
                    && sameNameBoards.boards[1].id == existingProjects.id && sameNameBoards.boards[1].lists.size() == 1
                    && sameNameBoards.boards[1].lists[0].cards[0].description == L"Keep my Notes."
                    && sameNameBoards.boards[2].title == L"Study" && sameNameBoards.selectedBoardId == existingProjects.id
                    && !demo::ensureDemoBoards(sameNameBoards),
                "A user Board with a sample name must be preserved without creating a duplicate.");

        /* Regression fixture for store Path; independent of the normal user workspace */
        auto storePath = std::filesystem::temp_directory_path() / (L"plenact-workspace-" + demo::createId() + L".json");

        auto workspace = demo::loadOrCreateWorkspace(storePath.wstring(), demoBoard); /* Workspace snapshot owned by this operation */

        require(workspace.boards.size() == 1 && workspace.selectedBoardId == demoBoard.id && std::filesystem::exists(storePath),
                "The first launch must seed and persist the local workspace.");

        /* Regression fixture for personal Board; independent of the normal user workspace */
        auto personalBoard = demo::createBoard(L"Personal plans");
        /* Regression fixture for personal List; independent of the normal user workspace */
        auto personalList = demo::createList(L"Someday");

        personalList.cards.push_back(demo::createCard(L"Visit the coast", L"Find a quiet weekend."));
        personalBoard.lists.push_back(std::move(personalList));
        workspace.boards.push_back(std::move(personalBoard));
        workspace.selectedBoardId    = workspace.boards.back().id;
        workspace.weekStartsOnSunday = true;
        require(demo::updateWeekBoardTitles(workspace, calendarDate(2026, 11, 15)) && workspace.boards[0].title == L"11/9-11/15 (WW46)"
                    && workspace.boards[0].id == demoBoard.id && workspace.boards[0].lists.size() == demoBoard.lists.size()
                    && workspace.boards[1].title == L"Personal plans" && workspace.selectedBoardId == workspace.boards[1].id
                    && !demo::updateWeekBoardTitles(workspace, calendarDate(2026, 11, 15)),
                "Weekly titles must update only opted-in Boards, preserve content and selection, "
                "ignore weekday order, and be idempotent.");
        workspace.activity.push_back({demo::createId(), L"2026-11-14 10:30:00", L"Created Board: Personal plans"});
        demo::saveWorkspaceStore(storePath.wstring(), workspace);

        /* Regression fixture for restored; independent of the normal user workspace */
        auto restored = demo::loadWorkspaceStore(storePath.wstring());

        require(restored.boards.size() == 2 && restored.selectedBoardId == workspace.selectedBoardId
                    && restored.boards[0].followsCurrentWeek && restored.boards[0].title == L"11/9-11/15 (WW46)"
                    && !restored.boards[1].followsCurrentWeek
                    && restored.boards[1].lists[0].cards[0].description == L"Find a quiet weekend." && restored.weekStartsOnSunday
                    && restored.activity.size() == 1 && restored.activity[0].description == L"Created Board: Personal plans",
                "Workspace content, selected Board, and Activity must survive reload.");

        require(restored.profileDisplayName.empty(), "Legacy workspaces must start with a generic avatar.");
        require(restored.myDayHeightRatio == 0, "Legacy workspaces must fit My day content automatically.");
        auto resizedDay = restored; /* Regression fixture for resized Day; independent of the normal user workspace */

        resizedDay.myDayHeightRatio = 0.6;
        require(demo::parseWorkspaceStore(demo::serializeWorkspaceStore(resizedDay)).myDayHeightRatio == 0.6,
                "The preferred My day height must survive a workspace round trip.");
        resizedDay.myDayHeightRatio = 0.9;
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(resizedDay);
            },
            "Panel heights above the limit must fail.");
        resizedDay.myDayHeightRatio = -0.2;
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(resizedDay);
            },
            "Negative saved panel heights must fail.");
        /* Regression fixture for profile Workspace; independent of the normal user workspace */
        auto profileWorkspace = restored;

        profileWorkspace.profileDisplayName = L"Sample Planner";
        profileWorkspace.weekStartsOnSunday = true;
        profileWorkspace.profilePhoto = L"iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+j6xkAAAAASUVORK5CYII=";
        /* Regression fixture for profile Reload; independent of the normal user workspace */
        auto profileReload = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(profileWorkspace));

        require(profileReload.profileDisplayName == L"Sample Planner" && profileReload.weekStartsOnSunday
                    && profileReload.profilePhoto == profileWorkspace.profilePhoto
                    && profileReload.boards[1].lists[0].cards[0].description == restored.boards[1].lists[0].cards[0].description,
                "The local display name and planning preferences must survive reload with existing content intact.");
        profileReload.profileDisplayName.clear();
        /* Regression fixture for cleared Profile; independent of the normal user workspace */
        auto clearedProfile = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(profileReload));

        require(clearedProfile.profileDisplayName.empty() && clearedProfile.weekStartsOnSunday
                    && clearedProfile.boards.size() == restored.boards.size(),
                "Clearing the avatar name must preserve preferences and Boards.");
        profileReload.profilePhoto.clear();
        /* Regression fixture for initials Profile; independent of the normal user workspace */
        auto initialsProfile = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(profileReload));

        require(initialsProfile.profilePhoto.empty() && initialsProfile.weekStartsOnSunday
                    && initialsProfile.boards.size() == restored.boards.size(),
                "Clearing a profile photo must preserve planning preferences and Boards.");
        auto invalidPhoto = profileWorkspace; /* Regression fixture for invalid Photo; independent of the normal user workspace */

        invalidPhoto.profilePhoto = L"invalid photo bytes";
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(invalidPhoto);
            },
            "Malformed profile photo storage must fail explicitly.");

        profileWorkspace.profileDisplayName.assign(121, L'X');
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(profileWorkspace);
            },
            "Oversized local profile names must fail explicitly.");

        require(restored.dailyPlans.empty(), "Existing workspaces must load without inventing a daily plan.");
        auto dailyWorkspace = restored; /* Regression fixture for daily Workspace; independent of the normal user workspace */
        /* Regression fixture for daily Board Id; independent of the normal user workspace */
        auto dailyBoardId = dailyWorkspace.boards[1].id;
        /* Regression fixture for daily Card Id; independent of the normal user workspace */
        auto dailyCardId = dailyWorkspace.boards[1].lists[0].cards[0].id;

        dailyWorkspace.dailyPlans.push_back({L"2026-11-25", L"Prepare the demo", {{dailyBoardId, dailyCardId, L"Visit the coast"}}});
        dailyWorkspace.dailyPlans.push_back({L"2026-11-26", L"Reflect and adjust", {}});
        dailyWorkspace.boards[1].lists.push_back(demo::createList(L"Chosen next steps"));
        require(demo::moveCard(dailyWorkspace.boards[1], 0, 0, 1, 0), "Move a linked daily priority between Lists.");
        /* Regression fixture for daily Reload; independent of the normal user workspace */
        auto dailyReload = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(dailyWorkspace));

        require(dailyReload.dailyPlans.size() == 2 && dailyReload.dailyPlans[0].direction == L"Prepare the demo"
                    && dailyReload.dailyPlans[0].priorities[0].cardId == dailyReload.boards[1].lists[1].cards[0].id
                    && dailyReload.dailyPlans[1].date == L"2026-11-26",
                "Saved directions must remain date-owned and priority references must survive List moves and reload.");
        demo::deleteCard(dailyReload.boards[1], dailyReload.boards[1].lists[1].id, dailyCardId);
        /* Regression fixture for retained Plan; independent of the normal user workspace */
        auto retainedPlan = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(dailyReload));

        require(retainedPlan.dailyPlans[0].priorities[0].title == L"Visit the coast",
                "A missing priority must retain its historical title without preventing workspace saves.");
        auto invalidPlan = dailyWorkspace; /* Regression fixture for invalid Plan; independent of the normal user workspace */

        invalidPlan.dailyPlans.push_back(invalidPlan.dailyPlans[0]);
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(invalidPlan);
            },
            "Duplicate daily plan dates must fail explicitly.");
        invalidPlan                    = dailyWorkspace;
        invalidPlan.dailyPlans[0].date = L"2026-02-30";
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(invalidPlan);
            },
            "Impossible daily plan dates must fail explicitly.");
        invalidPlan = dailyWorkspace;
        invalidPlan.dailyPlans[0].priorities.push_back(invalidPlan.dailyPlans[0].priorities[0]);
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(invalidPlan);
            },
            "Duplicate priority references must fail explicitly.");

        require(restored.listTemplates.empty(), "Legacy workspaces must start with an empty template library.");
        /* Regression fixture for template Workspace; independent of the normal user workspace */
        auto templateWorkspace = restored;
        /* Regression fixture for original List; independent of the normal user workspace */
        auto const& originalList = templateWorkspace.boards[0].lists[0];
        auto sourceList          = originalList; /* Identity of the List containing the Card before the transfer */
        /* Regression fixture for source Card; independent of the normal user workspace */
        auto& sourceCard = sourceList.cards[0];

        sourceCard.start                            = L"2026-11-16";
        sourceCard.due                              = L"2026-11-17";
        sourceCard.bookmarked                       = true;
        sourceCard.lastViewed                       = L"2026-11-16 09:30:00";
        sourceCard.checklists[0].items[0].completed = true;
        templateWorkspace.listTemplates.push_back(demo::copyListForPlanning(sourceList, L"Reusable plan"));
        /* Regression fixture for template Reload; independent of the normal user workspace */
        auto templateReload = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(templateWorkspace));
        /* Regression fixture for stored Template; independent of the normal user workspace */
        auto const& storedTemplate = templateReload.listTemplates.at(0);
        /* Regression fixture for applied; independent of the normal user workspace */
        auto applied = demo::copyListForPlanning(storedTemplate, L"New plan");

        require(storedTemplate.title == L"Reusable plan" && storedTemplate.id != originalList.id && applied.id != storedTemplate.id
                    && storedTemplate.cards[0].id != sourceCard.id && applied.cards[0].id != storedTemplate.cards[0].id,
                "Saving and applying a template must allocate independent List and Card identities.");
        require(applied.cards[0].description == sourceCard.description && applied.cards[0].labels == sourceCard.labels
                    && applied.cards[0].start.empty() && applied.cards[0].due.empty() && applied.cards[0].lastViewed.empty()
                    && !applied.cards[0].bookmarked && !applied.cards[0].checklists[0].items[0].completed && sourceCard.bookmarked
                    && sourceCard.checklists[0].items[0].completed,
                "Template copies keep planning content, reset dates and progress, and leave the source intact.");

        /* Regression fixture for rich Workspace; independent of the normal user workspace */
        auto richWorkspace = restored;
        /* Regression fixture for rich; independent of the normal user workspace */
        auto rich = demo::createCard(L"Rich Card", L"Reusable Notes");
        /* Regression fixture for linked; independent of the normal user workspace */
        auto linked = demo::createCard(L"Linked activity", L"");

        rich.completed                         = true;
        rich.members                           = {L"Manual planner"};
        rich.labels                            = {L"Creative", L"Personal"};
        rich.start                             = L"2026-11-27";
        rich.due                               = L"2026-11-28";
        rich.comments                          = {{demo::createId(), L"A real comment", L"Local user", L"2026-11-27 09:00:00"}};
        rich.history                           = {{demo::createId(), L"Updated Notes", L"Local user", L"2026-11-27 08:00:00"}};
        rich.attachments                       = {{demo::createId(), L"Cover.png", L"asset.png", true}};
        rich.coverAttachmentId                 = rich.attachments[0].id;
        rich.checklists                        = {{L"Prepare",
                                                   {{L"Review activity", L"Linked card", true, demo::createId(), linked.id, L""},
                                                    {L"Read reference", L"Web link", false, demo::createId(), L"", L"https://example.com"}},
                                                   demo::createId()}};
        richWorkspace.boards[0].lists[0].cards = {rich, linked};
        /* Regression fixture for rich Reload; independent of the normal user workspace */
        auto richReload = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(richWorkspace));
        /* Content snapshot preserved before removing it from the active collection */
        auto const& retained = richReload.boards[0].lists[0].cards[0];

        require(retained.completed && retained.members == rich.members && retained.comments[0].id == rich.comments[0].id
                    && retained.comments[0].text == rich.comments[0].text && retained.history[0].timestamp == rich.history[0].timestamp
                    && retained.attachments[0].fileName == L"asset.png" && retained.coverAttachmentId == rich.coverAttachmentId
                    && retained.checklists[0].items[0].targetCardId == linked.id
                    && retained.checklists[0].items[1].url == L"https://example.com",
                "Rich Card metadata, comments, history, cover, and action links must survive reload.");
        /* Regression fixture for rich Copy; independent of the normal user workspace */
        auto richCopy = demo::copyListForPlanning(richReload.boards[0].lists[0], L"Fresh rich plan");

        require(!richCopy.cards[0].completed && richCopy.cards[0].comments.empty() && richCopy.cards[0].history.empty()
                    && richCopy.cards[0].start.empty() && richCopy.cards[0].members == rich.members
                    && richCopy.cards[0].attachments[0].id != rich.attachments[0].id
                    && richCopy.cards[0].coverAttachmentId == richCopy.cards[0].attachments[0].id
                    && richCopy.cards[0].checklists[0].id != rich.checklists[0].id
                    && richCopy.cards[0].checklists[0].items[0].id != rich.checklists[0].items[0].id
                    && richCopy.cards[0].checklists[0].items[0].targetCardId == richCopy.cards[1].id
                    && !richCopy.cards[0].checklists[0].items[0].completed,
                "Rich template copies reset execution and discussion while remapping owned identities and internal Card links.");
        /* Regression fixture for archived List; independent of the normal user workspace */
        auto& archivedList = richWorkspace.boards[0].lists[0];

        archivedList.archivedCards.push_back(archivedList.cards.front());
        archivedList.cards.erase(archivedList.cards.begin());
        /* Regression fixture for archived Reload; independent of the normal user workspace */
        auto archivedReload = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(richWorkspace));

        require(archivedReload.boards[0].lists[0].archivedCards[0].comments[0].text == L"A real comment"
                    && archivedReload.boards[0].lists[0].archivedCards[0].id == rich.id
                    && archivedReload.boards[0].lists[0].cards.size() == 1,
                "Archive must retain full Card content separately from active Cards.");
        require(demo::serializeCardExport(rich).find("Plenact.Windows.LocalCard.v1") != std::string::npos,
                "Local Card export must identify its actual format.");
        /* Regression fixture for invalid Rich; independent of the normal user workspace */
        auto invalidRich = richReload;

        invalidRich.boards[0].lists[0].cards[0].attachments[0].fileName = L"../outside.png";
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(invalidRich);
            },
            "Unsafe attachment references must fail.");
        invalidRich                                               = richReload;
        invalidRich.boards[0].lists[0].cards[0].coverAttachmentId = L"missing";
        requireFailure(
            [&] {

                demo::serializeWorkspaceStore(invalidRich);
            },
            "Missing cover references must fail.");

        auto activityWorkspace = restored; /* Regression fixture for activity Workspace; independent of the normal user workspace */
        /* Regression fixture for visited Card; independent of the normal user workspace */
        auto& visitedCard = activityWorkspace.boards[1].lists[0].cards[0];

        require(!visitedCard.bookmarked && visitedCard.lastViewed.empty(),
                "Existing Cards without Activity fields must load with empty defaults.");
        visitedCard.bookmarked = true;
        visitedCard.lastViewed = L"2026-11-16 09:30:00";
        /* Regression fixture for activity Board; independent of the normal user workspace */
        auto& activityBoard = activityWorkspace.boards[1];

        activityBoard.lists.push_back(demo::createList(L"Revisit"));
        require(demo::moveCard(activityBoard, 0, 0, 1, 0), "Move the bookmarked Card to another List.");
        /* Regression fixture for activity Reload; independent of the normal user workspace */
        auto activityReload = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(activityWorkspace));
        /* Regression fixture for moved Visit; independent of the normal user workspace */
        auto const& movedVisit = activityReload.boards[1].lists[1].cards[0];

        require(movedVisit.bookmarked && movedVisit.lastViewed == L"2026-11-16 09:30:00",
                "A Card must keep its bookmark and last visit when moved and reloaded.");
        activityReload.boards[1].lists[1].cards[0].bookmarked = false;
        /* Regression fixture for unbookmarked; independent of the normal user workspace */
        auto unbookmarked = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(activityReload));

        require(!unbookmarked.boards[1].lists[1].cards[0].bookmarked
                    && unbookmarked.boards[1].lists[1].cards[0].lastViewed == movedVisit.lastViewed,
                "Removing a bookmark must preserve the Card's visit history.");

        /* Regression fixture for round Trip; independent of the normal user workspace */
        auto roundTrip = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(restored));

        require(roundTrip.boards[0].lists[0].cards[0].checklists[0].items.size() == board.lists[0].cards[0].checklists[0].items.size()
                    && roundTrip.boards[1].lists[0].cards[0].title == L"Visit the coast",
                "Saved workspace round trips must preserve sample and user-created content.");

        /* Regression fixture for legacy Store; independent of the normal user workspace */
        auto legacyStore = JsonObject::Parse(to_hstring(demo::serializeWorkspaceStore(restored)));

        legacyStore.Remove(L"activity");
        legacyStore.Remove(L"week_starts_on_sunday");
        legacyStore.Remove(L"demo_boards_seeded");

        /* Current boardValue from legacyStore.GetNamedArray(L"boards"); iteration preserves collection order */
        for (auto const& boardValue : legacyStore.GetNamedArray(L"boards")) {

            boardValue.GetObject().Remove(L"follows_current_week");
        }

        /* Regression fixture for migrated Store; independent of the normal user workspace */
        auto migratedStore = demo::parseWorkspaceStore(to_string(legacyStore.Stringify()));

        require(migratedStore.activity.empty() && migratedStore.boards.size() == 2 && !migratedStore.weekStartsOnSunday
                    && !migratedStore.demoBoardsSeeded,
                "A version 1 workspace without newer optional fields must load with Monday first.");
        require(!migratedStore.boards[0].followsCurrentWeek && !demo::updateWeekBoardTitles(migratedStore, calendarDate(2026, 11, 16))
                    && migratedStore.boards[0].title == L"11/9-11/15 (WW46)",
                "Legacy stores must not automatically opt custom titles into weekly naming.");
        require(demo::updateWeekBoardTitles(roundTrip, calendarDate(2026, 11, 16)) && roundTrip.boards[0].title == L"11/16-11/22 (WW47)",
                "Automatic weekly naming must survive persistence and advance to the next week.");
        roundTrip.boards[0].title              = L"My renamed board";
        roundTrip.boards[0].followsCurrentWeek = false;

        /* Regression fixture for renamed Store; independent of the normal user workspace */
        auto renamedStore = demo::parseWorkspaceStore(demo::serializeWorkspaceStore(roundTrip));

        require(!demo::updateWeekBoardTitles(renamedStore, calendarDate(2026, 11, 23))
                    && renamedStore.boards[0].title == L"My renamed board",
                "A manual rename must opt out persistently without being overwritten later.");

        /* Regression fixture for scheduled; independent of the normal user workspace */
        auto scheduled = demo::createCard(L"Scheduled", L"");

        scheduled.start = L"2026-11-12T09:00:00.000";
        scheduled.due   = L"2026-11-16";
        require(demo::cardScheduledBetween(scheduled, L"2026-11-14", L"2026-11-14")
                    && demo::cardScheduledBetween(scheduled, L"2026-11-09", L"2026-11-15")
                    && !demo::cardScheduledBetween(scheduled, L"2026-11-17", L"2026-11-23"),
                "Today and Week views must include Cards whose date ranges overlap the view.");
        requireFailure(
            [&] {

                demo::cardScheduledBetween(scheduled, L"2026-11-16", L"2026-11-14");
            },
            "An inverted schedule date range should fail.");
        demo::saveWorkspaceStore(storePath.wstring(), sampleBoards);

        /* Regression fixture for reloaded Samples; independent of the normal user workspace */
        auto reloadedSamples = demo::loadOrCreateWorkspace(storePath.wstring(), demoBoard);

        require(!demo::ensureDemoBoards(reloadedSamples) && demo::serializeWorkspaceStore(reloadedSamples) == customizedSamplesJson
                    && reloadedSamples.boards[1].lists[0].cards[0].checklists[0].items[0].completed,
                "Sample identities, edits, and checklist progress must survive relaunch "
                "without being reseeded.");

        /* Regression fixture for legacy Samples; independent of the normal user workspace */
        auto legacySamples = JsonObject::Parse(to_hstring(customizedSamplesJson));

        legacySamples.Remove(L"demo_boards_seeded");

        /* Regression fixture for upgraded Samples; independent of the normal user workspace */
        auto upgradedSamples = demo::parseWorkspaceStore(to_string(legacySamples.Stringify()));

        require(demo::ensureDemoBoards(upgradedSamples) && upgradedSamples.demoBoardsSeeded
                    && demo::serializeWorkspaceStore(upgradedSamples) == customizedSamplesJson,
                "Older stores must mark existing sample Boards as seeded without replacing edits.");

        auto deletedBoards = reloadedSamples; /* Regression fixture for deleted Boards; independent of the normal user workspace */
        /* Regression fixture for projects Id; independent of the normal user workspace */
        auto const projectsId = deletedBoards.boards[1].id;

        require(demo::deleteBoard(deletedBoards, projectsId) == L"My Projects" && deletedBoards.boards.size() == 2
                    && deletedBoards.selectedBoardId == demoBoard.id && deletedBoards.boards[1].title == L"Study"
                    && deletedBoards.boards[0].lists[0].cards[0].id == card.id
                    && deletedBoards.activity.size() == sampleBoards.activity.size() && deletedBoards.weekStartsOnSunday,
                "Deleting an unselected Board must remove its content and preserve other "
                "Boards, selection, Activity, and preferences.");

        /* Regression fixture for before Invalid Delete; independent of the normal user workspace */
        auto const beforeInvalidDelete = demo::serializeWorkspaceStore(deletedBoards);

        requireFailure(
            [&] {

                demo::deleteBoard(deletedBoards, L"missing-board");
            },
            "Deleting a missing Board must fail explicitly.");
        require(demo::serializeWorkspaceStore(deletedBoards) == beforeInvalidDelete, "An invalid deletion must not modify the workspace.");
        require(demo::deleteBoard(deletedBoards, deletedBoards.selectedBoardId) == demoBoard.title && deletedBoards.boards.size() == 1
                    && deletedBoards.selectedBoardId == deletedBoards.boards[0].id && deletedBoards.boards[0].title == L"Study",
                "Deleting the selected first Board must select the first surviving Board.");

        /* Regression fixture for last Board Json; independent of the normal user workspace */
        auto const lastBoardJson = demo::serializeWorkspaceStore(deletedBoards);

        requireFailure(
            [&] {

                demo::deleteBoard(deletedBoards, deletedBoards.selectedBoardId);
            },
            "The last remaining Board must not be deletable.");
        require(demo::serializeWorkspaceStore(deletedBoards) == lastBoardJson,
                "Attempting to delete the last Board must preserve all saved content.");

        /* Regression fixture for selected Later Board; independent of the normal user workspace */
        auto selectedLaterBoard = reloadedSamples;

        selectedLaterBoard.selectedBoardId = selectedLaterBoard.boards.back().id;
        demo::deleteBoard(selectedLaterBoard, selectedLaterBoard.selectedBoardId);
        require(selectedLaterBoard.selectedBoardId == demoBoard.id,
                "Deleting a selected later Board must also select the first surviving Board.");
        demo::saveWorkspaceStore(storePath.wstring(), deletedBoards);

        /* Regression fixture for relaunched After Delete; independent of the normal user workspace */
        auto relaunchedAfterDelete = demo::loadOrCreateWorkspace(storePath.wstring(), demoBoard);

        require(!demo::ensureDemoBoards(relaunchedAfterDelete) && demo::serializeWorkspaceStore(relaunchedAfterDelete) == lastBoardJson,
                "Deleted custom and weekly demo Boards must remain deleted after relaunch.");

        std::error_code cleanupError; /* Regression fixture for cleanup Error; independent of the normal user workspace */

        std::filesystem::remove(storePath, cleanupError);
        require(!cleanupError, "The workspace persistence test file must be removable.");

        auto moved    = demoBoard;                  /* Regression fixture for moved; independent of the normal user workspace */
        auto firstId  = moved.lists[1].cards[0].id; /* Regression fixture for first Id; independent of the normal user workspace */
        auto secondId = moved.lists[1].cards[1].id; /* Regression fixture for second Id; independent of the normal user workspace */
        auto thirdId  = moved.lists[1].cards[2].id; /* Regression fixture for third Id; independent of the normal user workspace */

        require(demo::moveCard(moved, 1, 0, 1, 3) && moved.lists[1].cards[0].id == secondId && moved.lists[1].cards[2].id == firstId,
                "Moving forward within a List must preserve order.");
        require(demo::moveCard(moved, 1, 2, 1, 0) && moved.lists[1].cards[0].id == firstId && moved.lists[1].cards[2].id == thirdId,
                "Moving backward within a List must preserve order.");
        require(!demo::moveCard(moved, 1, 0, 1, 0) && !demo::moveCard(moved, 1, 0, 1, 1),
                "Dropping a Card at its current position must be a no-op.");

        /* Regression fixture for details; independent of the normal user workspace */
        auto details = moved.lists[1].cards[0].checklists[0].items.size();

        require(demo::moveCard(moved, 1, 0, 0, 0) && moved.lists[0].cards[0].id == firstId
                    && moved.lists[0].cards[0].checklists[0].items.size() == details && moved.lists[1].cards[0].id == secondId,
                "Moving between Lists must preserve Card details and insertion order.");
        require(demo::moveCard(moved, 0, 1, 1, moved.lists[1].cards.size()) && moved.lists[1].cards.back().id == card.id,
                "Moving to the end of another List must append.");
        require(demo::moveCard(moved, 0, 0, 1, 0) && moved.lists[0].cards.empty(), "Moving the last Card must leave an empty List.");
        require(demo::moveCard(moved, 1, 0, 0, 0) && moved.lists[0].cards[0].id == firstId, "Moving into an empty List must work.");
        requireFailure(
            [&] {

                demo::moveCard(moved, moved.lists.size(), 0, 0, 0);
            },
            "Invalid source List must fail.");
        requireFailure(
            [&] {

                demo::moveCard(moved, 0, 1, 1, 0);
            },
            "Invalid source Card must fail.");
        requireFailure(
            [&] {

                demo::moveCard(moved, 0, 0, 1, moved.lists[1].cards.size() + 1);
            },
            "Invalid insertion position must fail.");
        require(moved.lists[0].cards[0].id == firstId, "Invalid moves must not change the Board.");

        auto listMoves = demoBoard;             /* Regression fixture for list Moves; independent of the normal user workspace */
        auto todayId   = listMoves.lists[0].id; /* Regression fixture for today Id; independent of the normal user workspace */
        auto nextId    = listMoves.lists[1].id; /* Regression fixture for next Id; independent of the normal user workspace */
        /* Regression fixture for today Card Id; independent of the normal user workspace */
        auto todayCardId = listMoves.lists[0].cards[0].id;

        require(demo::moveList(listMoves, 0, listMoves.lists.size()) && listMoves.lists[0].id == nextId
                    && listMoves.lists.back().id == todayId && listMoves.lists.back().cards[0].id == todayCardId,
                "Moving a List to the end must preserve its Cards and other List order.");
        require(demo::moveList(listMoves, listMoves.lists.size() - 1, 0) && listMoves.lists[0].id == todayId
                    && listMoves.lists[1].id == nextId,
                "Moving a List to the beginning must preserve order.");
        require(!demo::moveList(listMoves, 0, 0) && !demo::moveList(listMoves, 0, 1),
                "Dropping a List at its current position must be a no-op.");
        requireFailure(
            [&] {

                demo::moveList(listMoves, listMoves.lists.size(), 0);
            },
            "Invalid source List must fail.");
        requireFailure(
            [&] {

                demo::moveList(listMoves, 0, listMoves.lists.size() + 1);
            },
            "Invalid List insertion position must fail.");
        require(listMoves.lists[0].id == todayId && listMoves.lists[1].id == nextId, "Invalid List moves must not change the Board.");

        requireFailure(
            [] {

                demo::loadWorkspace(L"missing-demo-workspace.json");
            },
            "Missing file should fail.");
        requireFailure(
            [] {

                demo::parseWorkspace("{invalid");
            },
            "Malformed JSON should fail.");
        requireFailure(
            [] {

                demo::parseWorkspaceStore("{invalid");
            },
            "Malformed local workspace JSON should fail.");

        auto root = JsonObject::Parse(to_hstring(json)); /* Root document or filesystem location for the current operation */
        /* Child controls owned by the current editor or preview */
        auto content = root.GetNamedObject(L"planning").GetNamedObject(L"content");
        /* Regression fixture for board Payload; independent of the normal user workspace */
        auto boardPayload = content.GetNamedArray(L"collections").GetObjectAt(0).GetNamedObject(L"payload");
        /* Stable List identities used by the current view or decode operation */
        auto listIds = boardPayload.GetNamedArray(L"list_ids");

        listIds.Append(JsonValue::CreateStringValue(L"missing-id"));
        requireFailure(
            [&] {

                demo::parseWorkspace(to_string(root.Stringify()));
            },
            "Missing List reference should fail.");
        listIds.RemoveAtEnd();
        listIds.Append(listIds.GetAt(0));
        requireFailure(
            [&] {

                demo::parseWorkspace(to_string(root.Stringify()));
            },
            "Duplicate List reference should fail.");
        listIds.RemoveAtEnd();

        /* Regression fixture for list Payload; independent of the normal user workspace */
        auto listPayload = content.GetNamedArray(L"lists").GetObjectAt(0).GetNamedObject(L"payload");

        listPayload.SetNamedValue(L"collection_id", JsonValue::CreateStringValue(L"wrong-parent"));
        requireFailure(
            [&] {

                demo::parseWorkspace(to_string(root.Stringify()));
            },
            "Incorrect List parent should fail.");
        listPayload.SetNamedValue(L"collection_id", JsonValue::CreateStringValue(L"20000000-0000-4000-8000-000000000002"));

        /* Regression fixture for cloned List; independent of the normal user workspace */
        auto clonedList = JsonObject::Parse(content.GetNamedArray(L"lists").GetObjectAt(0).Stringify());

        clonedList.SetNamedValue(L"id", JsonValue::CreateStringValue(L"second-list"));
        clonedList.GetNamedObject(L"payload").SetNamedValue(L"title", JsonValue::CreateStringValue(L"Second"));
        clonedList.GetNamedObject(L"payload").SetNamedValue(L"card_ids", JsonArray());
        content.GetNamedArray(L"lists").Append(clonedList);
        listIds.InsertAt(0, JsonValue::CreateStringValue(L"second-list"));

        /* Regression fixture for reordered; independent of the normal user workspace */
        auto reordered = demo::parseWorkspace(to_string(root.Stringify()));

        require(reordered.lists.size() == 2 && reordered.lists[0].title == L"Second" && reordered.lists[1].title == L"Today",
                "List order must follow Board references.");

        /* Editor or retained value for the activity due date */
        auto due = content.GetNamedArray(L"cards").GetObjectAt(0).GetNamedObject(L"payload").GetNamedObject(L"due");

        due.SetNamedValue(L"date", JsonValue::CreateStringValue(L"2026-02-30"));
        requireFailure(
            [&] {

                demo::parseWorkspace(to_string(root.Stringify()));
            },
            "Invalid date should fail.");
        demo::Card filteredCard; /* Isolated filter boundary fixture, never persisted to user data. */
        filteredCard.title       = L"Prepare a creative afternoon";
        filteredCard.description = L"Bring sketching supplies";
        filteredCard.labels      = {L"Creative", L"Personal"};
        filteredCard.members     = {L"Justin Reina"};
        filteredCard.due         = L"2026-12-05T16:00";
        demo::ui::CardFilter filter; /* Empty criteria include every Card. */
        require(demo::ui::matchesCard(filteredCard, filter, L"2026-12-05", L"2026-12-12"), "Empty filters must include Cards.");
        filter.label      = L"CREAT";
        filter.member     = L"justin";
        filter.query      = L"supplies";
        filter.dates      = 2;
        filter.completion = 1;
        require(demo::ui::matchesCard(filteredCard, filter, L"2026-12-05", L"2026-12-12"),
                "Label/member/query/date criteria must combine case-insensitively.");
        filter.member = L"Someone else";
        require(!demo::ui::matchesCard(filteredCard, filter, L"2026-12-05", L"2026-12-12"), "Independent criteria use AND rather than OR.");
        filter           = {};
        filter.dates     = 3;
        filteredCard.due = L"2026-12-12";
        require(!demo::ui::matchesCard(filteredCard, filter, L"2026-12-05", L"2026-12-12"), "Next-seven-days excludes the horizon.");
        filteredCard.due = L"2026-12-11";
        require(demo::ui::matchesCard(filteredCard, filter, L"2026-12-05", L"2026-12-12"),
                "Next-seven-days includes its last full calendar day.");
        filter.dates     = 1;
        filteredCard.due = L"2026-12-04";
        require(demo::ui::matchesCard(filteredCard, filter, L"2026-12-05", L"2026-12-12"), "Overdue includes incomplete earlier Cards.");
        filteredCard.completed = true;
        require(!demo::ui::matchesCard(filteredCard, filter, L"2026-12-05", L"2026-12-12"), "Completed Cards are not overdue work.");
        filter            = {};
        filter.completion = 2;
        require(demo::ui::matchesCard(filteredCard, filter, L"2026-12-05", L"2026-12-12"),
                "Completion filters use Card completion rather than checklist progress.");
        filter       = {};
        filter.dates = 4;
        filteredCard.due.clear();
        require(demo::ui::matchesCard(filteredCard, filter, L"2026-12-05", L"2026-12-12"), "Undated Cards can be found explicitly.");
        filteredCard.due = L"not-a-date";
        require(!demo::ui::matchesCard(filteredCard, filter, L"2026-12-05", L"2026-12-12"), "Malformed dates must not count as undated.");
        require(demo::ui::activityCategory(L"Moved Card: Added example") == 3
                    && demo::ui::activityCategory(L"Added Card: Moved example") == 1
                    && demo::ui::activityCategory(L"Renamed Board: Focus") == 2 && demo::ui::activityCategory(L"Restored Card: Focus") == 4
                    && demo::ui::activityCategory(L"Legacy change") == 5,
                "Activity filtering must inspect action prefixes, not words inside titles.");
        std::cout << "DemoWorkspace tests passed.\n";

        return 0;
    } catch (hresult_error const& error) {

        std::cerr << "WinRT error: " << to_string(error.message()) << '\n';
    } catch (std::exception const& error) {

        std::cerr << error.what() << '\n';
    }

    return 1;
}
