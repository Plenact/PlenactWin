/**************************************************************************************************/
/** @file       DemoWorkspace.cpp
 *  @brief      Plenact workspace model: fixture decoding, local persistence, and Board operations
 *  @details    Decodes the checked-in Model 1.0 synthetic fixture, loads and saves the editable
 *              workspace at %LOCALAPPDATA%\Plenact\workspace.json, maintains week Boards and
 *              Today Lists, seeds the demo Boards once, and implements Board/List/Card editing
 *              with validation. UI-independent and covered by Test\WinUI\DemoWorkspaceTest.cpp
 */
/**************************************************************************************************/

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

//Project Includes
#include <winrt/base.h>
#include "DemoWorkspace.h"

//Library Includes
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

//Standard Library Includes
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


//************************************************************************************************//
//                                       PRIVATE COMPONENTS                                       //
//************************************************************************************************//

/**************************************************************************************************/
/** @name       Anonymous namespace (DemoWorkspace.cpp)
 *  @brief      Workspace parsing, serialization, and collection helpers
 *  @details    Converts JSON records, checks calendar/input values, and supports internal model and persistence operations.
 */
/**************************************************************************************************/

namespace
{

    /**********************************************************************************************/
    /** @fn         template<typename T> bool moveWithin(std::vector<T>& items, std::size_t source,
     *                                                   std::size_t insertionIndex)
     *  @brief      Moves one element of a vector to a new insertion position
     *  @details    Rotates the affected range in place; a no-op when the insertion point equals
     *              the element's current position
     *
     *  @param    [in,out]  items           vector holding the element
     *  @param    [in]      source          index of the element to move
     *  @param    [in]      insertionIndex  position the element is inserted before
     *
     *  @return   (bool) true when the order changed
     *
     *  @post   throws std::out_of_range for invalid indices
     */
    /**********************************************************************************************/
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

            std::rotate(items.begin() + insertionIndex, items.begin() + source, items.begin() + source + 1);
        } else {

            std::rotate(items.begin() + source, items.begin() + source + 1, items.begin() + insertionIndex);
        }

        return true;
    }


    /**********************************************************************************************/
    /** @fn         std::wstring text(JsonObject const& object, wchar_t const* key)
     *  @brief      Reads a required string property from a JSON object
     *
     *  @param    [in]  object  JSON object to read
     *  @param    [in]  key     property name
     *
     *  @return   (std::wstring) property value
     */
    /**********************************************************************************************/
    std::wstring text(JsonObject const& object, wchar_t const* key)
    {

        return std::wstring(object.GetNamedString(key));
    }


    /**********************************************************************************************/
    /** @fn         std::wstring optionalText(JsonObject const& object, wchar_t const* key)
     *  @brief      Reads a nullable string property from a JSON object
     *  @details    JSON null yields an empty string
     *
     *  @param    [in]  object  JSON object to read
     *  @param    [in]  key     property name
     *
     *  @return   (std::wstring) property value, or empty when null
     */
    /**********************************************************************************************/
    std::wstring optionalText(JsonObject const& object, wchar_t const* key)
    {

        auto value = object.GetNamedValue(key); /* Current decoded value or display object being prepared for its caller */

        if (value.ValueType() == JsonValueType::Null) {

            return {};
        }

        return std::wstring(value.GetString());
    }


    /**********************************************************************************************/
    /** @fn         int number(std::wstring const& value, std::size_t offset, std::size_t length)
     *  @brief      Parses a fixed-width run of decimal digits
     *
     *  @param    [in]  value   text containing the digits
     *  @param    [in]  offset  index of the first digit
     *  @param    [in]  length  number of digits to read
     *
     *  @return   (int) parsed value, or -1 when a non-digit is found
     *
     *  @pre    offset + length does not exceed value.size()
     */
    /**********************************************************************************************/
    int number(std::wstring const& value, std::size_t offset, std::size_t length)
    {

        int result = 0; /* Result accumulated for the caller of this operation */

        /* Traversal index index; loop continues while index < offset + length */
        for (std::size_t index = offset; index < offset + length; ++index) {

            if (value[index] < L'0' || value[index] > L'9') {

                return -1;
            }

            result = result * 10 + value[index] - L'0';
        }

        return result;
    }


    /**********************************************************************************************/
    /** @fn         bool validDate(std::wstring const& value)
     *  @brief      Validates a YYYY-MM-DD calendar date
     *  @details    Checks format, month range, and day range including leap-year February
     *
     *  @param    [in]  value   candidate date text
     *
     *  @return   (bool) true for a valid calendar date
     */
    /**********************************************************************************************/
    bool validDate(std::wstring const& value)
    {

        if (value.size() != 10 || value[4] != L'-' || value[7] != L'-') {

            return false;
        }

        int year  = number(value, 0, 4); /* Calendar year extracted from the stored date */
        int month = number(value, 5, 2); /* Calendar month used to check valid day ranges */
        int day   = number(value, 8, 2); /* Calendar day or normalized date key used for scheduling */

        if (year < 1 || month < 1 || month > 12 || day < 1) {

            return false;
        }

        int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; /* Month lengths adjusted for the selected leap year */

        if (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) {

            days[1] = 29;
        }

        return day <= days[month - 1];
    }


    /**********************************************************************************************/
    /** @fn         bool validTime(std::wstring const& value)
     *  @brief      Validates an HH:MM:SS or HH:MM:SS.mmm time of day
     *
     *  @param    [in]  value   candidate time text
     *
     *  @return   (bool) true for a valid time of day
     */
    /**********************************************************************************************/
    bool validTime(std::wstring const& value)
    {

        if ((value.size() != 8 && value.size() != 12) || value[2] != L':' || value[5] != L':'
            || (value.size() == 12 && (value[8] != L'.' || number(value, 9, 3) < 0))) {

            return false;
        }

        int hour   = number(value, 0, 2); /* Hour component checked against the supported clock range */
        int minute = number(value, 3, 2); /* Minute component checked against the supported clock range */
        int second = number(value, 6, 2); /* Second component checked against the supported clock range */

        return hour >= 0 && hour < 24 && minute >= 0 && minute < 60 && second >= 0 && second < 60;
    }


    /**********************************************************************************************/
    /** @fn         std::wstring dateText(JsonObject const& object, wchar_t const* key)
     *  @brief      Reads a fixture date value in any of its supported kinds
     *  @details    Supports date, time, and date_and_time payloads; date_and_time values append
     *              the time zone in parentheses
     *
     *  @param    [in]  object  fixture JSON object to read
     *  @param    [in]  key     property name holding the date object
     *
     *  @return   (std::wstring) validated display text, or empty when null
     *
     *  @post   throws std::runtime_error for invalid or unsupported date payloads
     */
    /**********************************************************************************************/
    std::wstring dateText(JsonObject const& object, wchar_t const* key)
    {

        auto value = object.GetNamedValue(key); /* Current decoded value or display object being prepared for its caller */

        if (value.ValueType() == JsonValueType::Null) {

            return {};
        }

        auto date = value.GetObject();            /* Calendar value or stored date document being inspected */
        auto kind = date.GetNamedString(L"kind"); /* Selected content/action kind controlling the available editor fields */

        if (kind == L"date") {

            auto result = text(date, L"date"); /* Result accumulated for the caller of this operation */

            if (!validDate(result)) {

                throw std::runtime_error("Invalid date in demo workspace.");
            }

            return result;
        }

        if (kind == L"time") {

            auto result = text(date, L"time"); /* Result accumulated for the caller of this operation */

            if (!validTime(result)) {

                throw std::runtime_error("Invalid time in demo workspace.");
            }

            return result;
        }

        if (kind == L"date_and_time") {

            /* Result accumulated for the caller of this operation */

            auto result = text(date, L"local_date_time");
            auto zone   = text(date, L"time_zone"); /* Retained timezone associated with the stored date value */

            if (result.size() < 19 || result[10] != L'T' || !validDate(result.substr(0, 10)) || !validTime(result.substr(11))
                || zone.empty()) {

                throw std::runtime_error("Invalid local date-time in demo workspace.");
            }

            return result + L" (" + zone + L")";
        }

        throw std::runtime_error("Unsupported date kind in demo workspace.");
    }


    /**********************************************************************************************/
    /** @fn         std::unordered_map<std::wstring, JsonObject> records(JsonArray const& array,
     *                                                                   wchar_t const* recordType)
     *  @brief      Indexes a fixture record array by record ID
     *  @details    Verifies each record's type tag and rejects duplicate or empty IDs
     *
     *  @param    [in]  array       fixture array of typed records
     *  @param    [in]  recordType  required record_type value
     *
     *  @return   (std::unordered_map) record payloads keyed by ID
     *
     *  @post   throws std::runtime_error for invalid or duplicate records
     */
    /**********************************************************************************************/
    std::unordered_map<std::wstring, JsonObject> records(JsonArray const& array, wchar_t const* recordType)
    {

        /* Result accumulated for the caller of this operation */

        std::unordered_map<std::wstring, JsonObject> result;

        for (auto const& value : array) { /* Current value from array; iteration preserves collection order */

            auto record = value.GetObject();   /* Stored record currently being decoded */
            auto id     = text(record, L"id"); /* Stable identity retained across callbacks and model updates */

            if (id.empty() || text(record, L"record_type") != recordType) {

                throw std::runtime_error("Invalid record type or ID in demo workspace.");
            }

            if (!result.emplace(id, record.GetNamedObject(L"payload")).second) {

                throw std::runtime_error("Duplicate record ID in demo workspace.");
            }
        }

        return result;
    }


    /**********************************************************************************************/
    /** @fn         std::vector<std::wstring> references(JsonArray const& array)
     *  @brief      Reads an ordered array of unique record ID references
     *
     *  @param    [in]  array   fixture array of ID strings
     *
     *  @return   (std::vector) IDs in their original order
     *
     *  @post   throws std::runtime_error for empty or duplicate references
     */
    /**********************************************************************************************/
    std::vector<std::wstring> references(JsonArray const& array)
    {

        std::vector<std::wstring> result;      /* Result accumulated for the caller of this operation */
        std::unordered_set<std::wstring> seen; /* Identities already encountered while checking uniqueness */

        for (auto const& value : array) { /* Current value from array; iteration preserves collection order */

            std::wstring id(value.GetString()); /* Stable identity retained across callbacks and model updates */

            if (id.empty() || !seen.insert(id).second) {

                throw std::runtime_error("Empty or duplicate reference in demo workspace.");
            }

            result.push_back(std::move(id));
        }

        return result;
    }


    /**********************************************************************************************/
    /** @fn         JsonObject const& resolve(std::unordered_map<std::wstring, JsonObject> const& index,
     *                                        std::wstring const& id)
     *  @brief      Looks up a record payload by ID
     *
     *  @param    [in]  index   record payloads keyed by ID
     *  @param    [in]  id      record ID to resolve
     *
     *  @return   (JsonObject const&) payload for the requested record
     *
     *  @post   throws std::runtime_error when the reference is missing
     */
    /**********************************************************************************************/
    JsonObject const& resolve(std::unordered_map<std::wstring, JsonObject> const& index, std::wstring const& id)
    {

        auto found = index.find(id); /* Matching found position in the current retained collection */

        if (found == index.end()) {

            throw std::runtime_error("The demo workspace contains a missing record reference.");
        }

        return found->second;
    }


    /**********************************************************************************************/
    /** @fn         void setString(JsonObject const& object, wchar_t const* key, std::wstring const& value)
     *  @brief      Writes a string property onto a JSON object
     *
     *  @param    [in]  object  JSON object to modify
     *  @param    [in]  key     property name
     *  @param    [in]  value   string value to store
     */
    /**********************************************************************************************/
    void setString(JsonObject const& object, wchar_t const* key, std::wstring const& value)
    {

        object.SetNamedValue(key, JsonValue::CreateStringValue(value));
    }


    /**********************************************************************************************/
    /** @fn         JsonArray stringArray(std::vector<std::wstring> const& values)
     *  @brief      Builds a JSON array from a vector of strings
     *
     *  @param    [in]  values  strings to store
     *
     *  @return   (JsonArray) array of string values in order
     */
    /**********************************************************************************************/
    JsonArray stringArray(std::vector<std::wstring> const& values)
    {

        JsonArray result; /* Result accumulated for the caller of this operation */

        for (auto const& value : values) { /* Current value from values; iteration preserves collection order */

            result.Append(JsonValue::CreateStringValue(value));
        }

        return result;
    }


    /**********************************************************************************************/
    /** @fn         std::vector<std::wstring> readStringArray(JsonArray const& values)
     *  @brief      Reads a JSON array of strings into a vector
     *
     *  @param    [in]  values  JSON array to read
     *
     *  @return   (std::vector) string values in order
     */
    /**********************************************************************************************/
    std::vector<std::wstring> readStringArray(JsonArray const& values)
    {

        std::vector<std::wstring> result; /* Result accumulated for the caller of this operation */

        result.reserve(values.Size());

        for (auto const& value : values) { /* Current value from values; iteration preserves collection order */

            result.emplace_back(value.GetString());
        }

        return result;
    }


    /**********************************************************************************************/
    /** @fn         void validateWorkspace(demo::Workspace const& workspace)
     *  @brief      Verifies workspace invariants before saving or after loading
     *  @details    Requires at least one Board, non-empty titles, globally unique IDs, a valid
     *              selected Board, per-Board unique view titles, and views that reference only
     *              existing Lists on their own Board
     *
     *  @param    [in]  workspace   workspace to validate
     *
     *  @post   throws std::runtime_error describing the first violated invariant
     */
    /**********************************************************************************************/
    void validateWorkspace(demo::Workspace const& workspace)
    {

        demo::verifyAppearance(workspace.appearance);

        if (workspace.boards.empty()) {

            throw std::runtime_error("The local workspace must contain at least one Board.");
        }

        std::unordered_set<std::wstring> ids; /* Stable identities corresponding to the displayed choices */
        bool selectedBoardFound = false;      /* Whether the persisted selected Board exists in the retained workspace */
        auto validateList       =             /* Checks List and Card identities before the workspace can be saved */
            [&ids](demo::List const& list) {  /* Checks List and Card identities before the workspace can be saved */

                                             if (list.id.empty() || list.title.empty() || !ids.insert(list.id).second) {

                                                 throw std::runtime_error("The local workspace contains an invalid List.");
                                             }

                                             /* Current cards from {&list.cards, &list.archivedCards}; iteration preserves collection order */
                                             for (auto const* cards : {&list.cards, &list.archivedCards}) {

                                                 /* Current card from *cards; iteration preserves collection order */
                                                 for (auto const& card : *cards) {

                                                     if (card.id.empty() || card.title.empty() || !ids.insert(card.id).second) {

                                                         throw std::runtime_error("The local workspace contains an invalid Card.");
                                                     }

                                                     std::unordered_set<std::wstring>
                                                         attachmentIds; /* Attachment identities already owned by the current Card */

                                                     /* Current attachment from card.attachments; iteration preserves collection order */
                                                     for (auto const& attachment : card.attachments) {

                                                         if (attachment.id.empty() || !attachmentIds.insert(attachment.id).second
                                                             || attachment.name.empty() || attachment.fileName.empty()
                                                             || attachment.fileName.find_first_of(L"/\\:") != std::wstring::npos
                                                             || attachment.fileName == L"." || attachment.fileName == L"..") {

                                                             throw std::runtime_error("A Card attachment reference is invalid.");
                                                         }
                                                     }

                                                     if (!card.coverAttachmentId.empty()
                                                         && std::none_of(card.attachments.begin(), card.attachments.end(),
                                                                         [&card](auto const& attachment) {

                                                                             return attachment.id == card.coverAttachmentId
                                                                                 && attachment.image;
                                                                         })) {

                                                         throw std::runtime_error("The Card cover must reference an attached image.");
                                                     }
                                                 }
                                             }

            };

        /* Current entry from workspace.listTemplates; iteration preserves collection order */
        for (auto const& entry : workspace.listTemplates) {

            validateList(entry);
        }


        for (auto const& board : workspace.boards) { /* Current board from workspace.boards; iteration preserves collection order */

            if (board.id.empty() || board.title.empty() || !ids.insert(board.id).second) {

                throw std::runtime_error("The local workspace contains an invalid Board.");
            }

            selectedBoardFound = selectedBoardFound || board.id == workspace.selectedBoardId;

            for (auto const& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

                validateList(list);
            }

            std::unordered_set<std::wstring> viewTitles; /* Custom-view names already used on the current Board */

            for (auto const& view : board.views) { /* Current view from board.views; iteration preserves collection order */

                if (view.id.empty() || view.title.empty() || !ids.insert(view.id).second || !viewTitles.insert(view.title).second
                    || view.listIds.empty()) {

                    throw std::runtime_error("The local workspace contains an invalid Board view.");
                }

                std::unordered_set<std::wstring> listIds; /* Stable List identities used by the current view or decode operation */

                for (auto const& listId : view.listIds) { /* Current listId from view.listIds; iteration preserves collection order */

                    if (!listIds.insert(listId).second || std::none_of(board.lists.begin(), board.lists.end(), [&listId](auto const& list) {

                            return list.id == listId;
                        })) {

                        throw std::runtime_error("A Board view references an invalid List.");
                    }
                }
            }
        }

        for (auto const& entry : workspace.activity) { /* Current entry from workspace.activity; iteration preserves collection order */

            if (entry.id.empty() || entry.timestamp.empty() || entry.description.empty() || !ids.insert(entry.id).second) {

                throw std::runtime_error("The local workspace contains an invalid Activity entry.");
            }
        }

        if (!workspace.profilePhoto.empty()) {

            auto const& photo = workspace.profilePhoto; /* Shared portrait draft retained by the profile editor callbacks */

            if (photo.size() > 512 * 1024 || photo.size() % 4 != 0 || photo.rfind(L"iVBORw0KGgo", 0) != 0) {

                throw std::runtime_error("The local profile photo is invalid.");
            }

            bool padding = false; /* Whether base64 padding has begun in the retained portrait encoding */

            /* Traversal index index; loop continues while index < photo.size() */
            for (std::size_t index = 0; index < photo.size(); ++index) {

                auto character = photo[index]; /* Current encoded portrait character being checked */

                if (character == L'=' && index >= photo.size() - 2) {

                    padding = true;
                } else if (padding
                           || !((character >= L'A' && character <= L'Z') || (character >= L'a' && character <= L'z')
                                || (character >= L'0' && character <= L'9') || character == L'+' || character == L'/')) {

                    throw std::runtime_error("The local profile photo encoding is invalid.");
                }
            }
        }

        if (!(workspace.myDayHeightRatio >= 0 && workspace.myDayHeightRatio <= 0.85)) {

            throw std::runtime_error("The saved My day panel height is invalid.");
        }

        if (workspace.profileDisplayName.size() > 120) {

            throw std::runtime_error("The local profile display name is too long.");
        }

        std::unordered_set<std::wstring> planDates; /* Daily-plan date keys already encountered in this workspace */

        for (auto const& plan : workspace.dailyPlans) { /* Current plan from workspace.dailyPlans; iteration preserves collection order */

            if (!validDate(plan.date) || !planDates.insert(plan.date).second) {

                throw std::runtime_error("The workspace contains an invalid daily plan date.");
            }

            std::unordered_set<std::wstring> priorityIds; /* Card identities already selected in the current daily plan */

            for (auto const& link : plan.priorities) { /* Current link from plan.priorities; iteration preserves collection order */

                if (link.boardId.empty() || link.cardId.empty() || link.title.empty()
                    || !priorityIds.insert(link.boardId + L"\n" + link.cardId).second) {

                    throw std::runtime_error("The daily plan contains an invalid priority.");
                }
            }
        }

        if (!selectedBoardFound) {

            throw std::runtime_error("The selected Board is missing from the local workspace.");
        }
    }


    /**********************************************************************************************/
    /** @fn         JsonObject serializeCard(demo::Card const& card)
     *  @brief      Serializes one Card into the workspace store format
     *  @details    Preserves identity, Notes, dates, location, labels, and checklists
     *
     *  @param    [in]  card    Card to serialize
     *
     *  @return   (JsonObject) stored representation of the Card
     */
    /**********************************************************************************************/
    JsonObject serializeCard(demo::Card const& card)
    {

        JsonObject result; /* Result accumulated for the caller of this operation */

        setString(result, L"id", card.id);
        setString(result, L"title", card.title);
        setString(result, L"notes", card.description);
        setString(result, L"location", card.location);
        setString(result, L"start", card.start);
        setString(result, L"due", card.due);
        result.SetNamedValue(L"labels", stringArray(card.labels));

        if (card.bookmarked) {

            result.SetNamedValue(L"bookmarked", JsonValue::CreateBooleanValue(true));
        }

        if (!card.lastViewed.empty()) {

            setString(result, L"last_viewed", card.lastViewed);
        }

        result.SetNamedValue(L"completed", JsonValue::CreateBooleanValue(card.completed));
        result.SetNamedValue(L"members", stringArray(card.members));
        setString(result, L"cover_attachment_id", card.coverAttachmentId);
        auto events =                                  /* Combined comment/history entries sorted by their retained timestamps */
            [](auto const& source) {                   /* Combined comment/history entries sorted by their retained timestamps */

                                     JsonArray values; /* Ordered values collected for the current conversion or UI selection */

                                     /* Current event from source; iteration preserves collection order */
                                     for (auto const& event : source) {

                                         JsonObject value; /* Current decoded value or display object being prepared for its caller */

                                         setString(value, L"id", event.id);
                                         setString(value, L"text", event.text);
                                         setString(value, L"author", event.author);
                                         setString(value, L"timestamp", event.timestamp);
                                         values.Append(value);
                                     }

                                     return values;
            };

        result.SetNamedValue(L"comments", events(card.comments));
        result.SetNamedValue(L"history", events(card.history));
        JsonArray attachments; /* Serialized attachment references retaining original-file ownership */

        /* Current attachment from card.attachments; iteration preserves collection order */
        for (auto const& attachment : card.attachments) {

            JsonObject value; /* Current decoded value or display object being prepared for its caller */

            setString(value, L"id", attachment.id);
            setString(value, L"name", attachment.name);
            setString(value, L"file_name", attachment.fileName);
            value.SetNamedValue(L"image", JsonValue::CreateBooleanValue(attachment.image));
            attachments.Append(value);
        }

        result.SetNamedValue(L"attachments", attachments);

        JsonArray checklists; /* Serialized checklist collection owned by the Card */

        for (auto const& checklist : card.checklists) { /* Current checklist from card.checklists; iteration preserves collection order */

            JsonObject checklistObject; /* Stored checklist document being encoded or decoded */

            setString(checklistObject, L"title", checklist.title);
            setString(checklistObject, L"id", checklist.id);

            JsonArray items; /* Ordered checklist actions or UI rows owned by the current collection */

            for (auto const& item : checklist.items) { /* Current item from checklist.items; iteration preserves collection order */

                JsonObject itemObject; /* Stored document representation for item Object */

                setString(itemObject, L"title", item.title);
                setString(itemObject, L"kind", item.kind);
                setString(itemObject, L"id", item.id);
                setString(itemObject, L"target_card_id", item.targetCardId);
                setString(itemObject, L"url", item.url);
                itemObject.SetNamedValue(L"completed", JsonValue::CreateBooleanValue(item.completed));
                items.Append(itemObject);
            }

            checklistObject.SetNamedValue(L"items", items);
            checklists.Append(checklistObject);
        }

        result.SetNamedValue(L"checklists", checklists);

        return result;
    }


    /**********************************************************************************************/
    /** @fn         demo::Card parseStoredCard(JsonObject const& object)
     *  @brief      Reads one Card from the workspace store format
     *  @details    Inverse of serializeCard(); restores identity, Notes, dates, location, labels,
     *              and checklists
     *
     *  @param    [in]  object  stored Card object
     *
     *  @return   (demo::Card) reconstructed Card
     */
    /**********************************************************************************************/
    demo::Card parseStoredCard(JsonObject const& object)
    {

        demo::Card result{text(object, L"id"),
                          text(object, L"title"),
                          text(object, L"notes"),
                          text(object, L"location"),
                          text(object, L"start"),
                          text(object, L"due"),
                          readStringArray(object.GetNamedArray(L"labels")),
                          {},
                          object.GetNamedBoolean(L"bookmarked", false),
                          object.GetNamedString(L"last_viewed", L"").c_str()};

        /* Current checklistValue from object.GetNamedArray(L"checklists"); iteration preserves collection order */
        for (auto const& checklistValue : object.GetNamedArray(L"checklists")) {

            auto checklistObject = checklistValue.GetObject(); /* Stored checklist document being encoded or decoded */

            demo::Checklist checklist{text(checklistObject, L"title"), {}};
            checklist.id = std::wstring(checklistObject.GetNamedString(L"id", L""));

            /* Current itemValue from checklistObject.GetNamedArray(L"items"); iteration preserves collection order */
            for (auto const& itemValue : checklistObject.GetNamedArray(L"items")) {

                auto item = itemValue.GetObject(); /* Checklist action or menu entry currently being inspected or rendered */

                checklist.items.push_back({text(item, L"title"), text(item, L"kind"), item.GetNamedBoolean(L"completed"),
                                           std::wstring(item.GetNamedString(L"id", L"")),
                                           std::wstring(item.GetNamedString(L"target_card_id", L"")),
                                           std::wstring(item.GetNamedString(L"url", L""))});
            }

            result.checklists.push_back(std::move(checklist));
        }

        result.completed         = object.GetNamedBoolean(L"completed", false);
        result.members           = readStringArray(object.GetNamedArray(L"members", JsonArray{}));
        result.coverAttachmentId = std::wstring(object.GetNamedString(L"cover_attachment_id", L""));
        /* Decode the named comment or history array from this Card object */
        auto readEvents = [&object](wchar_t const* key) {

            std::vector<demo::CardEvent> values; /* Ordered values collected for the current conversion or UI selection */

            /* Current entry from object.GetNamedArray(key, JsonArray{}); iteration preserves collection order */
            for (auto const& entry : object.GetNamedArray(key, JsonArray{})) {

                auto value = entry.GetObject(); /* Current decoded value or display object being prepared for its caller */

                values.push_back({text(value, L"id"), text(value, L"text"), text(value, L"author"), text(value, L"timestamp")});
            }

            return values;
        };

        result.comments = readEvents(L"comments");
        result.history  = readEvents(L"history");

        /* Current entry from object.GetNamedArray(L"attachments", JsonArray{}); iteration preserves collection order */
        for (auto const& entry : object.GetNamedArray(L"attachments", JsonArray{})) {

            auto value = entry.GetObject(); /* Current decoded value or display object being prepared for its caller */

            result.attachments.push_back(
                {text(value, L"id"), text(value, L"name"), text(value, L"file_name"), value.GetNamedBoolean(L"image", false)});
        }

        return result;
    }


    /**********************************************************************************************/
    /** @fn         JsonObject serializeList(demo::List const&)
     *  @brief      Writes the List and all of its Cards to the local store
     *
     *  @param      list  List owning the Cards inspected or changed
     */
    /**********************************************************************************************/
    JsonObject serializeList(demo::List const& list)
    {

        JsonObject object; /* JSON object retaining the current record fields */

        setString(object, L"id", list.id);
        setString(object, L"title", list.title);

        JsonArray cards; /* Card records or locations matching the current view */

        for (auto const& card : list.cards) { /* Current card from list.cards; iteration preserves collection order */

            cards.Append(serializeCard(card));
        }

        object.SetNamedValue(L"cards", cards);
        JsonArray archived; /* Retained Card located in its original List archive */

        for (auto const& card : list.archivedCards) { /* Current card from list.archivedCards; iteration preserves collection order */

            archived.Append(serializeCard(card));
        }

        object.SetNamedValue(L"archived_cards", archived);

        return object;
    }


    /**********************************************************************************************/
    /** @fn         demo::List parseStoredList(JsonObject const&)
     *  @brief      Reads a List from Board or template storage
     *
     *  @param      object  JSON object retaining the current record fields
     */
    /**********************************************************************************************/
    demo::List parseStoredList(JsonObject const& object)
    {

        demo::List list{text(object, L"id"), text(object, L"title"), {}};

        /* Current value from object.GetNamedArray(L"cards"); iteration preserves collection order */
        for (auto const& value : object.GetNamedArray(L"cards")) {

            list.cards.push_back(parseStoredCard(value.GetObject()));
        }

        /* Current value from object.GetNamedArray(L"archived_cards", JsonArray{}); iteration preserves collection order */
        for (auto const& value : object.GetNamedArray(L"archived_cards", JsonArray{})) {

            list.archivedCards.push_back(parseStoredCard(value.GetObject()));
        }

        return list;
    }


    /**********************************************************************************************/
    /** @fn         std::optional<std::wstring> scheduledDate(std::wstring const& value)
     *  @brief      Extracts the calendar-date portion of a stored Card date
     *  @details    Returns nullopt for empty or non-date values; validates extracted dates
     *
     *  @param    [in]  value   stored Card start or due text
     *
     *  @return   (std::optional) YYYY-MM-DD date when present
     *
     *  @post   throws std::runtime_error when a present date is invalid
     */
    /**********************************************************************************************/
    std::optional<std::wstring> scheduledDate(std::wstring const& value)
    {

        if (value.empty() || value.size() < 10 || value[4] != L'-') {

            return std::nullopt;
        }

        auto date = value.substr(0, 10); /* Calendar value or stored date document being inspected */

        if (!validDate(date)) {

            throw std::runtime_error("The local workspace contains an invalid Card date.");
        }

        return date;
    }
}


//************************************************************************************************//
//                                      FUNCTION DEFINITIONS                                      //
//************************************************************************************************//

/**************************************************************************************************/
/** @fn         demo::Board demo::loadWorkspace(std::wstring const& path)
 *  @brief      Loads the Synthetic demo Board from the checked-in fixture file
 *  @details    Reads the file as bytes and delegates to parseWorkspace()
 *
 *  @param    [in]  path    path of the Model 1.0 fixture JSON
 *
 *  @return   (demo::Board) decoded Synthetic demo Board
 *
 *  @post   throws std::runtime_error when the file cannot be opened or read
 */
/**************************************************************************************************/
demo::Board demo::loadWorkspace(std::wstring const& path)
{

    std::ifstream file(path, std::ios::binary);

    if (!file) {

        throw std::runtime_error("Could not open the local demo workspace file.");
    }

    /* Serialized workspace document used for decoding or persistence */

    std::string json{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

    if (file.bad()) {

        throw std::runtime_error("Could not read the local demo workspace file.");
    }

    return parseWorkspace(json);
}


/**************************************************************************************************/
/** @fn         demo::Board demo::parseWorkspace(std::string const& json)
 *  @brief      Decodes the Synthetic demo Board from Model 1.0 fixture JSON
 *  @details    Requires user_data_model_version 1.0, indexes the collection/list/card/label
 *              records, locates the unarchived "Synthetic board", and reconstructs its Lists and
 *              Cards with labels, dates, location, and checklists in fixture order
 *
 *  @param    [in]  json    complete fixture document
 *
 *  @return   (demo::Board) decoded Synthetic demo Board with fixture IDs preserved
 *
 *  @post   throws std::runtime_error for any invalid, missing, or unsupported fixture content
 */
/**************************************************************************************************/
demo::Board demo::parseWorkspace(std::string const& json)
{

    auto root = JsonObject::Parse(to_hstring(json)); /* Root document or filesystem location for the current operation */

    if (root.GetNamedString(L"user_data_model_version") != L"1.0") {

        throw std::runtime_error("The demo requires User Data Model version 1.0.");
    }

    /* Child controls owned by the current editor or preview */

    auto content          = root.GetNamedObject(L"planning").GetNamedObject(L"content");
    auto collectionsArray = content.GetNamedArray(L"collections"); /* Stored collections Array decoded from the current JSON record */

    records(collectionsArray, L"collection");

    auto lists  = records(content.GetNamedArray(L"lists"), L"list"); /* List records or identities belonging to the current Board */
    auto cards  = records(content.GetNamedArray(L"cards"), L"card"); /* Card records or locations matching the current view */
    auto labels = records(root.GetNamedArray(L"labels"), L"label");  /* Stored labels decoded from the current JSON record */

    JsonObject boardPayload{nullptr}; /* Stored document representation for board Payload */
    std::wstring boardId;             /* Stable identity of the owning or destination Board */

    for (auto const& value : collectionsArray) { /* Current value from collectionsArray; iteration preserves collection order */

        auto record  = value.GetObject();                 /* Stored record currently being decoded */
        auto payload = record.GetNamedObject(L"payload"); /* Stored payload decoded from the current JSON record */

        if (payload.GetNamedString(L"title") == L"Synthetic board" && payload.GetNamedString(L"kind") == L"board"
            && !payload.GetNamedBoolean(L"archived")) {

            if (boardPayload) {

                throw std::runtime_error("The demo workspace has multiple matching Boards.");
            }

            boardPayload = payload;
            boardId      = text(record, L"id");
        }
    }

    if (!boardPayload) {

        throw std::runtime_error("The Synthetic board was not found in the demo workspace.");
    }

    Board board{text(boardPayload, L"title"), {}, boardId}; /* Board record owning the current Lists */

    /* Current listId from references(boardPayload.GetNamedArray(L"list_ids")); iteration preserves collection order */
    for (auto const& listId : references(boardPayload.GetNamedArray(L"list_ids"))) {

        auto const& listPayload = resolve(lists, listId); /* Source JSON payload resolved for the referenced List identity */

        if (text(listPayload, L"collection_id") != boardId || listPayload.GetNamedBoolean(L"archived")) {

            throw std::runtime_error("Invalid Board/List membership in demo workspace.");
        }

        List list{listId, text(listPayload, L"title"), {}}; /* List record or identity used to locate the selected content */

        /* Current cardId from references(listPayload.GetNamedArray(L"card_ids")); iteration preserves collection order */
        for (auto const& cardId : references(listPayload.GetNamedArray(L"card_ids"))) {

            auto const& payload = resolve(cards, cardId); /* Source JSON payload resolved for the referenced Card identity */

            if (text(payload, L"list_id") != listId || payload.GetNamedBoolean(L"archived")) {

                throw std::runtime_error("Invalid List/Card membership in demo workspace.");
            }

            Card card{cardId, /* Card record being inspected or updated in this operation */
                      text(payload, L"title"),
                      optionalText(payload, L"description_override"),
                      optionalText(payload, L"location"),
                      dateText(payload, L"start"),
                      dateText(payload, L"due"),
                      {},
                      {}};

            /* Current labelId from references(payload.GetNamedArray(L"label_ids")); iteration preserves collection order */
            for (auto const& labelId : references(payload.GetNamedArray(L"label_ids"))) {

                card.labels.push_back(text(resolve(labels, labelId), L"name"));
            }

            /* Current checklistValue from payload.GetNamedArray(L"checklists"); iteration preserves collection order */
            for (auto const& checklistValue : payload.GetNamedArray(L"checklists")) {

                auto checklistObject = checklistValue.GetObject(); /* Stored checklist document being encoded or decoded */
                /* Checklist whose actions and completion progress are being rendered */

                Checklist checklist{text(checklistObject, L"title"), {}};

                /* Current itemValue from checklistObject.GetNamedArray(L"items"); iteration preserves collection order */
                for (auto const& itemValue : checklistObject.GetNamedArray(L"items")) {

                    auto item = itemValue.GetObject(); /* Checklist action or menu entry currently being inspected or rendered */
                    /* Selected content/action kind controlling the available editor fields */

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

                    checklist.items.push_back({text(item, L"title"), kind, item.GetNamedBoolean(L"completed")});
                }

                card.checklists.push_back(std::move(checklist));
            }

            list.cards.push_back(std::move(card));
        }

        board.lists.push_back(std::move(list));
    }

    return board;
}


/**************************************************************************************************/
/** @fn         demo::Workspace demo::loadOrCreateWorkspace(std::wstring const& path, Board initialBoard)
 *  @brief      Loads the saved workspace, or creates and saves one seeded from the initial Board
 *  @details    First-launch path: when no store exists, the initial Board becomes the selected
 *              Board of a fresh workspace that is written to disk immediately
 *
 *  @param    [in]  path          location of the workspace store
 *  @param    [in]  initialBoard  Board used to seed a new workspace
 *
 *  @return   (demo::Workspace) loaded or newly created workspace
 *
 *  @post   a valid store exists at the path; throws on filesystem or validation failure
 */
/**************************************************************************************************/
demo::Workspace demo::loadOrCreateWorkspace(std::wstring const& path, Board initialBoard)
{

    std::error_code error; /* Failure details or inline error control used by the current operation */
    /* Filesystem value used for exists during load Or Create Workspace */

    bool exists = std::filesystem::exists(std::filesystem::path(path), error);

    if (error) {

        throw std::filesystem::filesystem_error("Could not inspect the local workspace file.", std::filesystem::path(path), error);
    }

    if (exists) {

        return loadWorkspaceStore(path);
    }

    Workspace workspace{initialBoard.id, {std::move(initialBoard)}}; /* Workspace snapshot owned by this operation */

    saveWorkspaceStore(path, workspace);

    return workspace;
}


/**************************************************************************************************/
/** @fn         demo::Workspace demo::loadWorkspaceStore(std::wstring const& path)
 *  @brief      Loads the saved workspace store from disk
 *  @details    Reads the file as bytes and delegates to parseWorkspaceStore()
 *
 *  @param    [in]  path    location of the workspace store
 *
 *  @return   (demo::Workspace) validated workspace
 *
 *  @post   throws std::runtime_error when the file cannot be opened or read
 */
/**************************************************************************************************/
demo::Workspace demo::loadWorkspaceStore(std::wstring const& path)
{

    std::ifstream file(std::filesystem::path(path), std::ios::binary);

    if (!file) {

        throw std::runtime_error("Could not open the local workspace file.");
    }

    /* Serialized workspace document used for decoding or persistence */

    std::string json{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

    if (file.bad()) {

        throw std::runtime_error("Could not read the local workspace file.");
    }

    return parseWorkspaceStore(json);
}


/**************************************************************************************************/
/** @fn         demo::Workspace demo::parseWorkspaceStore(std::string const& json)
 *  @brief      Decodes and validates a store_version 1 workspace document
 *  @details    Optional newer fields (week start, demo seeding, week-Board flags, views, and
 *              Activity) default additively so older stores load unchanged; is_week_board falls
 *              back to follows_current_week for pre-flag stores
 *
 *  @param    [in]  json    complete store document
 *
 *  @return   (demo::Workspace) validated workspace
 *
 *  @post   throws std::runtime_error for unsupported versions or invalid content
 */
/**************************************************************************************************/
demo::Workspace demo::parseWorkspaceStore(std::string const& json)
{

    auto root = JsonObject::Parse(to_hstring(json)); /* Root document or filesystem location for the current operation */

    if (root.GetNamedNumber(L"store_version") != 1) {

        throw std::runtime_error("The local workspace uses an unsupported format version.");
    }

    /* Result accumulated for the caller of this operation */

    Workspace result{text(root, L"selected_board_id"), {}, {}, false};

    if (root.HasKey(L"daily_appearance")) {

        auto appearance = root.GetNamedObject(L"daily_appearance"); /* Optional desktop-local preferences; older stores use defaults. */
        auto modes      = appearance.GetNamedArray(L"moods");       /* Exactly four ordered phases. */
        double mode     = appearance.GetNamedNumber(L"mode");       /* Reject fractional values instead of silently truncating. */

        if (mode < 0 || mode > 4 || mode != static_cast<int>(mode) || modes.Size() != 4)

            throw std::runtime_error("Invalid daily mood settings.");
        result.appearance.mode = static_cast<int>(mode);

        for (uint32_t i = 0; i < 4; ++i) {

            auto item    = modes.GetObjectAt(i);                 /* Persisted phase. */
            auto& mood   = result.appearance.moods[i];           /* Destination default replaced by explicit saved values. */
            double start = item.GetNamedNumber(L"start_minute"); /* Whole local minute. */

            if (start < 0 || start >= 1440 || start != static_cast<int>(start))

                throw std::runtime_error("Invalid daily mood start time.");
            mood.startMinute = static_cast<int>(start);
            mood.firstColor  = text(item, L"first_color");
            mood.lastColor   = text(item, L"last_color");
            mood.title       = text(item, L"title");
            mood.subtitles.clear();

            for (auto const& line : item.GetNamedArray(L"subtitles"))
                mood.subtitles.push_back(std::wstring(line.GetString()));
        }
    }

    if (root.HasKey(L"profile_photo")) {

        result.profilePhoto = text(root, L"profile_photo");
    }

    if (root.HasKey(L"profile_display_name")) {

        result.profileDisplayName = text(root, L"profile_display_name");
    }

    if (root.HasKey(L"my_day_height_ratio")) {

        result.myDayHeightRatio = root.GetNamedNumber(L"my_day_height_ratio");
    }

    if (root.HasKey(L"week_starts_on_sunday")) {

        result.weekStartsOnSunday = root.GetNamedBoolean(L"week_starts_on_sunday");
    }

    result.richSampleContentSeeded = root.GetNamedBoolean(L"rich_sample_content_seeded", false);

    if (root.HasKey(L"demo_boards_seeded")) {

        result.demoBoardsSeeded = root.GetNamedBoolean(L"demo_boards_seeded");
    }

    /* Current boardValue from root.GetNamedArray(L"boards"); iteration preserves collection order */
    for (auto const& boardValue : root.GetNamedArray(L"boards")) {

        auto boardObject = boardValue.GetObject();                              /* Decoded Board JSON object */
        Board board{text(boardObject, L"title"), {}, text(boardObject, L"id")}; /* Board record owning the current Lists */

        if (boardObject.HasKey(L"follows_current_week")) {

            board.followsCurrentWeek = boardObject.GetNamedBoolean(L"follows_current_week");
        }

        if (boardObject.HasKey(L"today_uses_weekday")) {

            board.todayUsesWeekday = boardObject.GetNamedBoolean(L"today_uses_weekday");
        }

        board.isWeekBoard = boardObject.HasKey(L"is_week_board") ? boardObject.GetNamedBoolean(L"is_week_board") : board.followsCurrentWeek;

        if (boardObject.HasKey(L"views")) {

            /* Current viewValue from boardObject.GetNamedArray(L"views"); iteration preserves collection order */
            for (auto const& viewValue : boardObject.GetNamedArray(L"views")) {

                auto viewObject = viewValue.GetObject(); /* Decoded custom-view JSON object */

                board.views.push_back(
                    {text(viewObject, L"id"), text(viewObject, L"title"), readStringArray(viewObject.GetNamedArray(L"list_ids"))});
            }
        }

        /* Current listValue from boardObject.GetNamedArray(L"lists"); iteration preserves collection order */
        for (auto const& listValue : boardObject.GetNamedArray(L"lists")) {

            board.lists.push_back(parseStoredList(listValue.GetObject()));
        }

        result.boards.push_back(std::move(board));
    }

    if (root.HasKey(L"list_templates")) {

        /* Current entry from root.GetNamedArray(L"list_templates"); iteration preserves collection order */
        for (auto const& entry : root.GetNamedArray(L"list_templates")) {

            result.listTemplates.push_back(parseStoredList(entry.GetObject()));
        }
    }

    if (root.HasKey(L"activity")) {

        /* Current activityValue from root.GetNamedArray(L"activity"); iteration preserves collection order */
        for (auto const& activityValue : root.GetNamedArray(L"activity")) {

            auto activityObject = activityValue.GetObject(); /* Decoded activity-history JSON object */

            result.activity.push_back({text(activityObject, L"id"), text(activityObject, L"timestamp"),
                                       text(activityObject, L"description"),
                                       readStringArray(activityObject.GetNamedArray(L"board_ids", JsonArray{})),
                                       activityObject.GetNamedString(L"board_context", L"").c_str()});
        }
    }

    if (root.HasKey(L"daily_plans")) {

        /* Current entry from root.GetNamedArray(L"daily_plans"); iteration preserves collection order */
        for (auto const& entry : root.GetNamedArray(L"daily_plans")) {

            auto object = entry.GetObject(); /* JSON object retaining the current record fields */

            demo::DailyPlan plan{text(object, L"date"), text(object, L"direction"), {}};

            /* Current value from object.GetNamedArray(L"priorities"); iteration preserves collection order */
            for (auto const& value : object.GetNamedArray(L"priorities")) {

                auto priority = value.GetObject(); /* Decoded priority link and its historical Card title */

                plan.priorities.push_back({text(priority, L"board_id"), text(priority, L"card_id"), text(priority, L"title")});
            }

            result.dailyPlans.push_back(std::move(plan));
        }
    }

    validateWorkspace(result);

    return result;
}


/**************************************************************************************************/
/** @fn         std::string demo::serializeWorkspaceStore(Workspace const& workspace)
 *  @brief      Serializes the workspace into store_version 1 JSON
 *  @details    Validates first, then writes preferences, Boards with week flags and views, Lists,
 *              Cards, and Activity history
 *
 *  @param    [in]  workspace   workspace to serialize
 *
 *  @return   (std::string) UTF-8 store document
 *
 *  @pre    the workspace satisfies validateWorkspace()
 */
/**************************************************************************************************/
std::string demo::serializeWorkspaceStore(Workspace const& workspace)
{

    validateWorkspace(workspace);

    JsonObject root; /* Root document or filesystem location for the current operation */

    root.SetNamedValue(L"store_version", JsonValue::CreateNumberValue(1));
    setString(root, L"selected_board_id", workspace.selectedBoardId);
    JsonObject appearance; /* Complete desktop preference snapshot, also carried by user-data exports. */

    appearance.SetNamedValue(L"mode", JsonValue::CreateNumberValue(workspace.appearance.mode));
    JsonArray moods; /* Four ordered phases with editable palettes and wording. */

    for (auto const& mood : workspace.appearance.moods) {

        JsonObject item; /* One phase. */

        item.SetNamedValue(L"start_minute", JsonValue::CreateNumberValue(mood.startMinute));
        setString(item, L"first_color", mood.firstColor);
        setString(item, L"last_color", mood.lastColor);
        setString(item, L"title", mood.title);
        JsonArray subtitles; /* Ordered encouragement choices. */

        for (auto const& line : mood.subtitles)
            subtitles.Append(JsonValue::CreateStringValue(line));
        item.SetNamedValue(L"subtitles", subtitles);
        moods.Append(item);
    }

    appearance.SetNamedValue(L"moods", moods);
    root.SetNamedValue(L"daily_appearance", appearance);

    if (!workspace.profilePhoto.empty()) {

        setString(root, L"profile_photo", workspace.profilePhoto);
    }

    if (!workspace.profileDisplayName.empty()) {

        setString(root, L"profile_display_name", workspace.profileDisplayName);
    }

    root.SetNamedValue(L"my_day_height_ratio", JsonValue::CreateNumberValue(workspace.myDayHeightRatio));
    root.SetNamedValue(L"week_starts_on_sunday", JsonValue::CreateBooleanValue(workspace.weekStartsOnSunday));
    root.SetNamedValue(L"rich_sample_content_seeded", JsonValue::CreateBooleanValue(workspace.richSampleContentSeeded));
    root.SetNamedValue(L"demo_boards_seeded", JsonValue::CreateBooleanValue(workspace.demoBoardsSeeded));

    JsonArray boards; /* Stored document representation for boards */

    for (auto const& board : workspace.boards) { /* Current board from workspace.boards; iteration preserves collection order */

        JsonObject boardObject; /* Stored document representation for board Object */

        setString(boardObject, L"id", board.id);
        setString(boardObject, L"title", board.title);
        boardObject.SetNamedValue(L"follows_current_week", JsonValue::CreateBooleanValue(board.followsCurrentWeek));
        boardObject.SetNamedValue(L"today_uses_weekday", JsonValue::CreateBooleanValue(board.todayUsesWeekday));
        boardObject.SetNamedValue(L"is_week_board", JsonValue::CreateBooleanValue(board.isWeekBoard));

        JsonArray views; /* Stored document representation for views */

        for (auto const& view : board.views) { /* Current view from board.views; iteration preserves collection order */

            JsonObject viewObject; /* Stored document representation for view Object */

            setString(viewObject, L"id", view.id);
            setString(viewObject, L"title", view.title);
            viewObject.SetNamedValue(L"list_ids", stringArray(view.listIds));
            views.Append(viewObject);
        }

        boardObject.SetNamedValue(L"views", views);

        JsonArray lists; /* List records or identities belonging to the current Board */

        for (auto const& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

            lists.Append(serializeList(list));
        }

        boardObject.SetNamedValue(L"lists", lists);
        boards.Append(boardObject);
    }

    root.SetNamedValue(L"boards", boards);

    JsonArray activity; /* Discussion and retained change-history controls */

    for (auto const& entry : workspace.activity) { /* Current entry from workspace.activity; iteration preserves collection order */

        JsonObject activityObject; /* Stored document representation for activity Object */

        setString(activityObject, L"id", entry.id);
        setString(activityObject, L"timestamp", entry.timestamp);
        setString(activityObject, L"description", entry.description);
        activityObject.SetNamedValue(L"board_ids", stringArray(entry.boardIds));
        setString(activityObject, L"board_context", entry.boardContext);
        activity.Append(activityObject);
    }

    root.SetNamedValue(L"activity", activity);

    if (!workspace.listTemplates.empty()) {

        JsonArray templates; /* Stored document representation for templates */

        /* Current entry from workspace.listTemplates; iteration preserves collection order */
        for (auto const& entry : workspace.listTemplates) {

            templates.Append(serializeList(entry));
        }

        root.SetNamedValue(L"list_templates", templates);
    }

    if (!workspace.dailyPlans.empty()) {

        JsonArray plans; /* Stored document representation for plans */

        for (auto const& plan : workspace.dailyPlans) { /* Current plan from workspace.dailyPlans; iteration preserves collection order */

            JsonObject object; /* JSON object retaining the current record fields */

            setString(object, L"date", plan.date);
            setString(object, L"direction", plan.direction);
            JsonArray priorities; /* Stored document representation for priorities */

            /* Current priority from plan.priorities; iteration preserves collection order */
            for (auto const& priority : plan.priorities) {

                JsonObject link; /* Stored document representation for link */

                setString(link, L"board_id", priority.boardId);
                setString(link, L"card_id", priority.cardId);
                setString(link, L"title", priority.title);
                priorities.Append(link);
            }

            object.SetNamedValue(L"priorities", priorities);
            plans.Append(object);
        }

        root.SetNamedValue(L"daily_plans", plans);
    }

    return to_string(root.Stringify());
}


/**************************************************************************************************/
/** @fn         void demo::saveWorkspaceStore(std::wstring const& path, Workspace const& workspace)
 *  @brief      Atomically writes the workspace store to disk
 *  @details    Creates the parent directory as needed, writes to a uniquely named temporary file,
 *              and replaces the destination with MoveFileExW write-through so a crash cannot leave
 *              a partially written store
 *
 *  @param    [in]  path        destination of the workspace store
 *  @param    [in]  workspace   workspace to persist
 *
 *  @pre    the workspace satisfies validateWorkspace()
 *  @post   the destination holds the complete new store; throws on any filesystem failure
 */
/**************************************************************************************************/
void demo::saveWorkspaceStore(std::wstring const& path, Workspace const& workspace)
{

    auto const destination = std::filesystem::path(path); /* Selected target location for the copied or moved content */
    auto const parent      = destination.parent_path();   /* Parent directory that must exist before saving the workspace */

    if (!parent.empty()) {

        std::error_code error; /* Failure details or inline error control used by the current operation */

        std::filesystem::create_directories(parent, error);

        if (error) {

            throw std::filesystem::filesystem_error("Could not create the local workspace directory.", parent, error);
        }
    }

    auto temporary = destination; /* Sibling staging path used for atomic workspace replacement */

    temporary += L"." + createId() + L".tmp";

    auto const json = serializeWorkspaceStore(workspace); /* Serialized workspace document used for decoding or persistence */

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

    if (!MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {

        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Could not replace the local workspace file.");
    }
}


/**************************************************************************************************/
/** @fn         SYSTEMTIME demo::calendarDayOffset(SYSTEMTIME date, int days)
 *  @brief      Returns a calendar date shifted by a number of whole days
 *  @details    Normalizes the time-of-day fields to midnight and shifts via FILETIME ticks so
 *              month, year, and leap-day boundaries are handled by the system
 *
 *  @param    [in]  date    starting local calendar date
 *  @param    [in]  days    signed day offset to apply
 *
 *  @return   (SYSTEMTIME) shifted date at local midnight
 *
 *  @post   throws std::runtime_error for invalid dates or out-of-range results
 */
/**************************************************************************************************/
SYSTEMTIME demo::calendarDayOffset(SYSTEMTIME date, int days)
{

    date.wHour         = 0;
    date.wMinute       = 0;
    date.wSecond       = 0;
    date.wMilliseconds = 0;

    FILETIME fileTime{}; /* Native calendar value converted to or from absolute clock ticks */

    if (!SystemTimeToFileTime(&date, &fileTime)) {

        throw std::runtime_error("Could not calculate the local calendar date.");
    }

    ULARGE_INTEGER ticks{}; /* Absolute 100-nanosecond units used for calendar-day arithmetic */

    ticks.LowPart  = fileTime.dwLowDateTime;
    ticks.HighPart = fileTime.dwHighDateTime;

    constexpr LONGLONG ticksPerDay = 864000000000LL; /* 100 ns FILETIME ticks in one day */
    /* Calendar tick value after applying the requested day offset */

    auto shifted = static_cast<LONGLONG>(ticks.QuadPart) + static_cast<LONGLONG>(days) * ticksPerDay;

    if (shifted < 0) {

        throw std::runtime_error("Could not calculate the local calendar date.");
    }

    ticks.QuadPart = static_cast<ULONGLONG>(shifted);

    FILETIME shiftedFileTime{ticks.LowPart, ticks.HighPart}; /* Native time representation of the shifted calendar day */
    SYSTEMTIME shiftedDate{};                                /* Normalized local calendar date after the offset */

    if (!FileTimeToSystemTime(&shiftedFileTime, &shiftedDate)) {

        throw std::runtime_error("Could not calculate the local calendar date.");
    }

    return shiftedDate;
}


/**************************************************************************************************/
/** @fn         std::wstring demo::currentWeekTitle(SYSTEMTIME date)
 *  @brief      Builds the automatic week-Board title for a date, e.g. 11/9-11/15 (WW46)
 *  @details    Spans the Monday-Sunday ISO work week containing the date; the ISO week number is
 *              taken from the year containing the week's Thursday, independent of the Sunday/Monday
 *              display preference
 *
 *  @param    [in]  date    any local date within the desired week
 *
 *  @return   (std::wstring) formatted week title
 *
 *  @post   throws std::runtime_error for invalid dates
 */
/**************************************************************************************************/
std::wstring demo::currentWeekTitle(SYSTEMTIME date)
{

    date = calendarDayOffset(date, 0);

    auto const monday = calendarDayOffset(date, -static_cast<int>((date.wDayOfWeek + 6) % 7)); /* First day of the current ISO work week */
    auto const sunday = calendarDayOffset(monday, 6); /* Last day of the Monday-based ISO work week */

    // ISO weeks belong to the year containing their Thursday.
    auto const thursday = calendarDayOffset(monday, 3);                     /* ISO anchor used to determine the week-number year */
    int monthDays[]     = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; /* Number of days per month for the current calendar year */
    auto const year     = thursday.wYear;                                   /* Calendar year extracted from the stored date */

    if (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) {

        monthDays[1] = 29;
    }

    int dayOfYear = thursday.wDay; /* One-based ordinal used to calculate the ISO week number */

    for (int month = 1; month < thursday.wMonth; ++month) { /* Traversal index month; loop continues while month < thursday.wMonth */

        dayOfYear += monthDays[month - 1];
    }

    auto const week = (dayOfYear - 1) / 7 + 1; /* ISO week number or action opening the weekly Planning view */

    return std::to_wstring(monday.wMonth) + L"/" + std::to_wstring(monday.wDay) + L"-" + std::to_wstring(sunday.wMonth) + L"/"
         + std::to_wstring(sunday.wDay) + L" (WW" + std::to_wstring(week) + L")";
}


/**************************************************************************************************/
/** @fn         bool demo::updateWeekBoardTitles(Workspace& workspace, SYSTEMTIME date)
 *  @brief      Refreshes automatic titles on Boards that follow the current week
 *  @details    Manually renamed week Boards (followsCurrentWeek false) are left untouched
 *
 *  @param    [in,out]  workspace   workspace whose Boards are refreshed
 *  @param    [in]      date        date defining the current week
 *
 *  @return   (bool) true when any title changed
 */
/**************************************************************************************************/
bool demo::updateWeekBoardTitles(Workspace& workspace, SYSTEMTIME date)
{

    auto const title = currentWeekTitle(date); /* Display title supplied to the current UI or record */
    bool changed     = false;                  /* Whether the operation added or changed retained workspace content */

    for (auto& board : workspace.boards) { /* Current board from workspace.boards; iteration preserves collection order */

        if (board.followsCurrentWeek && board.title != title) {

            board.title = title;
            changed     = true;
        }
    }

    return changed;
}


/**************************************************************************************************/
/** @fn         bool demo::cardScheduledBetween(Card const& card, std::wstring const& firstDate,
 *                                              std::wstring const& lastDate)
 *  @brief      Tests whether a Card's schedule overlaps an inclusive date range
 *  @details    With both start and due dates, tests range overlap; with one date, tests range
 *              membership; Cards without dates are never scheduled
 *
 *  @param    [in]  card        Card whose start/due dates are tested
 *  @param    [in]  firstDate   first date of the range (YYYY-MM-DD)
 *  @param    [in]  lastDate    last date of the range (YYYY-MM-DD)
 *
 *  @return   (bool) true when the Card is scheduled within the range
 *
 *  @pre    firstDate and lastDate are valid and ordered; throws std::invalid_argument otherwise
 */
/**************************************************************************************************/
bool demo::cardScheduledBetween(Card const& card, std::wstring const& firstDate, std::wstring const& lastDate)
{

    if (!validDate(firstDate) || !validDate(lastDate) || firstDate > lastDate) {

        throw std::invalid_argument("Invalid schedule date range.");
    }

    auto start = scheduledDate(card.start); /* Editor or retained value for the activity start date */
    auto due   = scheduledDate(card.due);   /* Editor or retained value for the activity due date */

    if (start && due) {

        return *start <= lastDate && *due >= firstDate;
    }

    auto const& date = start ? start : due; /* Calendar value or stored date document being inspected */

    return date && *date >= firstDate && *date <= lastDate;
}


/**************************************************************************************************/
/** @fn         bool demo::isValidCalendarDate(std::wstring const& value)
 *  @brief      Validates a YYYY-MM-DD calendar date for callers outside the model
 *
 *  @param    [in]  value   candidate date text
 *
 *  @return   (bool) true for a valid calendar date
 */
/**************************************************************************************************/
bool demo::isValidCalendarDate(std::wstring const& value)
{

    return validDate(value);
}


/**************************************************************************************************/
/** @fn         std::wstring demo::createId()
 *  @brief      Creates a new stable record ID
 *  @details    Formats a fresh GUID in registry format, e.g. {xxxxxxxx-...}
 *
 *  @return   (std::wstring) unique record ID
 *
 *  @post   throws std::runtime_error when a GUID cannot be created or formatted
 */
/**************************************************************************************************/
std::wstring demo::createId()
{

    GUID id{}; /* Stable identity retained across callbacks and model updates */

    if (FAILED(CoCreateGuid(&id))) {

        throw std::runtime_error("Could not create a local workspace record ID.");
    }

    wchar_t textValue[40]{}; /* Buffer receiving a formatted identity or timestamp */

    if (StringFromGUID2(id, textValue, static_cast<int>(std::size(textValue))) == 0) {

        throw std::runtime_error("Could not format a local workspace record ID.");
    }

    return textValue;
}


/**************************************************************************************************/
/** @fn         demo::Board demo::createBoard(std::wstring title)
 *  @brief      Creates an empty Board with a fresh stable ID
 *
 *  @param    [in]  title   Board title
 *
 *  @return   (demo::Board) new non-week Board with no Lists or views
 */
/**************************************************************************************************/
demo::Board demo::createBoard(std::wstring title)
{

    return {std::move(title), {}, createId()};
}


/**************************************************************************************************/
/** @fn         std::wstring demo::deleteBoard(Workspace& workspace, std::wstring const& id)
 *  @brief      Deletes a Board and its contents from the workspace
 *  @details    Refuses to delete the last remaining Board; when the selected Board is deleted,
 *              selection moves to the first surviving Board
 *
 *  @param    [in,out]  workspace   workspace to modify
 *  @param    [in]      id          ID of the Board to delete
 *
 *  @return   (std::wstring) title of the deleted Board, for the Activity entry
 *
 *  @post   throws std::out_of_range for unknown IDs and std::runtime_error for the last Board
 */
/**************************************************************************************************/
std::wstring demo::deleteBoard(Workspace& workspace, std::wstring const& id)
{

    /* Matching found position in the current retained collection */

    auto found = std::find_if(workspace.boards.begin(), workspace.boards.end(), [&id](auto const& board) {

        return board.id == id;
    });

    if (found == workspace.boards.end()) {

        throw std::out_of_range("The Board could not be found.");
    }

    if (workspace.boards.size() <= 1) {

        throw std::runtime_error("Keep at least one Board in the workspace.");
    }

    auto title      = found->title;              /* Display title supplied to the current UI or record */
    auto selectedId = workspace.selectedBoardId; /* Stable identity retained for selected lookup and callbacks */

    if (selectedId == id) {

        selectedId = found == workspace.boards.begin() ? workspace.boards[1].id : workspace.boards.front().id;
    }

    workspace.boards.erase(found);
    workspace.selectedBoardId = std::move(selectedId);

    return title;
}


/**************************************************************************************************/
/** @fn         demo::List demo::createList(std::wstring title)
 *  @brief      Creates an empty List with a fresh stable ID
 *
 *  @param    [in]  title   List title
 *
 *  @return   (demo::List) new List with no Cards
 */
/**************************************************************************************************/
demo::List demo::createList(std::wstring title)
{

    return {createId(), std::move(title), {}};
}


/********************************************************************************************/
/** @fn         std::string demo::serializeCardExport(Card const& card)
 *  @brief      Exports local Card metadata without claiming canonical cross-client exchange.
 *
 *  @param      card  Card whose content is inspected or updated
 */
/********************************************************************************************/


std::string demo::serializeCardExport(Card const& card)
{

    JsonObject envelope; /* Local export document identifying its actual format */

    setString(envelope, L"format", L"Plenact.Windows.LocalCard.v1");
    envelope.SetNamedValue(L"card", serializeCard(card));

    return winrt::to_string(envelope.Stringify());
}


/********************************************************************************************/
/** @fn         demo::List demo::copyListForPlanning(List const& source, std::wstring title)
 *  @brief      Copies reusable content with fresh identities and reset execution state.
 *
 *  @param      source  Original record or file retained while preparing the new result
 *  @param      title  Display title supplied to the current UI or record
 */
/********************************************************************************************/

demo::List demo::copyListForPlanning(List const& source, std::wstring title)
{

    auto list = createList(std::move(title)); /* List record or identity used to locate the selected content */

    list.cards = source.cards;

    for (auto& card : list.cards) { /* Current card from list.cards; iteration preserves collection order */

        card.id = createId();
        card.start.clear();
        card.due.clear();
        card.bookmarked = false;
        card.lastViewed.clear();
        card.completed = false;
        card.comments.clear();
        card.history.clear();

        for (auto& attachment : card.attachments) { /* Current attachment from card.attachments; iteration preserves collection order */

            auto previous = attachment.id; /* Previous identity or category retained to detect a change */

            attachment.id = createId();

            if (card.coverAttachmentId == previous) {

                card.coverAttachmentId = attachment.id;
            }
        }

        for (auto& checklist : card.checklists) { /* Current checklist from card.checklists; iteration preserves collection order */

            checklist.id = createId();

            for (auto& item : checklist.items) { /* Current item from checklist.items; iteration preserves collection order */

                item.id        = createId();
                item.completed = false;
            }
        }
    }

    for (auto& card : list.cards) { /* Current card from list.cards; iteration preserves collection order */

        for (auto& checklist : card.checklists) { /* Current checklist from card.checklists; iteration preserves collection order */

            for (auto& item : checklist.items) { /* Current item from checklist.items; iteration preserves collection order */

                /* Traversal index index; loop continues while index < source.cards.size() */
                for (std::size_t index = 0; index < source.cards.size(); ++index) {

                    if (!item.targetCardId.empty() && item.targetCardId == source.cards[index].id) {

                        item.targetCardId = list.cards[index].id;
                        break;
                    }
                }
            }
        }
    }

    return list;
}


/**************************************************************************************************/
/** @fn         demo::Card demo::createCard(std::wstring title, std::wstring notes)
 *  @brief      Creates a Card with a fresh stable ID
 *
 *  @param    [in]  title   Card title
 *  @param    [in]  notes   Card Notes text (may be empty)
 *
 *  @return   (demo::Card) new Card without dates, labels, or checklists
 */
/**************************************************************************************************/
demo::Card demo::createCard(std::wstring title, std::wstring notes)
{

    return {createId(), std::move(title), std::move(notes), {}, {}, {}, {}, {}};
}


/**************************************************************************************************/
/** @fn         std::vector<std::wstring> demo::weekDayTitles(bool weekStartsOnSunday)
 *  @brief      Returns the seven weekday List titles in display order
 *  @details    Order honors the Sunday/Monday week-start preference; titles themselves are fixed
 *
 *  @param    [in]  weekStartsOnSunday  true to begin the week with Sunday
 *
 *  @return   (std::vector) weekday titles in display order
 */
/**************************************************************************************************/
std::vector<std::wstring> demo::weekDayTitles(bool weekStartsOnSunday)
{

    if (weekStartsOnSunday) {

        return {L"Sunday", L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday"};
    }

    return {L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday", L"Sunday"};
}


/**************************************************************************************************/
/** @fn         std::vector<std::wstring> demo::todayListTitles()
 *  @brief      Returns the Today view List titles: Today, On the Table, In the Queue, Scheduled
 *  @details    Index 0 is the legacy Today List title; the remaining three are the permanent
 *              Today Lists added to week Boards
 *
 *  @return   (std::vector) Today view titles in display order
 */
/**************************************************************************************************/
std::vector<std::wstring> demo::todayListTitles()
{

    return {L"Today", L"On the Table", L"In the Queue", L"Scheduled"};
}


/**************************************************************************************************/
/** @fn         bool demo::ensureTodayLists(Board& board)
 *  @brief      Adds the three permanent Today Lists to a Board when missing
 *  @details    Additive and idempotent: existing same-named Lists and their Cards are preserved;
 *              the legacy Today title (index 0) is not created here
 *
 *  @param    [in,out]  board   week Board to update
 *
 *  @return   (bool) true when any List was added
 */
/**************************************************************************************************/
bool demo::ensureTodayLists(Board& board)
{

    auto const titles = todayListTitles(); /* Display headings indexed by the selected metadata field */
    bool changed      = false;             /* Whether the operation added or changed retained workspace content */

    for (std::size_t index = 1; index < titles.size(); ++index) { /* Traversal index index; loop continues while index < titles.size() */

        auto const& title = titles[index]; /* Display title supplied to the current UI or record */

        /* Matching found position in the current retained collection */

        auto found = std::find_if(board.lists.begin(), board.lists.end(), [&title](auto const& list) {

            return list.title == title;
        });

        if (found == board.lists.end()) {

            board.lists.push_back(createList(title));
            changed = true;
        }
    }

    return changed;
}


/**************************************************************************************************/
/** @fn         std::wstring demo::currentDayTitle(SYSTEMTIME date)
 *  @brief      Returns the weekday List title for a date, e.g. Saturday
 *
 *  @param    [in]  date    local calendar date
 *
 *  @return   (std::wstring) weekday title matching the date
 *
 *  @post   throws std::runtime_error for invalid dates
 */
/**************************************************************************************************/
std::wstring demo::currentDayTitle(SYSTEMTIME date)
{

    auto const day = calendarDayOffset(date, 0); /* Calendar day or normalized date key used for scheduling */

    return weekDayTitles(true).at(day.wDayOfWeek);
}


/**************************************************************************************************/
/** @fn         bool demo::ensureCurrentDayList(Board& board, SYSTEMTIME date)
 *  @brief      Guarantees the current weekday List exists and migrates the legacy Today List once
 *  @details    Creates the missing weekday List empty; on first run (todayUsesWeekday false),
 *              appends the old Today List's Cards to the current weekday in their existing order
 *              with IDs and details preserved, removes the old List, and marks the migration done
 *
 *  @param    [in,out]  board   week Board to update
 *  @param    [in]      date    date selecting the current weekday
 *
 *  @return   (bool) true when the Board changed
 *
 *  @post   board.todayUsesWeekday is true
 */
/**************************************************************************************************/
bool demo::ensureCurrentDayList(Board& board, SYSTEMTIME date)
{

    auto const title = currentDayTitle(date); /* Display title supplied to the current UI or record */
    /* Matching found position in the current retained collection */

    auto found = std::find_if(board.lists.begin(), board.lists.end(), [&title](auto const& list) {

        return list.title == title;
    });

    bool changed = false; /* Whether the operation added or changed retained workspace content */

    if (found == board.lists.end()) {

        board.lists.push_back(createList(title));
        found   = std::prev(board.lists.end());
        changed = true;
    }

    if (!board.todayUsesWeekday) {

        for (auto& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

            if (list.title == L"Today") {

                found->cards.insert(found->cards.end(), std::make_move_iterator(list.cards.begin()),
                                    std::make_move_iterator(list.cards.end()));
            }
        }

        board.lists.erase(std::remove_if(board.lists.begin(), board.lists.end(),
                                         [](auto const& list) {

                                             return list.title == L"Today";
                                         }),
                          board.lists.end());
        board.todayUsesWeekday = true;
        changed                = true;
    }

    return changed;
}


/**************************************************************************************************/
/** @fn         demo::BoardView demo::createBoardView(Board const& board, std::wstring title,
 *                                                    std::vector<std::wstring> listIds)
 *  @brief      Validates and creates a custom view for a non-week Board
 *  @details    Rejects week Boards, blank names, the reserved names Plans and Activity, duplicate
 *              view names (case-insensitive), empty selections, duplicate List references, and
 *              Lists that do not belong to the Board
 *
 *  @param    [in]  board    owning Board the view will belong to
 *  @param    [in]  title    proposed view name
 *  @param    [in]  listIds  stable IDs of the selected Lists in display order
 *
 *  @return   (demo::BoardView) new view with a fresh stable ID
 *
 *  @post   throws std::invalid_argument describing the first validation failure
 */
/**************************************************************************************************/
demo::BoardView demo::createBoardView(Board const& board, std::wstring title, std::vector<std::wstring> listIds)
{

    if (board.isWeekBoard) {

        throw std::invalid_argument("Custom views are available on non-week Boards.");
    }

    if (title.empty() || title.find_first_not_of(L" \t\r\n") == std::wstring::npos) {

        throw std::invalid_argument("Enter a view name.");
    }

    if (_wcsicmp(title.c_str(), L"Plans") == 0 || _wcsicmp(title.c_str(), L"Activity") == 0) {

        throw std::invalid_argument("Choose a name other than Plans or Activity.");
    }

    for (auto const& view : board.views) { /* Current view from board.views; iteration preserves collection order */

        if (_wcsicmp(title.c_str(), view.title.c_str()) == 0) {

            throw std::invalid_argument("This Board already has a view with that name.");
        }
    }

    if (listIds.empty()) {

        throw std::invalid_argument("Select at least one List for the view.");
    }

    std::unordered_set<std::wstring> seen; /* Identities already encountered while checking uniqueness */

    for (auto const& id : listIds) { /* Current id from listIds; iteration preserves collection order */

        if (!seen.insert(id).second || std::none_of(board.lists.begin(), board.lists.end(), [&id](auto const& list) {

                return list.id == id;
            })) {

            throw std::invalid_argument("Select existing Lists from this Board only.");
        }
    }

    return {createId(), std::move(title), std::move(listIds)};
}


/**************************************************************************************************/
/** @fn         std::vector<std::size_t> demo::viewListIndices(Board const& board, std::wstring const& viewId)
 *  @brief      Resolves a custom view's List references to current List indices
 *  @details    Views reference Lists by stable ID, so saved selection and order survive List
 *              renames and reorders in Plans
 *
 *  @param    [in]  board   Board owning the view
 *  @param    [in]  viewId  ID of the view to resolve
 *
 *  @return   (std::vector) indices into board.lists in the view's saved order
 *
 *  @post   throws std::out_of_range for unknown views and std::runtime_error for missing Lists
 */
/**************************************************************************************************/
std::vector<std::size_t> demo::viewListIndices(Board const& board, std::wstring const& viewId)
{

    /* Custom view definition or associated navigation control */

    auto view = std::find_if(board.views.begin(), board.views.end(), [&viewId](auto const& value) {

        return value.id == viewId;
    });

    if (view == board.views.end()) {

        throw std::out_of_range("The Board view could not be found.");
    }

    std::vector<std::size_t> result; /* Result accumulated for the caller of this operation */

    for (auto const& id : view->listIds) { /* Current id from view->listIds; iteration preserves collection order */

        /* List record or identity used to locate the selected content */

        auto list = std::find_if(board.lists.begin(), board.lists.end(), [&id](auto const& value) {

            return value.id == id;
        });

        if (list == board.lists.end()) {

            throw std::runtime_error("The Board view references a missing List.");
        }

        result.push_back(static_cast<std::size_t>(list - board.lists.begin()));
    }

    return result;
}


/**************************************************************************************************/
/** @fn         std::wstring demo::deleteCard(Board& board, std::wstring const& listId,
 *                                            std::wstring const& cardId)
 *  @brief      Deletes one Card from a List
 *
 *  @param    [in,out]  board   Board containing the List
 *  @param    [in]      listId  ID of the List holding the Card
 *  @param    [in]      cardId  ID of the Card to delete
 *
 *  @return   (std::wstring) title of the deleted Card, for the Activity entry
 *
 *  @post   throws std::out_of_range when the List or Card cannot be found
 */
/**************************************************************************************************/
std::wstring demo::deleteCard(Board& board, std::wstring const& listId, std::wstring const& cardId)
{

    /* List record or identity used to locate the selected content */

    auto list = std::find_if(board.lists.begin(), board.lists.end(), [&listId](auto const& value) {

        return value.id == listId;
    });

    if (list == board.lists.end()) {

        throw std::out_of_range("The List could not be found.");
    }

    /* Card record being inspected or updated in this operation */

    auto card = std::find_if(list->cards.begin(), list->cards.end(), [&cardId](auto const& value) {

        return value.id == cardId;
    });

    if (card == list->cards.end()) {

        throw std::out_of_range("The Card could not be found.");
    }

    auto title = card->title; /* Display title supplied to the current UI or record */

    list->cards.erase(card);

    return title;
}


/**************************************************************************************************/
/** @fn         bool demo::ensureDemoWeekLists(Board& board)
 *  @brief      Adds missing sample weekday Lists to the Synthetic demo Board
 *  @details    Additive and idempotent: existing Lists are matched by ID or title and preserved
 *              with their Cards; only wholly missing weekday Lists are added with sample content
 *
 *  @param    [in,out]  board   Synthetic demo Board to update
 *
 *  @return   (bool) true when any List was added
 */
/**************************************************************************************************/
bool demo::ensureDemoWeekLists(Board& board)
{

    // clang-format off
    /* Built-in sample records considered for non-destructive enrichment */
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

    // clang-format on

    bool changed = false; /* Whether the operation added or changed retained workspace content */

    for (auto& sample : samples) { /* Current sample from samples; iteration preserves collection order */

        /* Existing record found before applying an additive change */

        auto existing = std::find_if(board.lists.begin(), board.lists.end(), [&sample](auto const& list) {

            return list.id == sample.id || list.title == sample.title;
        });

        if (existing == board.lists.end()) {

            board.lists.push_back(std::move(sample));
            changed = true;
        }
    }

    return changed;
}


/**************************************************************************************************/
/** @fn         bool demo::ensureDemoBoards(Workspace& workspace)
 *  @brief      Seeds the editable Projects and Study sample Boards exactly once
 *  @details    Skipped entirely after the first run (demoBoardsSeeded); existing Boards matching
 *              by ID or title are never overwritten, so renamed, edited, or deleted samples stay
 *              as the user left them
 *
 *  @param    [in,out]  workspace   workspace to seed
 *
 *  @return   (bool) true on the first seeding run
 *
 *  @post   workspace.demoBoardsSeeded is true
 */
/**************************************************************************************************/
bool demo::ensureDemoBoards(Workspace& workspace)
{

    if (workspace.demoBoardsSeeded) {

        return false;
    }

    // clang-format off
    /* Built-in sample records considered for non-destructive enrichment */
    std::vector<Board> samples{

        {L"Projects", {

            {L"demo-projects-ideas", L"Ideas", {

                {L"demo-projects-ideas-1", L"Plan a personal website",
                 L"Collect ideas for a simple home page, a project gallery, and a short introduction. "
                 L"Start with a sketch before choosing tools.",
                 L"", L"", L"", {L"Creative"}, {

                    {L"Explore the idea", {{L"Choose the audience", L"Action", true},
                                          {L"Sketch the home page", L"Action", false},
                                          {L"Collect three examples", L"Action", false}}}
                 }},
                {L"demo-projects-ideas-2", L"Create a workspace inspiration board",
                 L"Gather a few examples of calm, practical workspaces. Note what would make "
                 L"your own space easier to use rather than buying everything at once.",
                 L"", L"", L"", {L"Home"}, {}}
            }},
            {L"demo-projects-next", L"Next Up", {

                {L"demo-projects-next-1", L"Organize the workspace",
                 L"Choose one small area to reset: the desk, cables, or project supplies. "
                 L"Keep everyday tools within reach and give unfinished work a clear home.",
                 L"", L"", L"", {L"Home"}, {

                    {L"Desk reset", {{L"Sort loose papers", L"Action", false},
                                    {L"Label the cable drawer", L"Action", false},
                                    {L"Set aside a project tray", L"Action", false}}}
                 }},
                {L"demo-projects-next-2", L"Draft a release checklist",
                 L"Write down the steps for preparing a small application release: review changes, "
                 L"run tests, check the package, and write clear release notes.",
                 L"", L"", L"", {L"Development"}, {}}
            }},
            {L"demo-projects-progress", L"In Progress", {

                {L"demo-projects-progress-1", L"Build the website's first page",
                 L"Turn the home-page sketch into a working prototype. Focus on readable text, "
                 L"simple navigation, and a layout that works on a narrow screen.",
                 L"", L"", L"", {L"Development"}, {

                    {L"First-page review", {{L"Add the introduction", L"Action", true},
                                           {L"Link the project gallery", L"Action", false},
                                           {L"Check the mobile layout", L"Action", false}}}
                 }},
                {L"demo-projects-progress-2", L"Prepare the demo release",
                 L"Try the main navigation and open a few sample Cards. Capture any rough edges "
                 L"and describe what the demo can do without implying production readiness.",
                 L"", L"", L"", {L"Development"}, {}}
            }},
            {L"demo-projects-completed", L"Completed", {

                {L"demo-projects-completed-1", L"Set up the project folder",
                 L"The project now has a place for source files, design sketches, and release notes. "
                 L"Keep this Card as a record of the first step.",
                 L"", L"", L"", {L"Development"}, {

                    {L"Foundation", {{L"Create the folder structure", L"Action", true},
                                    {L"Write a short project brief", L"Action", true}}}
                 }},
                {L"demo-projects-completed-2", L"Capture the initial project goals",
                 L"Recorded the audience, the smallest useful result, and a few ideas for later. "
                 L"Review these Notes when deciding what belongs in the first release.",
                 L"", L"", L"", {L"Planning"}, {}}
            }}
        }, L"demo-board-projects"},
        {L"Study", {

            {L"demo-study-goals", L"Learning Goals", {

                {L"demo-study-goals-1", L"Build confidence with modern C++",
                 L"Focus on ownership, standard containers, and clear error handling. "
                 L"Use small examples that can be compiled and tested independently.",
                 L"", L"", L"", {L"C++"}, {

                    {L"Learning path", {{L"Review references and const", L"Action", true},
                                       {L"Practice RAII and smart pointers", L"Action", false},
                                       {L"Explore standard algorithms", L"Action", false}}}
                 }},
                {L"demo-study-goals-2", L"Develop a steady reading habit",
                 L"Choose one technical chapter at a time. Summarize the main idea in your own "
                 L"words and keep one question to investigate next.",
                 L"", L"", L"", {L"Reading"}, {}}
            }},
            {L"demo-study-week", L"This Week", {

                {L"demo-study-week-1", L"Read about C++ ownership",
                 L"Compare values, references, and unique ownership. Add a short example showing "
                 L"when a resource is released and why its lifetime is predictable.",
                 L"", L"", L"", {L"C++", L"Reading"}, {}},
                {L"demo-study-week-2", L"Review notes with a small self-quiz",
                 L"Close the reference material and explain three ideas from memory. "
                 L"Revisit any gaps, then update the Notes with a clearer explanation.",
                 L"", L"", L"", {L"Review"}, {

                    {L"Recall practice", {{L"Write three questions", L"Action", false},
                                         {L"Answer without looking", L"Action", false},
                                         {L"Review the gaps", L"Action", false}}}
                 }}
            }},
            {L"demo-study-practice", L"Practicing", {

                {L"demo-study-practice-1", L"Write a small task-list program",
                 L"Store a few tasks in a vector, find one by title, and print the results. "
                 L"Try an empty collection and a missing title as well as the happy path.",
                 L"", L"", L"", {L"C++", L"Exercise"}, {

                    {L"Hands-on exercise", {{L"Create the task model", L"Action", true},
                                           {L"Implement a title search", L"Action", false},
                                           {L"Test empty and missing results", L"Action", false}}}
                 }},
                {L"demo-study-practice-2", L"Explain a concept in your own words",
                 L"Pick RAII or iterator invalidation and write a short explanation for a beginner. "
                 L"Include one example and one common mistake.",
                 L"", L"", L"", {L"Exercise"}, {}}
            }},
            {L"demo-study-reference", L"Reference", {

                {L"demo-study-reference-1", L"Standard library reading notes",
                 L"Keep a short index of topics to revisit: vector growth, iterator validity, "
                 L"algorithm preconditions, and smart-pointer ownership. Prefer authoritative "
                 L"documentation when checking exact behavior.",
                 L"", L"", L"", {L"C++", L"Reference"}, {}},
                {L"demo-study-reference-2", L"Questions for the next study session",
                 L"How do references differ from pointers? When does a vector invalidate iterators? "
                 L"What makes a resource-owning type safe to move? Add answers as you learn.",
                 L"", L"", L"", {L"Reference"}, {}}
            }}
        }, L"demo-board-study"}
    };

    // clang-format on

    for (auto& sample : samples) { /* Current sample from samples; iteration preserves collection order */

        /* Existing record found before applying an additive change */

        auto existing = std::find_if(workspace.boards.begin(), workspace.boards.end(), [&sample](auto const& board) {

            return board.id == sample.id || board.title == sample.title;
        });

        if (existing == workspace.boards.end()) {

            workspace.boards.push_back(std::move(sample));
        }
    }

    workspace.demoBoardsSeeded = true;

    return true;
}


/**************************************************************************************************/
/** @fn         demo::Board demo::makeDemoBoard(Board board)
 *  @brief      Converts the decoded fixture Board into the week demo Board
 *  @details    Marks the Board as a week Board following the current week, appends the Next up,
 *              This week, Ideas, and Later sample Lists, and fills in the sample weekday Lists
 *
 *  @param    [in]  board   decoded Synthetic fixture Board
 *
 *  @return   (demo::Board) completed week demo Board
 */
/**************************************************************************************************/
demo::Board demo::makeDemoBoard(Board board)
{

    board.isWeekBoard        = true;
    board.followsCurrentWeek = true;
    // clang-format off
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
    // clang-format on

    ensureDemoWeekLists(board);

    return board;
}


/**************************************************************************************************/
/** @fn         bool demo::moveCard(Board& board, std::size_t sourceList, std::size_t sourceCard,
 *                                  std::size_t targetList, std::size_t insertionIndex)
 *  @brief      Moves a Card within a List or between Lists
 *  @details    Same-List moves reorder in place; cross-List moves transfer the Card intact with
 *              its ID, Notes, and details
 *
 *  @param    [in,out]  board           Board containing both Lists
 *  @param    [in]      sourceList      index of the List holding the Card
 *  @param    [in]      sourceCard      index of the Card within the source List
 *  @param    [in]      targetList      index of the destination List
 *  @param    [in]      insertionIndex  position the Card is inserted before
 *
 *  @return   (bool) true when the workspace changed
 *
 *  @post   throws std::out_of_range for invalid indices
 */
/**************************************************************************************************/
bool demo::moveCard(Board& board, std::size_t sourceList, std::size_t sourceCard, std::size_t targetList, std::size_t insertionIndex)
{

    auto& source = board.lists.at(sourceList).cards; /* Original record or file retained while preparing the new result */
    auto& target = board.lists.at(targetList).cards; /* Destination selected for the current Card or collection operation */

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


/**************************************************************************************************/
/** @fn         bool demo::moveList(Board& board, std::size_t sourceList, std::size_t insertionIndex)
 *  @brief      Reorders a List within its Board
 *
 *  @param    [in,out]  board           Board whose Lists are reordered
 *  @param    [in]      sourceList      index of the List to move
 *  @param    [in]      insertionIndex  position the List is inserted before
 *
 *  @return   (bool) true when the order changed
 *
 *  @post   throws std::out_of_range for invalid indices
 */
/**************************************************************************************************/
bool demo::moveList(Board& board, std::size_t sourceList, std::size_t insertionIndex)
{

    return moveWithin(board.lists, sourceList, insertionIndex);
}
