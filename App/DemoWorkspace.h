/**************************************************************************************************/
/** @file       DemoWorkspace.h
 *  @brief      DemoWorkspace.cpp interface API
 *  @details    Plenact workspace model types and operations: fixture decoding, local persistence,
 *              week Boards, Today Lists, custom views, and Board/List/Card editing
 */
/**************************************************************************************************/
#pragma once

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

//Standard Library Includes
#include <string>
#include <vector>

//Windows SDK Includes
#include <windows.h>

#ifdef GetObject
#undef GetObject
#endif

namespace demo
{


    //********************************************************************************************//
    //                                    DEFINITIONS & TYPES                                     //
    //********************************************************************************************//

    //A single checkbox entry within a Card checklist
    struct ChecklistItem
    {
        std::wstring title; /* item text                                                                                                 */
        std::wstring kind;  /* Action, Linked card, Action detail, or Web link                                                           */
        bool completed{};   /* checked state                                                                                             */
        std::wstring id{};
        std::wstring targetCardId{};
        std::wstring url{};
    };

    //A titled checklist carried by a Card
    struct Checklist
    {
        std::wstring title;               /* checklist heading                                                                           */
        std::vector<ChecklistItem> items; /* ordered checklist entries                                                                   */
        std::wstring id{};
    };

    struct CardEvent {
        std::wstring id, text, author, timestamp;
    };
    struct CardAttachment {
        std::wstring id, name, fileName;
        bool image{};
    };

    //A Card with Notes, dates, labels, location, and checklists; id is stable across edits
    struct Card
    {
        std::wstring id;                   /* stable identity across edits and moves                                                     */
        std::wstring title;                /* Card title                                                                                 */
        std::wstring description;          /* Notes text                                                                                 */
        std::wstring location;             /* optional place text                                                                        */
        std::wstring start;                /* start date or date-time text                                                               */
        std::wstring due;                  /* due date or date-time text                                                                 */
        std::vector<std::wstring> labels;  /* label names in display order                                                               */
        std::vector<Checklist> checklists; /* read-only checklists with progress                                                         */
        bool bookmarked{};                /* local Saved status */
        std::wstring lastViewed{};         /* local timestamp of the most recent visit */
        bool completed{};
        std::vector<std::wstring> members{}; /* manual local assignees, not authenticated accounts */
        std::vector<CardEvent> comments{}, history{};
        std::vector<CardAttachment> attachments{};
        std::wstring coverAttachmentId{};
    };

    //An ordered List of Cards; id is stable so views can reference it
    struct List
    {
        std::wstring id;         /* stable identity custom views reference                                                               */
        std::wstring title;      /* List title                                                                                           */
        std::vector<Card> cards; /* Cards in display order                                                                               */
        std::vector<Card> archivedCards{};
    };

    //A named custom view selecting existing Lists by stable id, without copying Cards
    struct BoardView
    {
        std::wstring id;                   /* stable view identity                                                                       */
        std::wstring title;                /* unique view name on its Board                                                              */
        std::vector<std::wstring> listIds; /* selected List IDs in saved order                                                           */
    };

    //A Board of Lists; week Boards track the current ISO work week and offer Today/Week views
    struct Board
    {
        std::wstring title;           /* Board title, automatic on week Boards                                                           */
        std::vector<List> lists;      /* Lists in display order                                                                          */
        std::wstring id;              /* stable identity                                                                                 */
        bool followsCurrentWeek{};    /* automatic week titles enabled                                                                   */
        bool todayUsesWeekday{};      /* legacy Today List migration completed                                                           */
        bool isWeekBoard{};           /* offers Today and Week navigation                                                                */
        std::vector<BoardView> views; /* custom views owned by this Board                                                                */
    };

    //One timestamped entry in the local Activity history
    struct ActivityEntry
    {
        std::wstring id;          /* stable identity                                                                                     */
        std::wstring timestamp;   /* local time as YYYY-MM-DD HH:MM:SS                                                                   */
        std::wstring description; /* human-readable change summary                                                                       */
    };

    //A daily priority refers to its original Card within its Board, including after List moves.
    struct PriorityLink
    {
        std::wstring boardId;
        std::wstring cardId;
        std::wstring title; /* retained title when the source is unavailable */
    };

    //A saved local-day direction and its chosen priorities.
    struct DailyPlan
    {
        std::wstring date;
        std::wstring direction;
        std::vector<PriorityLink> priorities;
    };

    //The complete persisted workspace: Boards, Activity, and saved preferences
    struct Workspace
    {
        std::wstring selectedBoardId;        /* ID of the Board shown at launch                                                          */
        std::vector<Board> boards;           /* all Boards in order                                                                      */
        std::vector<ActivityEntry> activity; /* newest-first change history, capped at 100                                               */
        bool weekStartsOnSunday{};           /* weekday display-order preference                                                         */
        bool demoBoardsSeeded{};             /* Projects and Study seeded exactly once                                                   */
        std::vector<DailyPlan> dailyPlans{}; /* saved direction and priorities by local date */
        std::wstring profilePhoto{}; /* encoded local PNG thumbnail */
        std::wstring profileDisplayName{}; /* optional local avatar name */
        bool richSampleContentSeeded{}; /* one-time pristine demo enrichment and example-template seeding */
        double myDayHeightRatio{}; /* zero fits content; otherwise saved fraction of the Board area */
        std::vector<List> listTemplates{};  /* independent reusable Lists */
    };


    //********************************************************************************************//
    //                                   FUNCTION DECLARATIONS                                    //
    //********************************************************************************************//

    std::string serializeCardExport(Card const& card);
    std::vector<List> planningExamples();
    bool ensureRichSampleContent(Workspace& workspace, Board const& baselineWeek);
    bool installSampleMedia(std::wstring const& workspacePath, std::wstring const& bundleDirectory);


    //Fixture Decoding & Demo Seeding
    Board loadWorkspace(std::wstring const& path);
    Board parseWorkspace(std::string const& json);
    Board makeDemoBoard(Board board);
    bool ensureDemoWeekLists(Board& board);
    bool ensureDemoBoards(Workspace& workspace);

    //Today & Week Lists
    std::vector<std::wstring> todayListTitles();
    bool ensureTodayLists(Board& board);
    std::wstring currentDayTitle(SYSTEMTIME date);
    bool ensureCurrentDayList(Board& board, SYSTEMTIME date);

    //Custom Views
    BoardView createBoardView(Board const& board, std::wstring title, std::vector<std::wstring> listIds);

    std::vector<std::size_t> viewListIndices(Board const& board, std::wstring const& viewId);

    //Card Deletion
    std::wstring deleteCard(Board& board, std::wstring const& listId, std::wstring const& cardId);

    //Dates & Week Titles
    SYSTEMTIME calendarDayOffset(SYSTEMTIME date, int days);
    std::wstring currentWeekTitle(SYSTEMTIME date);
    bool updateWeekBoardTitles(Workspace& workspace, SYSTEMTIME date);
    std::vector<std::wstring> weekDayTitles(bool weekStartsOnSunday);

    //Persistence
    Workspace loadOrCreateWorkspace(std::wstring const& path, Board initialBoard);
    Workspace loadWorkspaceStore(std::wstring const& path);
    Workspace parseWorkspaceStore(std::string const& json);
    std::string serializeWorkspaceStore(Workspace const& workspace);
    void saveWorkspaceStore(std::wstring const& path, Workspace const& workspace);

    //Validation & Scheduling
    bool isValidCalendarDate(std::wstring const& value);
    bool cardScheduledBetween(Card const& card, std::wstring const& firstDate, std::wstring const& lastDate);

    //Editing Operations
    std::wstring createId();
    Board createBoard(std::wstring title);
    std::wstring deleteBoard(Workspace& workspace, std::wstring const& id);
    List createList(std::wstring title);
    List copyListForPlanning(List const& source, std::wstring title);
    Card createCard(std::wstring title, std::wstring notes);
    bool moveCard(Board& board, std::size_t sourceList, std::size_t sourceCard, std::size_t targetList, std::size_t insertionIndex);

    bool moveList(Board& board, std::size_t sourceList, std::size_t insertionIndex);
}
