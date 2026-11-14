#include <winrt/base.h>
#include "DemoWorkspace.h"

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

#include <fstream>
#include <iterator>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

using namespace winrt;
using namespace Windows::Data::Json;

namespace
{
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

    Board board{text(boardPayload, L"title"), {}};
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
