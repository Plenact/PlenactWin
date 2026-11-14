#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

#include "..\..\Project\WinUI\DemoWorkspace.h"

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
}

int wmain(int argc, wchar_t** argv)
{
    try {
        require(argc == 2, "Pass the fixture path as the only argument.");
        init_apartment();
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
