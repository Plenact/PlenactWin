#include <winrt/base.h>
#include "DemoWorkspace.h"

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <objbase.h>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <windows.h>

#ifdef GetObject
#undef GetObject
#endif

using namespace winrt;
using namespace Windows::Data::Json;

namespace
{
    template<typename T>
    bool moveWithin(std::vector<T>& items, std::size_t source, std::size_t insertionIndex)
    {
        if (source >= items.size() || insertionIndex > items.size()) {
            throw std::out_of_range("Invalid move.");
        }
        if (insertionIndex == source || insertionIndex == source + 1) {
            return false;
        }
        if (insertionIndex < source) {
            std::rotate(items.begin() + insertionIndex, items.begin() + source,
                        items.begin() + source + 1);
        } else {
            std::rotate(items.begin() + source, items.begin() + source + 1,
                        items.begin() + insertionIndex);
        }
        return true;
    }

    std::wstring text(JsonObject const& object, wchar_t const* key)
    {
        return std::wstring(object.GetNamedString(key));
    }

    std::wstring optionalText(JsonObject const& object, wchar_t const* key)
    {
        auto value = object.GetNamedValue(key);
        if (value.ValueType() == JsonValueType::Null) {
            return {};
        }
        return std::wstring(value.GetString());
    }

    int number(std::wstring const& value, std::size_t offset, std::size_t length)
    {
        int result = 0;
        for (std::size_t index = offset; index < offset + length; ++index) {
            if (value[index] < L'0' || value[index] > L'9') {
                return -1;
            }
            result = result * 10 + value[index] - L'0';
        }
        return result;
    }

    bool validDate(std::wstring const& value)
    {
        if (value.size() != 10 || value[4] != L'-' || value[7] != L'-') {
            return false;
        }
        int year = number(value, 0, 4);
        int month = number(value, 5, 2);
        int day = number(value, 8, 2);
        if (year < 1 || month < 1 || month > 12 || day < 1) {
            return false;
        }
        int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) {
            days[1] = 29;
        }
        return day <= days[month - 1];
    }

    bool validTime(std::wstring const& value)
    {
        if ((value.size() != 8 && value.size() != 12)
            || value[2] != L':' || value[5] != L':'
            || (value.size() == 12 && (value[8] != L'.' || number(value, 9, 3) < 0))) {
            return false;
        }
        int hour = number(value, 0, 2);
        int minute = number(value, 3, 2);
        int second = number(value, 6, 2);
        return hour >= 0 && hour < 24 && minute >= 0 && minute < 60
            && second >= 0 && second < 60;
    }

    std::wstring dateText(JsonObject const& object, wchar_t const* key)
    {
        auto value = object.GetNamedValue(key);
        if (value.ValueType() == JsonValueType::Null) {
            return {};
        }

        auto date = value.GetObject();
        auto kind = date.GetNamedString(L"kind");
        if (kind == L"date") {
            auto result = text(date, L"date");
            if (!validDate(result)) {
                throw std::runtime_error("Invalid date in demo workspace.");
            }
            return result;
        }
        if (kind == L"time") {
            auto result = text(date, L"time");
            if (!validTime(result)) {
                throw std::runtime_error("Invalid time in demo workspace.");
            }
            return result;
        }
        if (kind == L"date_and_time") {
            auto result = text(date, L"local_date_time");
            auto zone = text(date, L"time_zone");
            if (result.size() < 19 || result[10] != L'T' || !validDate(result.substr(0, 10))
                || !validTime(result.substr(11)) || zone.empty()) {
                throw std::runtime_error("Invalid local date-time in demo workspace.");
            }
            return result + L" (" + zone + L")";
        }
        throw std::runtime_error("Unsupported date kind in demo workspace.");
    }

    std::unordered_map<std::wstring, JsonObject> records(JsonArray const& array,
                                                        wchar_t const* recordType)
    {
        std::unordered_map<std::wstring, JsonObject> result;
        for (auto const& value : array) {
            auto record = value.GetObject();
            auto id = text(record, L"id");
            if (id.empty() || text(record, L"record_type") != recordType) {
                throw std::runtime_error("Invalid record type or ID in demo workspace.");
            }
            if (!result.emplace(id, record.GetNamedObject(L"payload")).second) {
                throw std::runtime_error("Duplicate record ID in demo workspace.");
            }
        }
        return result;
    }

    std::vector<std::wstring> references(JsonArray const& array)
    {
        std::vector<std::wstring> result;
        std::unordered_set<std::wstring> seen;
        for (auto const& value : array) {
            std::wstring id(value.GetString());
            if (id.empty() || !seen.insert(id).second) {
                throw std::runtime_error("Empty or duplicate reference in demo workspace.");
            }
            result.push_back(std::move(id));
        }
        return result;
    }

    JsonObject const& resolve(std::unordered_map<std::wstring, JsonObject> const& index,
                              std::wstring const& id)
    {
        auto found = index.find(id);
        if (found == index.end()) {
            throw std::runtime_error("The demo workspace contains a missing record reference.");
        }
        return found->second;
    }

    void setString(JsonObject const& object, wchar_t const* key, std::wstring const& value)
    {
        object.SetNamedValue(key, JsonValue::CreateStringValue(value));
    }

    JsonArray stringArray(std::vector<std::wstring> const& values)
    {
        JsonArray result;
        for (auto const& value : values) {
            result.Append(JsonValue::CreateStringValue(value));
        }
        return result;
    }

    std::vector<std::wstring> readStringArray(JsonArray const& values)
    {
        std::vector<std::wstring> result;
        result.reserve(values.Size());
        for (auto const& value : values) {
            result.emplace_back(value.GetString());
        }
        return result;
    }

    void validateWorkspace(demo::Workspace const& workspace)
    {
        if (workspace.boards.empty()) {
            throw std::runtime_error("The local workspace must contain at least one Board.");
        }

        std::unordered_set<std::wstring> ids;
        bool selectedBoardFound = false;
        for (auto const& board : workspace.boards) {
            if (board.id.empty() || board.title.empty() || !ids.insert(board.id).second) {
                throw std::runtime_error("The local workspace contains an invalid Board.");
            }
            selectedBoardFound = selectedBoardFound || board.id == workspace.selectedBoardId;
            for (auto const& list : board.lists) {
                if (list.id.empty() || list.title.empty() || !ids.insert(list.id).second) {
                    throw std::runtime_error("The local workspace contains an invalid List.");
                }
                for (auto const& card : list.cards) {
                    if (card.id.empty() || card.title.empty() || !ids.insert(card.id).second) {
                        throw std::runtime_error("The local workspace contains an invalid Card.");
                    }
                }
            }
        }
        for (auto const& entry : workspace.activity) {
            if (entry.id.empty() || entry.timestamp.empty() || entry.description.empty()
                || !ids.insert(entry.id).second) {
                throw std::runtime_error("The local workspace contains an invalid Activity entry.");
            }
        }
        if (!selectedBoardFound) {
            throw std::runtime_error("The selected Board is missing from the local workspace.");
        }
    }

    JsonObject serializeCard(demo::Card const& card)
    {
        JsonObject result;
        setString(result, L"id", card.id);
        setString(result, L"title", card.title);
        setString(result, L"notes", card.description);
        setString(result, L"location", card.location);
        setString(result, L"start", card.start);
        setString(result, L"due", card.due);
        result.SetNamedValue(L"labels", stringArray(card.labels));

        JsonArray checklists;
        for (auto const& checklist : card.checklists) {
            JsonObject checklistObject;
            setString(checklistObject, L"title", checklist.title);
            JsonArray items;
            for (auto const& item : checklist.items) {
                JsonObject itemObject;
                setString(itemObject, L"title", item.title);
                setString(itemObject, L"kind", item.kind);
                itemObject.SetNamedValue(L"completed",
                                         JsonValue::CreateBooleanValue(item.completed));
                items.Append(itemObject);
            }
            checklistObject.SetNamedValue(L"items", items);
            checklists.Append(checklistObject);
        }
        result.SetNamedValue(L"checklists", checklists);
        return result;
    }

    demo::Card parseStoredCard(JsonObject const& object)
    {
        demo::Card result{text(object, L"id"), text(object, L"title"), text(object, L"notes"),
                          text(object, L"location"), text(object, L"start"), text(object, L"due"),
                          readStringArray(object.GetNamedArray(L"labels")), {}};
        for (auto const& checklistValue : object.GetNamedArray(L"checklists")) {
            auto checklistObject = checklistValue.GetObject();
            demo::Checklist checklist{text(checklistObject, L"title"), {}};
            for (auto const& itemValue : checklistObject.GetNamedArray(L"items")) {
                auto item = itemValue.GetObject();
                checklist.items.push_back({text(item, L"title"), text(item, L"kind"),
                                           item.GetNamedBoolean(L"completed")});
            }
            result.checklists.push_back(std::move(checklist));
        }
        return result;
    }

    std::optional<std::wstring> scheduledDate(std::wstring const& value)
    {
        if (value.empty() || value.size() < 10 || value[4] != L'-') {
            return std::nullopt;
        }
        auto date = value.substr(0, 10);
        if (!validDate(date)) {
            throw std::runtime_error("The local workspace contains an invalid Card date.");
        }
        return date;
    }
}

demo::Board demo::loadWorkspace(std::wstring const& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Could not open the local demo workspace file.");
    }
    std::string json{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    if (file.bad()) {
        throw std::runtime_error("Could not read the local demo workspace file.");
    }

    return parseWorkspace(json);
}

demo::Board demo::parseWorkspace(std::string const& json)
{
    auto root = JsonObject::Parse(to_hstring(json));
    if (root.GetNamedString(L"user_data_model_version") != L"1.0") {
        throw std::runtime_error("The demo requires User Data Model version 1.0.");
    }
    auto content = root.GetNamedObject(L"planning").GetNamedObject(L"content");
    auto collectionsArray = content.GetNamedArray(L"collections");
    records(collectionsArray, L"collection");
    auto lists = records(content.GetNamedArray(L"lists"), L"list");
    auto cards = records(content.GetNamedArray(L"cards"), L"card");
    auto labels = records(root.GetNamedArray(L"labels"), L"label");

    JsonObject boardPayload{nullptr};
    std::wstring boardId;
    for (auto const& value : collectionsArray) {
        auto record = value.GetObject();
        auto payload = record.GetNamedObject(L"payload");
        if (payload.GetNamedString(L"title") == L"Synthetic board"
            && payload.GetNamedString(L"kind") == L"board"
            && !payload.GetNamedBoolean(L"archived")) {
            if (boardPayload) {
                throw std::runtime_error("The demo workspace has multiple matching Boards.");
            }
            boardPayload = payload;
            boardId = text(record, L"id");
        }
    }
    if (!boardPayload) {
        throw std::runtime_error("The Synthetic board was not found in the demo workspace.");
    }

    Board board{text(boardPayload, L"title"), {}, boardId};
    for (auto const& listId : references(boardPayload.GetNamedArray(L"list_ids"))) {
        auto const& listPayload = resolve(lists, listId);
        if (text(listPayload, L"collection_id") != boardId
            || listPayload.GetNamedBoolean(L"archived")) {
            throw std::runtime_error("Invalid Board/List membership in demo workspace.");
        }
        List list{listId, text(listPayload, L"title"), {}};
        for (auto const& cardId : references(listPayload.GetNamedArray(L"card_ids"))) {
            auto const& payload = resolve(cards, cardId);
            if (text(payload, L"list_id") != listId || payload.GetNamedBoolean(L"archived")) {
                throw std::runtime_error("Invalid List/Card membership in demo workspace.");
            }
            Card card{cardId, text(payload, L"title"), optionalText(payload, L"description_override"),
                      optionalText(payload, L"location"), dateText(payload, L"start"),
                      dateText(payload, L"due"), {}, {}};
            for (auto const& labelId : references(payload.GetNamedArray(L"label_ids"))) {
                card.labels.push_back(text(resolve(labels, labelId), L"name"));
            }
            for (auto const& checklistValue : payload.GetNamedArray(L"checklists")) {
                auto checklistObject = checklistValue.GetObject();
                Checklist checklist{text(checklistObject, L"title"), {}};
                for (auto const& itemValue : checklistObject.GetNamedArray(L"items")) {
                    auto item = itemValue.GetObject();
                    auto kind = text(item.GetNamedObject(L"content"), L"kind");
                    if (kind == L"standard") {
                        kind = L"Action";
                    } else if (kind == L"linked_card") {
                        kind = L"Linked card";
                    } else if (kind == L"action_detail") {
                        kind = L"Action detail";
                    } else if (kind == L"web_link") {
                        kind = L"Web link";
                    } else {
                        throw std::runtime_error("Unsupported checklist item in demo workspace.");
                    }
                    checklist.items.push_back({text(item, L"title"), kind,
                                               item.GetNamedBoolean(L"completed")});
                }
                card.checklists.push_back(std::move(checklist));
            }
            list.cards.push_back(std::move(card));
        }
        board.lists.push_back(std::move(list));
    }
    return board;
}

demo::Workspace demo::loadOrCreateWorkspace(std::wstring const& path, Board initialBoard)
{
    std::error_code error;
    bool exists = std::filesystem::exists(std::filesystem::path(path), error);
    if (error) {
        throw std::filesystem::filesystem_error(
            "Could not inspect the local workspace file.", std::filesystem::path(path), error);
    }
    if (exists) {
        return loadWorkspaceStore(path);
    }

    Workspace workspace{initialBoard.id, {std::move(initialBoard)}};
    saveWorkspaceStore(path, workspace);
    return workspace;
}

demo::Workspace demo::loadWorkspaceStore(std::wstring const& path)
{
    std::ifstream file(std::filesystem::path(path), std::ios::binary);
    if (!file) {
        throw std::runtime_error("Could not open the local workspace file.");
    }
    std::string json{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    if (file.bad()) {
        throw std::runtime_error("Could not read the local workspace file.");
    }
    return parseWorkspaceStore(json);
}

demo::Workspace demo::parseWorkspaceStore(std::string const& json)
{
    auto root = JsonObject::Parse(to_hstring(json));
    if (root.GetNamedNumber(L"store_version") != 1) {
        throw std::runtime_error("The local workspace uses an unsupported format version.");
    }

    Workspace result{text(root, L"selected_board_id"), {}, {}, false};
    if (root.HasKey(L"week_starts_on_sunday")) {
        result.weekStartsOnSunday = root.GetNamedBoolean(L"week_starts_on_sunday");
    }
    for (auto const& boardValue : root.GetNamedArray(L"boards")) {
        auto boardObject = boardValue.GetObject();
        Board board{text(boardObject, L"title"), {}, text(boardObject, L"id")};
        for (auto const& listValue : boardObject.GetNamedArray(L"lists")) {
            auto listObject = listValue.GetObject();
            List list{text(listObject, L"id"), text(listObject, L"title"), {}};
            for (auto const& cardValue : listObject.GetNamedArray(L"cards")) {
                list.cards.push_back(parseStoredCard(cardValue.GetObject()));
            }
            board.lists.push_back(std::move(list));
        }
        result.boards.push_back(std::move(board));
    }
    if (root.HasKey(L"activity")) {
        for (auto const& activityValue : root.GetNamedArray(L"activity")) {
            auto activityObject = activityValue.GetObject();
            result.activity.push_back({text(activityObject, L"id"),
                                       text(activityObject, L"timestamp"),
                                       text(activityObject, L"description")});
        }
    }
    validateWorkspace(result);
    return result;
}

std::string demo::serializeWorkspaceStore(Workspace const& workspace)
{
    validateWorkspace(workspace);
    JsonObject root;
    root.SetNamedValue(L"store_version", JsonValue::CreateNumberValue(1));
    setString(root, L"selected_board_id", workspace.selectedBoardId);
    root.SetNamedValue(L"week_starts_on_sunday",
                       JsonValue::CreateBooleanValue(workspace.weekStartsOnSunday));

    JsonArray boards;
    for (auto const& board : workspace.boards) {
        JsonObject boardObject;
        setString(boardObject, L"id", board.id);
        setString(boardObject, L"title", board.title);

        JsonArray lists;
        for (auto const& list : board.lists) {
            JsonObject listObject;
            setString(listObject, L"id", list.id);
            setString(listObject, L"title", list.title);
            JsonArray cards;
            for (auto const& card : list.cards) {
                cards.Append(serializeCard(card));
            }
            listObject.SetNamedValue(L"cards", cards);
            lists.Append(listObject);
        }
        boardObject.SetNamedValue(L"lists", lists);
        boards.Append(boardObject);
    }
    root.SetNamedValue(L"boards", boards);

    JsonArray activity;
    for (auto const& entry : workspace.activity) {
        JsonObject activityObject;
        setString(activityObject, L"id", entry.id);
        setString(activityObject, L"timestamp", entry.timestamp);
        setString(activityObject, L"description", entry.description);
        activity.Append(activityObject);
    }
    root.SetNamedValue(L"activity", activity);
    return to_string(root.Stringify());
}

void demo::saveWorkspaceStore(std::wstring const& path, Workspace const& workspace)
{
    auto const destination = std::filesystem::path(path);
    auto const parent = destination.parent_path();
    if (!parent.empty()) {
        std::error_code error;
        std::filesystem::create_directories(parent, error);
        if (error) {
            throw std::filesystem::filesystem_error(
                "Could not create the local workspace directory.", parent, error);
        }
    }

    auto temporary = destination;
    temporary += L"." + createId() + L".tmp";
    auto const json = serializeWorkspaceStore(workspace);
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    if (!file) {
        throw std::runtime_error("Could not create a temporary local workspace file.");
    }
    file.write(json.data(), static_cast<std::streamsize>(json.size()));
    file.flush();
    if (!file) {
        throw std::runtime_error("Could not write the local workspace file.");
    }
    file.close();
    if (!file) {
        throw std::runtime_error("Could not finish writing the local workspace file.");
    }

    if (!MoveFileExW(temporary.c_str(), destination.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
                                "Could not replace the local workspace file.");
    }
}

bool demo::cardScheduledBetween(Card const& card, std::wstring const& firstDate,
                                std::wstring const& lastDate)
{
    if (!validDate(firstDate) || !validDate(lastDate) || firstDate > lastDate) {
        throw std::invalid_argument("Invalid schedule date range.");
    }
    auto start = scheduledDate(card.start);
    auto due = scheduledDate(card.due);
    if (start && due) {
        return *start <= lastDate && *due >= firstDate;
    }
    auto const& date = start ? start : due;
    return date && *date >= firstDate && *date <= lastDate;
}

bool demo::isValidCalendarDate(std::wstring const& value)
{
    return validDate(value);
}

std::wstring demo::createId()
{
    GUID id{};
    if (FAILED(CoCreateGuid(&id))) {
        throw std::runtime_error("Could not create a local workspace record ID.");
    }
    wchar_t textValue[40]{};
    if (StringFromGUID2(id, textValue, static_cast<int>(std::size(textValue))) == 0) {
        throw std::runtime_error("Could not format a local workspace record ID.");
    }
    return textValue;
}

demo::Board demo::createBoard(std::wstring title)
{
    return {std::move(title), {}, createId()};
}

demo::List demo::createList(std::wstring title)
{
    return {createId(), std::move(title), {}};
}

demo::Card demo::createCard(std::wstring title, std::wstring notes)
{
    return {createId(), std::move(title), std::move(notes), {}, {}, {}, {}, {}};
}

std::vector<std::wstring> demo::weekDayTitles(bool weekStartsOnSunday)
{
    if (weekStartsOnSunday) {
        return {L"Sunday", L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday"};
    }
    return {L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday", L"Sunday"};
}

bool demo::ensureDemoWeekLists(Board& board)
{
    std::vector<List> samples{
        {L"demo-day-monday", L"Monday", {
            {L"demo-day-monday-1", L"Choose a focus for the week", L"Pick a few things that matter most.",
             L"", L"", L"", {L"Planning"}, {}},
            {L"demo-day-monday-2", L"Make progress on one priority", L"Give the most important task a clear first step.",
             L"", L"", L"", {}, {}},
            {L"demo-day-monday-3", L"Reset the workspace", L"Leave tomorrow a little easier to begin.",
             L"", L"", L"", {}, {}}
        }},
        {L"demo-day-tuesday", L"Tuesday", {
            {L"demo-day-tuesday-1", L"Check today's plan", L"Adjust the day to match what matters now.",
             L"", L"", L"", {}, {}},
            {L"demo-day-tuesday-2", L"Try one creative step", L"Make a little room to explore an idea.",
             L"", L"", L"", {L"Personal"}, {}},
            {L"demo-day-tuesday-3", L"Take a proper break", L"Step away and return with a bit more space.",
             L"", L"", L"", {}, {}}
        }},
        {L"demo-day-wednesday", L"Wednesday", {
            {L"demo-day-wednesday-1", L"Pause for a midweek check-in", L"Notice what's working and what can wait.",
             L"", L"", L"", {L"Planning"}, {}},
            {L"demo-day-wednesday-2", L"Clear a small task", L"Choose one finishable item and close the loop.",
             L"", L"", L"", {}, {}},
            {L"demo-day-wednesday-3", L"Get outside for a walk", L"Make room for fresh air between plans.",
             L"", L"", L"", {}, {}}
        }},
        {L"demo-day-thursday", L"Thursday", {
            {L"demo-day-thursday-1", L"Make room for deep work", L"Protect a calm block for focused progress.",
             L"", L"", L"", {}, {}},
            {L"demo-day-thursday-2", L"Handle one lingering task", L"Keep the next step small and clear.",
             L"", L"", L"", {}, {}},
            {L"demo-day-thursday-3", L"Leave space for creativity", L"Follow a thought without rushing it.",
             L"", L"", L"", {L"Personal"}, {}}
        }},
        {L"demo-day-friday", L"Friday", {
            {L"demo-day-friday-1", L"Close the loop on priorities", L"Finish, reschedule, or consciously set aside each item.",
             L"", L"", L"", {L"Planning"}, {}},
            {L"demo-day-friday-2", L"Capture what worked", L"Save a note that will help next week.",
             L"", L"", L"", {}, {}},
            {L"demo-day-friday-3", L"Choose a restful weekend plan", L"Keep the plan gentle and flexible.",
             L"", L"", L"", {}, {}}
        }},
        {L"demo-day-saturday", L"Saturday", {
            {L"demo-day-saturday-1", L"Start with a slower morning", L"Let the day begin without a rush.",
             L"", L"", L"", {}, {}},
            {L"demo-day-saturday-2", L"Spend a little time outdoors", L"Choose a nearby place that feels easy.",
             L"", L"", L"", {}, {}},
            {L"demo-day-saturday-3", L"Make time for people", L"Reach out or enjoy an unhurried visit.",
             L"", L"", L"", {L"Personal"}, {}}
        }},
        {L"demo-day-sunday", L"Sunday", {
            {L"demo-day-sunday-1", L"Review the week gently", L"Notice progress without turning it into a score.",
             L"", L"", L"", {L"Planning"}, {}},
            {L"demo-day-sunday-2", L"Prepare one thing for Monday", L"Make the next beginning a little easier.",
             L"", L"", L"", {}, {}},
            {L"demo-day-sunday-3", L"Rest without a checklist", L"Leave room for whatever helps you recharge.",
             L"", L"", L"", {}, {}}
        }}
    };
    bool changed = false;
    for (auto& sample : samples) {
        auto existing = std::find_if(board.lists.begin(), board.lists.end(),
            [&sample](auto const& list) {
                return list.id == sample.id || list.title == sample.title;
            });
        if (existing == board.lists.end()) {
            board.lists.push_back(std::move(sample));
            changed = true;
        }
    }
    return changed;
}

demo::Board demo::makeDemoBoard(Board board)
{
    board.lists.push_back({L"demo-next", L"Next up", {
        {L"demo-next-1", L"Plan a creative afternoon", L"Make a little room for a project you enjoy.",
         L"", L"", L"", {L"Personal"}, {
             {L"A few ideas", {{L"Choose a project", L"Action", true},
                               {L"Gather supplies", L"Action", false},
                               {L"Set aside some time", L"Action", false}}}
         }},
        {L"demo-next-2", L"Refresh the reading list", L"A small collection of things to explore.",
         L"", L"", L"", {}, {}},
        {L"demo-next-3", L"Take a walk", L"A little time outside can make space to think.",
         L"", L"", L"", {}, {}}
    }});
    board.lists.push_back({L"demo-week", L"This week", {
        {L"demo-week-1", L"Sketch out the week", L"Pick a few things that matter most.",
         L"", L"", L"", {L"Planning"}, {
             {L"Weekly reset", {{L"Review what's ahead", L"Action", true},
                                {L"Choose priorities", L"Action", false}}}
         }},
        {L"demo-week-2", L"Try a new recipe", L"Find something simple and seasonal.",
         L"", L"", L"", {}, {}},
        {L"demo-week-3", L"Make time to recharge", L"Leave a little breathing room in the week.",
         L"", L"", L"", {}, {}}
    }});
    board.lists.push_back({L"demo-ideas", L"Ideas", {
        {L"demo-ideas-1", L"Start a small garden", L"A place to collect ideas for growing things.",
         L"", L"", L"", {L"Idea"}, {}},
        {L"demo-ideas-2", L"Explore a new place", L"Save inspiration for a future outing.",
         L"", L"", L"", {}, {}},
        {L"demo-ideas-3", L"Make something by hand", L"Keep this idea for a quiet day.",
         L"", L"", L"", {}, {}}
    }});
    board.lists.push_back({L"demo-later", L"Later", {
        {L"demo-later-1", L"Organize the bookshelf", L"A gentle project for another day.",
         L"", L"", L"", {}, {}},
        {L"demo-later-2", L"Gather favorite photos", L"Collect a few moments worth remembering.",
         L"", L"", L"", {}, {}}
    }});
    ensureDemoWeekLists(board);
    return board;
}

bool demo::moveCard(Board& board, std::size_t sourceList, std::size_t sourceCard,
                    std::size_t targetList, std::size_t insertionIndex)
{
    auto& source = board.lists.at(sourceList).cards;
    auto& target = board.lists.at(targetList).cards;
    if (sourceCard >= source.size() || insertionIndex > target.size()) {
        throw std::out_of_range("Invalid Card move.");
    }
    if (sourceList == targetList) {
        return moveWithin(source, sourceCard, insertionIndex);
    } else {
        target.reserve(target.size() + 1);
        target.insert(target.begin() + insertionIndex, std::move(source[sourceCard]));
        source.erase(source.begin() + sourceCard);
    }
    return true;
}

bool demo::moveList(Board& board, std::size_t sourceList, std::size_t insertionIndex)
{
    return moveWithin(board.lists, sourceList, insertionIndex);
}
