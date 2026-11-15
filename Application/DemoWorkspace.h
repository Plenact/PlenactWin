#pragma once

#include <string>
#include <vector>
#include <windows.h>

#ifdef GetObject
#undef GetObject
#endif

namespace demo
{
    struct ChecklistItem
    {
        std::wstring title;
        std::wstring kind;
        bool completed{};
    };

    struct Checklist
    {
        std::wstring title;
        std::vector<ChecklistItem> items;
    };

    struct Card
    {
        std::wstring id;
        std::wstring title;
        std::wstring description;
        std::wstring location;
        std::wstring start;
        std::wstring due;
        std::vector<std::wstring> labels;
        std::vector<Checklist> checklists;
    };

    struct List
    {
        std::wstring id;
        std::wstring title;
        std::vector<Card> cards;
    };

    struct BoardView
    {
        std::wstring id;
        std::wstring title;
        std::vector<std::wstring> listIds;
    };

    struct Board
    {
        std::wstring title;
        std::vector<List> lists;
        std::wstring id;
        bool followsCurrentWeek{};
        bool todayUsesWeekday{};
        bool isWeekBoard{};
        std::vector<BoardView> views;
    };

    struct ActivityEntry
    {
        std::wstring id;
        std::wstring timestamp;
        std::wstring description;
    };

    struct Workspace
    {
        std::wstring selectedBoardId;
        std::vector<Board> boards;
        std::vector<ActivityEntry> activity;
        bool weekStartsOnSunday{};
        bool demoBoardsSeeded{};
    };

    Board loadWorkspace(std::wstring const& path);
    Board parseWorkspace(std::string const& json);
    Board makeDemoBoard(Board board);
    bool ensureDemoWeekLists(Board& board);
    bool ensureDemoBoards(Workspace& workspace);
    std::vector<std::wstring> todayListTitles();
    bool ensureTodayLists(Board& board);
    std::wstring currentDayTitle(SYSTEMTIME date);
    bool ensureCurrentDayList(Board& board, SYSTEMTIME date);
    BoardView createBoardView(Board const& board, std::wstring title,
                              std::vector<std::wstring> listIds);
    std::vector<std::size_t> viewListIndices(Board const& board, std::wstring const& viewId);
    std::wstring deleteCard(Board& board, std::wstring const& listId,
                            std::wstring const& cardId);
    SYSTEMTIME calendarDayOffset(SYSTEMTIME date, int days);
    std::wstring currentWeekTitle(SYSTEMTIME date);
    bool updateWeekBoardTitles(Workspace& workspace, SYSTEMTIME date);
    std::vector<std::wstring> weekDayTitles(bool weekStartsOnSunday);
    Workspace loadOrCreateWorkspace(std::wstring const& path, Board initialBoard);
    Workspace loadWorkspaceStore(std::wstring const& path);
    Workspace parseWorkspaceStore(std::string const& json);
    std::string serializeWorkspaceStore(Workspace const& workspace);
    void saveWorkspaceStore(std::wstring const& path, Workspace const& workspace);
    bool isValidCalendarDate(std::wstring const& value);
    bool cardScheduledBetween(Card const& card, std::wstring const& firstDate,
                              std::wstring const& lastDate);
    std::wstring createId();
    Board createBoard(std::wstring title);
    std::wstring deleteBoard(Workspace& workspace, std::wstring const& id);
    List createList(std::wstring title);
    Card createCard(std::wstring title, std::wstring notes);
    bool moveCard(Board& board, std::size_t sourceList, std::size_t sourceCard,
                  std::size_t targetList, std::size_t insertionIndex);
    bool moveList(Board& board, std::size_t sourceList, std::size_t insertionIndex);
}
