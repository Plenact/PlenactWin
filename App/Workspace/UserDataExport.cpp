/**************************************************************************************************/
/** @file       UserDataExport.cpp
 *  @brief      Streaming, cancellable ZIP32 writer for Windows-local user data
 *  @details    Publishes a completed archive atomically. Sources are locked against writes while read.
 */
/**************************************************************************************************/
#include "UserDataExport.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdint>
#include <optional>
#include <filesystem>
#include <limits>
#include <set>
#include <system_error>
#include <utility>


/**************************************************************************************************/
/** @name       Anonymous namespace (UserDataExport.cpp)
 *  @brief      Owned file handles, ZIP framing, and export path checks
 *  @details    No original is changed and no attachment path is followed through a reparse point.
 */
/**************************************************************************************************/

namespace
{

    /** @struct     File
     *  @brief      Exclusively owns one native file or directory handle
     */
    struct File
    {

        HANDLE handle = INVALID_HANDLE_VALUE; /* Closed exactly once when the owner leaves scope. */


        /** @fn File(HANDLE value)
         *  @brief Adopt one native handle, including an invalid handle for failure reporting.
         */
        explicit File(HANDLE value) : handle(value)
        {

        }


        File(File const&)            = delete;
        File& operator=(File const&) = delete;


        /** @fn File(File&& other)
         *  @brief Transfer handle ownership without duplicating or closing it.
         */
        File(File&& other) noexcept : handle(std::exchange(other.handle, INVALID_HANDLE_VALUE))
        {

        }


        /** @fn ~File()
         *  @brief Close the handle owned by this scope.
         */
        ~File()
        {

            if (handle != INVALID_HANDLE_VALUE)
                CloseHandle(handle);
        }


    };


    /** @fn         void nativeFailure(char const* message)
     *  @brief      Report the last Windows operation failure with its native error code
     */
    [[noreturn]] void nativeFailure(char const* message)
    {

        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), message);
    }


    /** @fn         std::string utf8(std::wstring const& value)
     *  @brief      Encode a Windows filename as strict ZIP UTF-8
     */
    std::string utf8(std::wstring const& value)
    {

        if (value.empty())

            return {};
        const int length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0,
                                               nullptr, nullptr); /* Required UTF-8 byte count. */

        if (!length)
            nativeFailure("Could not encode an export filename");
        std::string result(length, '\0'); /* Encoded name, retained in both ZIP headers. */

        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), result.data(), length,
                                 nullptr, nullptr))
            nativeFailure("Could not encode an export filename");

        return result;
    }


    /** @fn         std::string jsonString(std::string const& value)
     *  @brief      Quote UTF-8 text for the export manifest without interpreting filenames as JSON
     */
    std::string jsonString(std::string const& value)
    {

        std::string result = "\""; /* Escaped JSON string including its opening delimiter. */

        for (unsigned char character : value) {

            if (character == '"' || character == '\\') {

                result += '\\';
                result += static_cast<char>(character);
            } else if (character < 32) {

                char escaped[7]{}; /* JSON escape for a control byte. */
                std::snprintf(escaped, sizeof(escaped), "\\u%04x", static_cast<unsigned int>(character));
                result += escaped;
            } else
                result += static_cast<char>(character);
        }

        return result + '"';
    }


    /** @fn         void checkCancellation(std::function<bool()> const& cancelled)
     *  @brief      Stop before further I/O when the user closes or cancels the export
     */
    void checkCancellation(std::function<bool()> const& cancelled)
    {

        if (cancelled && cancelled())

            throw demo::UserDataExportCancelled();
    }


    /** @fn         bool within(std::filesystem::path const& path, std::filesystem::path const& directory)
     *  @brief      Check Windows paths case-insensitively after resolving existing path aliases
     */
    bool within(std::filesystem::path const& path, std::filesystem::path const& directory)
    {

        auto candidate = std::filesystem::weakly_canonical(path).wstring();      /* Fully rooted destination. */
        auto parent    = std::filesystem::weakly_canonical(directory).wstring(); /* Owned workspace root. */

        while (parent.size() > 3 && (parent.back() == L'\\' || parent.back() == L'/'))
            parent.pop_back();

        return candidate.size() >= parent.size()
            && CompareStringOrdinal(candidate.data(), static_cast<int>(parent.size()), parent.data(), static_cast<int>(parent.size()), TRUE)
                   == CSTR_EQUAL
            && (candidate.size() == parent.size() || parent.back() == L'\\' || candidate[parent.size()] == L'\\'
                || candidate[parent.size()] == L'/');
    }


    /** @fn         void safeName(std::wstring const& name)
     *  @brief      Reject ambiguous or unsafe attachment entry names before creating an archive
     */
    void safeName(std::wstring const& name)
    {

        if (name.empty() || name == L"." || name == L".." || name.back() == L'.' || name.back() == L' '
            || name.find_first_of(L"<>:\"/\\|?*") != std::wstring::npos || std::any_of(name.begin(), name.end(), [](wchar_t c) {

                   return c < 32;
               }))

            throw std::runtime_error("An attachment has an unsupported filename.");
    }


    /** @struct     SourceFile
     *  @brief      Retains a locked attachment original through the entire export
     */
    struct SourceFile
    {

        std::wstring originalName; /* Exact source name used for case-insensitive completeness checks. */
        std::string name;          /* Safe UTF-8 archive-relative filename. */
        File file;                 /* Read handle that denies concurrent write/delete sharing. */
        std::uint32_t size;        /* Original byte count, bounded by ZIP32. */
    };


    /** @struct     ZipEntry
     *  @brief      Records one completed stored ZIP entry for the central directory and manifest
     */
    struct ZipEntry
    {

        std::string name;     /* UTF-8 entry path with fixed application-owned prefix. */
        std::uint32_t crc;    /* Standard ZIP CRC-32 of the emitted uncompressed bytes. */
        std::uint32_t size;   /* Emitted uncompressed byte count. */
        std::uint32_t offset; /* Local header offset from the beginning of the archive. */
    };


    /** @class      ZipWriter
     *  @brief      Writes uncompressed standard ZIP32 entries with UTF-8 names and CRC checksums
     *  @details    Rejects ZIP64-size archives rather than truncating sizes or offsets.
     */
    class ZipWriter
    {

        HANDLE output;                   /* Owned by the caller until the completed archive is flushed. */
        std::function<bool()> cancelled; /* Cooperative cancellation checked between file chunks. */
        std::uint64_t position{};        /* Total bytes emitted; never allowed to exceed ZIP32 offsets. */


        /** @fn         void bytes(void const* data, std::size_t size)
         *  @brief      Write a complete bounded byte range or fail the archive
         */
        void bytes(void const* data, std::size_t size)
        {

            if (position + size >= (std::numeric_limits<std::uint32_t>::max)())

                throw std::runtime_error("This export exceeds the supported 4 GB ZIP size. No archive was published.");
            DWORD written{}; /* Actual bytes accepted by the output handle. */

            if (!WriteFile(output, data, static_cast<DWORD>(size), &written, nullptr))
                nativeFailure("Could not write the export");

            if (written != size)

                throw std::runtime_error("The export could not be written completely.");
            position += size;
        }


        /** @fn         void number(std::uint32_t value, unsigned int width)
         *  @brief      Emit a little-endian ZIP integer without compiler packing assumptions
         */
        void number(std::uint32_t value, unsigned int width)
        {

            unsigned char data[4]{}; /* Encoded little-endian integer. */

            for (unsigned int i = 0; i < width; ++i)
                data[i] = static_cast<unsigned char>(value >> (i * 8));
            bytes(data, width);
        }


        /** @fn         static std::uint32_t updateCrc(std::uint32_t crc, unsigned char const* data, std::size_t size)
         *  @brief      Update the standard reflected ZIP CRC-32 across one streamed chunk
         */
        static std::uint32_t updateCrc(std::uint32_t crc, unsigned char const* data, std::size_t size)
        {

            static const auto table = [] {

                std::array<std::uint32_t, 256> values{}; /* Reflected polynomial lookup table. */

                for (std::uint32_t i = 0; i < values.size(); ++i) {

                    auto value = i; /* Remainder for this byte value. */

                    for (int bit = 0; bit < 8; ++bit)
                        value = (value >> 1) ^ ((value & 1) ? 0xedb88320u : 0u);
                    values[i] = value;
                }

                return values;
            }();

            for (std::size_t i = 0; i < size; ++i)
                crc = table[(crc ^ data[i]) & 0xff] ^ (crc >> 8);

            return crc;
        }


    public:
        std::vector<ZipEntry> entries; /* Completed entries; also used to enumerate payload integrity metadata. */


        /** @fn ZipWriter(HANDLE file, std::function<bool()> callback)
         *  @brief Bind a staging handle and cancellation callback for this archive.
         */
        ZipWriter(HANDLE file, std::function<bool()> callback) : output(file), cancelled(std::move(callback))
        {

        }


        /** @fn         void add(std::string const& name, std::string const* text, HANDLE input, std::uint32_t size)
         *  @brief      Stream text or one locked original into a stored ZIP entry
         */
        void add(std::string const& name, std::string const* text, HANDLE input, std::uint32_t size)
        {

            checkCancellation(cancelled);

            if (entries.size() >= 65534 || name.size() > 65535)

                throw std::runtime_error("The export contains too many files or an unsupported filename.");
            const auto offset = static_cast<std::uint32_t>(position); /* Position of this entry's local header. */

            number(0x04034b50, 4);
            number(20, 2);
            number(0x0808, 2);
            number(0, 2);
            number(0, 2);
            number(0x0021, 2);
            number(0, 4);
            number(0, 4);
            number(0, 4);
            number(static_cast<std::uint32_t>(name.size()), 2);
            number(0, 2);
            bytes(name.data(), name.size());
            std::array<unsigned char, 65536> buffer{}; /* Bounded attachment transfer buffer. */
            std::uint32_t remaining = size;            /* Bytes still needed from the snapshot original. */
            std::uint32_t crc       = 0xffffffffu;     /* Initial ZIP CRC remainder. */
            std::size_t textOffset{};                  /* Next byte in an in-memory JSON or explanatory document. */

            while (remaining) {

                checkCancellation(cancelled);
                const auto chunk = (std::min)(remaining, static_cast<std::uint32_t>(buffer.size())); /* Next bounded copy. */
                DWORD read       = chunk;                                                            /* Actual source bytes received. */

                if (text)
                    std::copy_n(text->data() + textOffset, chunk, buffer.data());
                else if (!ReadFile(input, buffer.data(), chunk, &read, nullptr))
                    nativeFailure("Could not read an attachment");

                if (read != chunk)

                    throw std::runtime_error("An attachment changed or could not be read completely.");
                crc = updateCrc(crc, buffer.data(), chunk);
                bytes(buffer.data(), chunk);
                remaining -= chunk;
                textOffset += chunk;
            }

            crc ^= 0xffffffffu;
            number(0x08074b50, 4);
            number(crc, 4);
            number(size, 4);
            number(size, 4);
            entries.push_back({name, crc, size, offset});
        }


        /** @fn         void text(std::string const& name, std::string const& value)
         *  @brief      Add one complete in-memory snapshot document
         */
        void text(std::string const& name, std::string const& value)
        {

            if (value.size() >= (std::numeric_limits<std::uint32_t>::max)())

                throw std::runtime_error("The workspace is too large for this export format.");
            add(name, &value, INVALID_HANDLE_VALUE, static_cast<std::uint32_t>(value.size()));
        }


        /** @fn         void finish()
         *  @brief      Finish the central directory before publication is allowed
         */
        void finish()
        {

            const auto start = static_cast<std::uint32_t>(position); /* Central directory beginning. */

            for (auto const& entry : entries) {

                checkCancellation(cancelled);
                number(0x02014b50, 4);
                number(20, 2);
                number(20, 2);
                number(0x0808, 2);
                number(0, 2);
                number(0, 2);
                number(0x0021, 2);
                number(entry.crc, 4);
                number(entry.size, 4);
                number(entry.size, 4);
                number(static_cast<std::uint32_t>(entry.name.size()), 2);
                number(0, 2);
                number(0, 2);
                number(0, 2);
                number(0, 2);
                number(0, 4);
                number(entry.offset, 4);
                bytes(entry.name.data(), entry.name.size());
            }

            const auto length = static_cast<std::uint32_t>(position - start); /* Central directory byte count. */

            number(0x06054b50, 4);
            number(0, 2);
            number(0, 2);
            number(static_cast<std::uint32_t>(entries.size()), 2);
            number(static_cast<std::uint32_t>(entries.size()), 2);
            number(length, 4);
            number(start, 4);
            number(0, 2);
        }


    };


    /** @struct     StagedExport
     *  @brief      Removes only this operation's unpublished temporary archive on normal failure
     */
    struct StagedExport
    {

        std::filesystem::path path; /* Unique sibling of the selected destination. */
        bool owned     = false;     /* Cleanup begins only after CREATE_NEW succeeds for this operation. */
        bool published = false;     /* Successful rename transfers ownership to the user. */


        /** @fn ~StagedExport()
         *  @brief Remove only a temporary file successfully created by this operation.
         */
        ~StagedExport()
        {

            if (owned && !published)
                DeleteFileW(path.c_str());
        }


    };


}


/**************************************************************************************************/
/** @namespace  demo
 *  @brief      Saved Windows workspace export API
 *  @details    Preparation stays on the caller's apartment; archive I/O can run on a worker thread.
 */
/**************************************************************************************************/

namespace demo
{

    /** @fn         UserDataExportSnapshot prepareUserDataExport(Workspace const& workspace)
     *  @brief      Snapshot every persisted model field and collect required attachment originals
     */
    UserDataExportSnapshot prepareUserDataExport(Workspace const& workspace)
    {

        UserDataExportSnapshot result; /* Owned values, independent of subsequent UI drafts or saves. */

        result.workspaceJson = serializeWorkspaceStore(workspace);
        auto collect         = [&result](List const& list) {

            for (auto const* cards : {&list.cards, &list.archivedCards})

                for (auto const& card : *cards)

                    for (auto const& attachment : card.attachments) {

                        safeName(attachment.fileName);
                        result.referencedFiles.push_back(attachment.fileName);
                    }

        };

        for (auto const& board : workspace.boards)

            for (auto const& list : board.lists)
                collect(list);

        for (auto const& list : workspace.listTemplates)
            collect(list);
        SYSTEMTIME utc{}; /* Snapshot capture time, independent of locale. */

        GetSystemTime(&utc);
        char timestamp[32]{}; /* ISO-8601 UTC export timestamp. */
        std::snprintf(timestamp, sizeof(timestamp), "%04u-%02u-%02uT%02u:%02u:%02uZ", utc.wYear, utc.wMonth, utc.wDay, utc.wHour,
                      utc.wMinute, utc.wSecond);
        result.createdUtc = timestamp;

        return result;
    }


    /** @fn         void writeUserDataExport(UserDataExportSnapshot const& snapshot, std::wstring const& workspacePath,
     *                                     std::wstring const& destination, std::function<bool()> const& cancelled)
     *  @brief      Export a complete local ZIP without modifying saved data or publishing partial output
     *  @details    All owned flat-store originals, including unreferenced files, are retained. Missing,
     *              locked, nested, or reparse-point sources reject the export before publication.
     */
    void writeUserDataExport(UserDataExportSnapshot const& snapshot, std::wstring const& workspacePath, std::wstring const& destination,
                             std::function<bool()> const& cancelled)
    {

        const std::filesystem::path workspace(workspacePath); /* Saved workspace location; never overwritten by export. */
        const std::filesystem::path target(destination);      /* Explicit user-selected ZIP path. */

        if (!workspace.is_absolute() || !target.is_absolute() || within(target, workspace.parent_path()))

            throw std::runtime_error("Choose an export location outside Plenact's local data folder.");

        if (CompareStringOrdinal(target.extension().c_str(), -1, L".zip", -1, TRUE) != CSTR_EQUAL)

            throw std::runtime_error("Choose a .zip filename for the user-data export.");
        const auto directory = workspace.parent_path() / L"attachments"; /* Complete current attachment store. */
        std::vector<SourceFile> files;     /* Original handles stay locked until all archive data is written. */
        std::optional<File> directoryLock; /* Prevent replacement of the attachment directory during enumeration. */
        const auto attributes = GetFileAttributesW(directory.c_str()); /* Distinguish absent store from inaccessible/unsafe sources. */

        if (attributes == INVALID_FILE_ATTRIBUTES) {

            const auto error = GetLastError(); /* Preserve the actual attribute lookup failure. */

            if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
                nativeFailure("Could not inspect attachments");

            if (!snapshot.referencedFiles.empty())

                throw std::runtime_error("An attachment folder is missing. No export was published.");
        } else {

            if (!(attributes & FILE_ATTRIBUTE_DIRECTORY) || (attributes & FILE_ATTRIBUTE_REPARSE_POINT))

                throw std::runtime_error("The attachment store is not a normal local directory.");
            directoryLock.emplace(CreateFileW(directory.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                              FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));

            if (directoryLock->handle == INVALID_HANDLE_VALUE)
                nativeFailure("Could not lock the attachment folder for export");
            BY_HANDLE_FILE_INFORMATION directoryInfo{}; /* Confirm the opened directory was not replaced with a link. */

            if (!GetFileInformationByHandle(directoryLock->handle, &directoryInfo))
                nativeFailure("Could not inspect the attachment folder");

            if (!(directoryInfo.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                || (directoryInfo.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))

                throw std::runtime_error("The attachment store changed to an unsupported linked directory.");

            for (auto const& entry : std::filesystem::directory_iterator(directory)) {

                checkCancellation(cancelled);
                const auto name = entry.path().filename().wstring(); /* One original in the owned flat attachment store. */

                safeName(name);
                const auto flags =
                    GetFileAttributesW(entry.path().c_str()); /* Reject folders and links rather than omitting their contents. */

                if (flags == INVALID_FILE_ATTRIBUTES)
                    nativeFailure("Could not inspect an attachment");

                if (flags & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))

                    throw std::runtime_error("An attachment is a folder or linked file. No export was published.");
                File input(CreateFileW(entry.path().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                       FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr)); /* Pin the original bytes. */

                if (input.handle == INVALID_HANDLE_VALUE)
                    nativeFailure("Could not read an attachment");

                if (GetFileType(input.handle) != FILE_TYPE_DISK)

                    throw std::runtime_error("An attachment is not a regular disk file.");
                BY_HANDLE_FILE_INFORMATION info{}; /* Verify the opened object, not only the earlier path attributes. */

                if (!GetFileInformationByHandle(input.handle, &info))
                    nativeFailure("Could not inspect an attachment");

                if (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))

                    throw std::runtime_error("A linked attachment cannot be exported.");

                if (info.nFileSizeHigh || info.nFileSizeLow == (std::numeric_limits<std::uint32_t>::max)())

                    throw std::runtime_error("An attachment exceeds the supported export size.");

                for (auto const& existing : files)

                    if (CompareStringOrdinal(existing.originalName.c_str(), -1, name.c_str(), -1, TRUE) == CSTR_EQUAL)

                        throw std::runtime_error("Attachment names differ only by case. No export was published.");
                files.push_back({name, "attachments/" + utf8(name), std::move(input), info.nFileSizeLow});

                if (files.size() > 65531)

                    throw std::runtime_error("The export contains too many attachment files.");
            }
        }

        for (auto const& required : snapshot.referencedFiles) {

            if (std::none_of(files.begin(), files.end(), [&required](auto const& file) {

                    return CompareStringOrdinal(file.originalName.c_str(), -1, required.c_str(), -1, TRUE) == CSTR_EQUAL;
                }))

                throw std::runtime_error("A referenced attachment is missing. No export was published.");
        }

        checkCancellation(cancelled);
        StagedExport staging{target.parent_path() / (L".Plenact-user-data-" + createId() + L".tmp")}; /* Only this export's scratch file. */

        {

            File output(CreateFileW(staging.path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL,
                                    nullptr)); /* Never overwrite an existing staging file. */

            if (output.handle == INVALID_HANDLE_VALUE)
                nativeFailure("Could not create the export file");
            staging.owned = true;
            ZipWriter zip(output.handle, cancelled); /* Standard ZIP32 archive with bounded memory use. */
            zip.text("workspace.json", snapshot.workspaceJson);

            for (auto const& file : files)
                zip.add(file.name, nullptr, file.file.handle, file.size);
            const std::string readme =
                "Plenact Windows User Data Export v1\r\n\r\nworkspace.json contains the complete Windows-local workspace "
                "snapshot.\r\nattachments/ contains owned original files, including retained unreferenced files.\r\nmanifest.json lists "
                "payload sizes and ZIP CRC-32 checksums (excluding itself).\r\n\r\nThis ordinary ZIP is not encrypted or an authenticated "
                "cloud backup.\r\nIt is not the canonical iOS interchange format. No in-app restore is provided by this feature.\r\n";
            zip.text("README.txt", readme);
            std::string manifest = "{\n  \"format\": \"Plenact.Windows.UserData.v1\",\n  \"created_utc\": "
                                 + jsonString(snapshot.createdUtc) + ",\n  \"entries\": [\n"; /* Payload integrity inventory. */
            bool first = true;                                                                /* JSON list delimiter state. */

            for (auto const& entry : zip.entries) {

                if (!first)
                    manifest += ",\n";
                first = false;
                char crc[9]{}; /* Fixed-width hexadecimal ZIP checksum. */
                std::snprintf(crc, sizeof(crc), "%08x", entry.crc);
                manifest += "    {\"path\": " + jsonString(entry.name) + ", \"bytes\": " + std::to_string(entry.size)
                          + ", \"crc32\": " + jsonString(crc) + "}";
            }

            manifest += "\n  ]\n}\n";
            zip.text("manifest.json", manifest);
            zip.finish();

            if (!FlushFileBuffers(output.handle))
                nativeFailure("Could not finish saving the export");
        }

        checkCancellation(cancelled);

        if (!MoveFileExW(staging.path.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            nativeFailure("Could not publish the completed export");
        staging.published = true;
    }
}
