#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

#include "..\..\Application\DemoWorkspace.h"
#include "..\..\Application\TodaySlogan.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace winrt;
using namespace Windows::Data::Json;

namespace
{
    void require(bool condition, char const* message)
    {
        if (!condition) {
            throw std::runtime_error(message);
        }
    }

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

    SYSTEMTIME calendarDate(WORD year, WORD month, WORD day, WORD hour = 0)
    {
        SYSTEMTIME result{};
        result.wYear = year;
        result.wMonth = month;
        result.wDay = day;
        result.wHour = hour;
        return result;
    }
}

int wmain(int argc, wchar_t** argv)
{
    try {
        require(argc == 2, "Pass the fixture path as the only argument.");
        init_apartment();
        require(demo::ui::sloganOn(calendarDate(2026, 10, 15))
                    == L"small steps today, bringing your plans to life",
                "The daily slogan must start at the iOS catalog anchor.");
        require(demo::ui::sloganOn(calendarDate(2026, 11, 14, 23))
                    == L"begin again today, with patience on your side"
                    && demo::ui::sloganOn(calendarDate(2026, 11, 14, 0))
                        == demo::ui::sloganOn(calendarDate(2026, 11, 14, 23)),
                "The daily slogan must match the iOS sequence and remain stable all day.");
        require(demo::ui::sloganOn(calendarDate(2026, 10, 14))
                    == demo::ui::todaySlogans.back()
                    && demo::ui::sloganOn(calendarDate(2026, 12, 14))
                        == demo::ui::todaySlogans.front(),
                "The daily slogan cycle must wrap correctly around its anchor.");

        std::ifstream file(argv[1], std::ios::binary);
        require(file.is_open(), "Could not open fixture.");
        std::string json{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

        auto board = demo::parseWorkspace(json);
        require(board.title == L"Synthetic board" && board.lists.size() == 1, "Board mismatch.");
        auto const& list = board.lists.at(0);
        require(list.title == L"Today" && list.cards.size() == 1, "List mismatch.");
        auto const& card = list.cards.at(0);
        require(card.title == L"Gym — synthetic sample", "Card title mismatch.");
        require(card.start == L"2026-10-24T07:00:00.000 (America/Chicago)", "Start mismatch.");
        require(card.due == L"2026-10-24", "Due mismatch.");
        require(card.labels.size() == 1 && card.labels[0] == L"Example label", "Label mismatch.");
        require(card.checklists.size() == 1 && card.checklists[0].items.size() == 4,
                "Checklist mismatch.");
        require(card.checklists[0].items[2].kind == L"Action detail", "Checklist kind mismatch.");

        auto demoBoard = demo::makeDemoBoard(board);
        require(board.lists.size() == 1, "The fixture Board must remain unchanged.");
        require(demoBoard.lists.size() == 5 && demoBoard.lists[0].cards[0].id == card.id,
                "The demo must preserve fixture membership and add sample Lists.");
        require(!demoBoard.lists[1].cards.empty()
                    && !demoBoard.lists[1].cards[0].checklists.empty(),
                "The additional sample Cards must include usable detail.");

        auto moved = demoBoard;
        auto firstId = moved.lists[1].cards[0].id;
        auto secondId = moved.lists[1].cards[1].id;
        auto thirdId = moved.lists[1].cards[2].id;
        require(demo::moveCard(moved, 1, 0, 1, 3)
                    && moved.lists[1].cards[0].id == secondId
                    && moved.lists[1].cards[2].id == firstId,
                "Moving forward within a List must preserve order.");
        require(demo::moveCard(moved, 1, 2, 1, 0)
                    && moved.lists[1].cards[0].id == firstId
                    && moved.lists[1].cards[2].id == thirdId,
                "Moving backward within a List must preserve order.");
        require(!demo::moveCard(moved, 1, 0, 1, 0)
                    && !demo::moveCard(moved, 1, 0, 1, 1),
                "Dropping a Card at its current position must be a no-op.");
        auto details = moved.lists[1].cards[0].checklists[0].items.size();
        require(demo::moveCard(moved, 1, 0, 0, 0)
                    && moved.lists[0].cards[0].id == firstId
                    && moved.lists[0].cards[0].checklists[0].items.size() == details
                    && moved.lists[1].cards[0].id == secondId,
                "Moving between Lists must preserve Card details and insertion order.");
        require(demo::moveCard(moved, 0, 1, 1, moved.lists[1].cards.size())
                    && moved.lists[1].cards.back().id == card.id,
                "Moving to the end of another List must append.");
        require(demo::moveCard(moved, 0, 0, 1, 0) && moved.lists[0].cards.empty(),
                "Moving the last Card must leave an empty List.");
        require(demo::moveCard(moved, 1, 0, 0, 0) && moved.lists[0].cards[0].id == firstId,
                "Moving into an empty List must work.");
        requireFailure([&] { demo::moveCard(moved, 5, 0, 0, 0); },
                       "Invalid source List must fail.");
        requireFailure([&] { demo::moveCard(moved, 0, 1, 1, 0); },
                       "Invalid source Card must fail.");
        requireFailure([&] { demo::moveCard(moved, 0, 0, 1, moved.lists[1].cards.size() + 1); },
                       "Invalid insertion position must fail.");
        require(moved.lists[0].cards[0].id == firstId,
                "Invalid moves must not change the Board.");

        auto listMoves = demoBoard;
        auto todayId = listMoves.lists[0].id;
        auto nextId = listMoves.lists[1].id;
        auto todayCardId = listMoves.lists[0].cards[0].id;
        require(demo::moveList(listMoves, 0, listMoves.lists.size())
                    && listMoves.lists[0].id == nextId
                    && listMoves.lists.back().id == todayId
                    && listMoves.lists.back().cards[0].id == todayCardId,
                "Moving a List to the end must preserve its Cards and other List order.");
        require(demo::moveList(listMoves, listMoves.lists.size() - 1, 0)
                    && listMoves.lists[0].id == todayId && listMoves.lists[1].id == nextId,
                "Moving a List to the beginning must preserve order.");
        require(!demo::moveList(listMoves, 0, 0) && !demo::moveList(listMoves, 0, 1),
                "Dropping a List at its current position must be a no-op.");
        requireFailure([&] { demo::moveList(listMoves, listMoves.lists.size(), 0); },
                       "Invalid source List must fail.");
        requireFailure([&] { demo::moveList(listMoves, 0, listMoves.lists.size() + 1); },
                       "Invalid List insertion position must fail.");
        require(listMoves.lists[0].id == todayId && listMoves.lists[1].id == nextId,
                "Invalid List moves must not change the Board.");

        requireFailure([] { demo::loadWorkspace(L"missing-demo-workspace.json"); },
                       "Missing file should fail.");
        requireFailure([] { demo::parseWorkspace("{invalid"); }, "Malformed JSON should fail.");
        auto root = JsonObject::Parse(to_hstring(json));
        auto content = root.GetNamedObject(L"planning").GetNamedObject(L"content");
        auto boardPayload = content.GetNamedArray(L"collections").GetObjectAt(0).GetNamedObject(L"payload");
        auto listIds = boardPayload.GetNamedArray(L"list_ids");
        listIds.Append(JsonValue::CreateStringValue(L"missing-id"));
        requireFailure([&] { demo::parseWorkspace(to_string(root.Stringify())); },
                       "Missing List reference should fail.");
        listIds.RemoveAtEnd();
        listIds.Append(listIds.GetAt(0));
        requireFailure([&] { demo::parseWorkspace(to_string(root.Stringify())); },
                       "Duplicate List reference should fail.");
        listIds.RemoveAtEnd();
        auto listPayload = content.GetNamedArray(L"lists").GetObjectAt(0).GetNamedObject(L"payload");
        listPayload.SetNamedValue(L"collection_id", JsonValue::CreateStringValue(L"wrong-parent"));
        requireFailure([&] { demo::parseWorkspace(to_string(root.Stringify())); },
                       "Incorrect List parent should fail.");
        listPayload.SetNamedValue(L"collection_id", JsonValue::CreateStringValue(
            L"20000000-0000-4000-8000-000000000002"));
        auto clonedList = JsonObject::Parse(content.GetNamedArray(L"lists").GetObjectAt(0).Stringify());
        clonedList.SetNamedValue(L"id", JsonValue::CreateStringValue(L"second-list"));
        clonedList.GetNamedObject(L"payload").SetNamedValue(L"title", JsonValue::CreateStringValue(L"Second"));
        clonedList.GetNamedObject(L"payload").SetNamedValue(L"card_ids", JsonArray());
        content.GetNamedArray(L"lists").Append(clonedList);
        listIds.InsertAt(0, JsonValue::CreateStringValue(L"second-list"));
        auto reordered = demo::parseWorkspace(to_string(root.Stringify()));
        require(reordered.lists.size() == 2 && reordered.lists[0].title == L"Second"
                    && reordered.lists[1].title == L"Today",
                "List order must follow Board references.");
        auto due = content.GetNamedArray(L"cards").GetObjectAt(0).GetNamedObject(L"payload")
                       .GetNamedObject(L"due");
        due.SetNamedValue(L"date", JsonValue::CreateStringValue(L"2026-02-30"));
        requireFailure([&] { demo::parseWorkspace(to_string(root.Stringify())); },
                       "Invalid date should fail.");
        std::cout << "DemoWorkspace tests passed.\n";
        return 0;
    } catch (hresult_error const& error) {
        std::cerr << "WinRT error: " << to_string(error.message()) << '\n';
    } catch (std::exception const& error) {
        std::cerr << error.what() << '\n';
    }
    return 1;
}
