#pragma once

#include <string>
#include <vector>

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

    struct Board
    {
        std::wstring title;
        std::vector<List> lists;
    };

    Board loadWorkspace(std::wstring const& path);
    Board parseWorkspace(std::string const& json);
    Board makeDemoBoard(Board board);
    bool moveCard(Board& board, std::size_t sourceList, std::size_t sourceCard,
                  std::size_t targetList, std::size_t insertionIndex);
    bool moveList(Board& board, std::size_t sourceList, std::size_t insertionIndex);
}
