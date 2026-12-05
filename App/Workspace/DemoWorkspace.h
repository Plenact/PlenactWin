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
#include "../Presentation/DailyMoods.h"
#include <string>
#include <vector>

//Windows SDK Includes
#include <windows.h>

#ifdef GetObject
#undef GetObject
#endif


/**************************************************************************************************/
/** @namespace  demo
 *  @brief      Offline planning data model and operations
 *  @details    Defines Boards, Lists, Cards, daily plans, priority links, templates, and the shared local workspace API.
 */
/**************************************************************************************************/

namespace demo
{

    //********************************************************************************************//
    //                                    DEFINITIONS & TYPES                                     //
    //********************************************************************************************//

    //A single checkbox entry within a Card checklist
    /********************************************************************************************/
    /** @struct        ChecklistItem
     *  @brief      Retains one action, completion state, and optional linked destination
     */
    /********************************************************************************************/
    struct ChecklistItem
    {

        std::wstring title;          /* item text */
        std::wstring kind;           /* Action, Linked card, Action detail, or Web link */
        bool completed{};            /* checked state */
        std::wstring id{};           /* Stable identity retained across callbacks and model updates */
        std::wstring targetCardId{}; /* Stable identity retained for target Card lookup and callbacks */
        std::wstring url{};          /* Editable web address associated with a checklist action */
    };


    //A titled checklist carried by a Card
    /********************************************************************************************/
    /** @struct        Checklist
     *  @brief      Owns the ordered actions for one named checklist
     */
    /********************************************************************************************/
    struct Checklist
    {

        std::wstring title;               /* checklist heading */
        std::vector<ChecklistItem> items; /* ordered checklist entries */
        std::wstring id{};                /* Stable identity retained across callbacks and model updates */
    };


    /********************************************************************************************/
    /** @struct        CardEvent
     *  @brief      Retains the authored text and timestamp of a comment or Card change
     */
    /********************************************************************************************/
    struct CardEvent
    {

        std::wstring id, /* Stable record identity */
            text,        /* Authored event text */
            author,      /* Recorded display name of the event author */
            timestamp;   /* Recorded local event time */
    };


    /********************************************************************************************/
    /** @struct        CardAttachment
     *  @brief      References an immutable local original and its display metadata
     */
    /********************************************************************************************/
    struct CardAttachment
    {

        std::wstring id, /* Stable record identity */
            name,        /* Attachment display name */
            fileName;    /* Owned local attachment filename */
        bool image{};    /* Whether the attachment is eligible for use as a Card cover */
    };


    //A Card with Notes, dates, labels, location, and checklists; id is stable across edits
    /********************************************************************************************/
    /** @struct        Card
     *  @brief      Owns one activity and its working context independently of its presentation
     */
    /********************************************************************************************/
    struct Card
    {

        std::wstring id;                           /* stable identity across edits and moves */
        std::wstring title;                        /* Card title */
        std::wstring description;                  /* Notes text */
        std::wstring location;                     /* optional place text */
        std::wstring start;                        /* start date or date-time text */
        std::wstring due;                          /* due date or date-time text */
        std::vector<std::wstring> labels;          /* label names in display order */
        std::vector<Checklist> checklists;         /* Editable checklists with independent action progress */
        bool bookmarked{};                         /* local Saved status */
        std::wstring lastViewed{};                 /* local timestamp of the most recent visit */
        bool completed{};                          /* Card completion flag or count of completed checklist actions */
        std::vector<std::wstring> members{};       /* manual local assignees, not authenticated accounts */
        std::vector<CardEvent> comments{},         /* User-authored discussion entries */
            history{};                             /* Recorded Card change entries */
        std::vector<CardAttachment> attachments{}; /* Serialized attachment references retaining original-file ownership */
        std::wstring coverAttachmentId{};          /* Stable identity retained for cover Attachment lookup and callbacks */
    };


    //An ordered List of Cards; id is stable so views can reference it
    /********************************************************************************************/
    /** @struct        List
     *  @brief      Owns ordered active and archived Cards
     */
    /********************************************************************************************/
    struct List
    {

        std::wstring id;                   /* stable identity custom views reference */
        std::wstring title;                /* List title */
        std::vector<Card> cards;           /* Cards in display order */
        std::vector<Card> archivedCards{}; /* Archived Cards retained separately from active work */
    };


    //A named custom view selecting existing Lists by stable id, without copying Cards
    /********************************************************************************************/
    /** @struct        BoardView
     *  @brief      Selects existing Lists without copying their Cards
     */
    /********************************************************************************************/
    struct BoardView
    {

        std::wstring id;                   /* stable view identity */
        std::wstring title;                /* unique view name on its Board */
        std::vector<std::wstring> listIds; /* selected List IDs in saved order */
    };


    //A Board of Lists; week Boards track the current ISO work week and offer Today/Week views
    /********************************************************************************************/
    /** @struct        Board
     *  @brief      Owns ordered Lists and the Board-specific planning views
     */
    /********************************************************************************************/
    struct Board
    {

        std::wstring title;           /* Board title, automatic on week Boards */
        std::vector<List> lists;      /* Lists in display order */
        std::wstring id;              /* stable identity */
        bool followsCurrentWeek{};    /* automatic week titles enabled */
        bool todayUsesWeekday{};      /* legacy Today List migration completed */
        bool isWeekBoard{};           /* offers Today and Week navigation */
        std::vector<BoardView> views; /* custom views owned by this Board */
    };


    //One timestamped entry in the local Activity history
    /********************************************************************************************/
    /** @struct        ActivityEntry
     *  @brief      Retains one timestamped workspace change description
     */
    /********************************************************************************************/
    struct ActivityEntry
    {

        std::wstring id;                      /* stable identity */
        std::wstring timestamp;               /* local time as YYYY-MM-DD HH:MM:SS */
        std::wstring description;             /* human-readable change summary */
        std::vector<std::wstring> boardIds{}; /* Recorded owning Boards; empty for legacy unassigned history. */
        std::wstring boardContext{};          /* Board names at the time of the event, retained after deletion or renaming. */
    };


    //A daily priority refers to its original Card within its Board, including after List moves.
    /********************************************************************************************/
    /** @struct        PriorityLink
     *  @brief      Retains the owner-qualified source and historical title of a chosen priority
     */
    /********************************************************************************************/
    struct PriorityLink
    {

        std::wstring boardId; /* Stable identity of the owning or destination Board */
        std::wstring cardId;  /* Stable identity of the Card being viewed or changed */
        std::wstring title;   /* retained title when the source is unavailable */
    };


    //A saved local-day direction and its chosen priorities.
    /********************************************************************************************/
    /** @struct        DailyPlan
     *  @brief      Owns direction and priority selections for one local calendar date
     */
    /********************************************************************************************/
    struct DailyPlan
    {

        std::wstring date;                    /* Calendar value or stored date document being inspected */
        std::wstring direction;               /* Controls showing the saved daily direction and chosen priorities */
        std::vector<PriorityLink> priorities; /* Owner-qualified Card links chosen for this daily plan */
    };


    //The complete persisted workspace: Boards, Activity, and saved preferences
    /********************************************************************************************/
    /** @struct        Workspace
     *  @brief      Retains the local Boards, preferences, templates, and planning history
     */
    /********************************************************************************************/
    struct Workspace
    {

        std::wstring selectedBoardId;        /* ID of the Board shown at launch */
        std::vector<Board> boards;           /* all Boards in order */
        std::vector<ActivityEntry> activity; /* newest-first change history, capped at 100 */
        bool weekStartsOnSunday{};           /* weekday display-order preference */
        bool demoBoardsSeeded{};             /* Projects and Study seeded exactly once */
        std::vector<DailyPlan> dailyPlans{}; /* saved direction and priorities by local date */
        std::wstring profilePhoto{};         /* encoded local PNG thumbnail */
        std::wstring profileDisplayName{};   /* optional local avatar name */
        bool richSampleContentSeeded{};      /* one-time pristine demo enrichment and example-template seeding */
        double myDayHeightRatio{};           /* zero fits content; otherwise saved fraction of the Board area */
        std::vector<List> listTemplates{};   /* independent reusable Lists */
        DailyAppearance appearance{};        /* Local editable daily mood preferences, included in exports. */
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
