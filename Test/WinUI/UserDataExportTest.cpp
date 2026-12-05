/**************************************************************************************************/
/** @file       UserDataExportTest.cpp
 *  @brief      Whole-workspace export preservation, completeness, and publication regressions
 */
/**************************************************************************************************/
#include "../../App/Workspace/UserDataExport.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>


/**************************************************************************************************/
/** @name       Anonymous namespace (UserDataExportTest.cpp)
 *  @brief      Isolated export fixtures and assertions
 *  @details    Temporary data never reads or writes the normal user's workspace.
 */
/**************************************************************************************************/

namespace
{

    /** @fn         void expect(bool value, char const* message)
     *  @brief      Stop the regression run when an export invariant fails
     */
    void expect(bool value, char const* message)
    {

        if (!value)

            throw std::runtime_error(message);
    }


    /** @fn         std::string read(std::filesystem::path const& path)
     *  @brief      Read exact bytes for preservation comparisons
     */
    std::string read(std::filesystem::path const& path)
    {

        std::ifstream file(path, std::ios::binary); /* Test file whose exact content is compared. */

        if (!file)

            throw std::runtime_error("Could not read an export test file.");

        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }


    /** @fn         void put(std::filesystem::path const& path, std::string const& text)
     *  @brief      Create one owned synthetic input or destination sentinel
     */
    void put(std::filesystem::path const& path, std::string const& text)
    {

        std::ofstream file(path, std::ios::binary); /* Isolated fixture output. */
        file.write(text.data(), static_cast<std::streamsize>(text.size()));

        if (!file)

            throw std::runtime_error("Could not prepare an export test file.");
    }


    /** @struct     ExportFixture
     *  @brief      Owns one unique temporary export test directory
     */
    struct ExportFixture
    {

        std::filesystem::path root; /* Entire fixture, created directly beneath the system temporary directory. */


        /** @fn ExportFixture()
         *  @brief Create this test run's source and output directories.
         */
        ExportFixture() : root(std::filesystem::temp_directory_path() / (L"plenact-export-test-" + demo::createId()))
        {

            std::filesystem::create_directories(root / L"data" / L"attachments");
            std::filesystem::create_directory(root / L"output");
        }


        /** @fn ~ExportFixture()
         *  @brief Clean only the verified owned system-temporary fixture directory.
         */
        ~ExportFixture()
        {

            std::error_code error;                                          /* Cleanup failure must not mask the original assertion. */
            auto resolved = std::filesystem::weakly_canonical(root, error); /* Validate the exact owned deletion target. */

            if (!error && resolved.parent_path() == std::filesystem::canonical(std::filesystem::temp_directory_path())
                && resolved.filename().wstring().find(L"plenact-export-test-") == 0)
                std::filesystem::remove_all(resolved, error);
        }


    };


}


/**************************************************************************************************/
/** @fn         void runUserDataExportTests(std::wstring const& fixturePath)
 *  @brief      Exercise complete export and failure paths with isolated local data
 *  @details    An explicit PLENACT_EXPORT_TEST_OUTPUT path retains a synthetic ZIP for independent readers.
 */
/**************************************************************************************************/
void runUserDataExportTests(std::wstring const& fixturePath)
{

    ExportFixture fixture;                                                /* Automatically cleaned synthetic source/output directories. */
    auto const store       = fixture.root / L"data" / L"workspace.json";  /* Isolated native workspace. */
    auto const attachments = store.parent_path() / L"attachments";        /* Owned flat original-file store. */
    auto const destination = fixture.root / L"output" / L"User data.zip"; /* Safe user-selected analogue. */
    auto board             = demo::createBoard(L"Export board");          /* Independent Board with stable record identities. */

    board.lists = {demo::createList(L"Active")};
    auto card   = demo::createCard(L"Unicode export \u2713", L"Saved Notes and original files."); /* Active fixture Card. */

    card.labels            = {L"Personal", L"Export"};
    card.members           = {L"Example Guide"};
    card.start             = L"2026-12-02";
    card.due               = L"2026-12-03";
    card.attachments       = {{demo::createId(), L"Original cover", L"cover-\u03bb.png", true}};
    card.coverAttachmentId = card.attachments[0].id;
    card.comments          = {{demo::createId(), L"A saved comment", L"Example Guide", L"2026-12-02 09:00:00"}};
    card.history           = {{demo::createId(), L"Created for export verification", L"Example Guide", L"2026-12-02 09:00:00"}};
    demo::Checklist checklist; /* Completed checklist progress remains independent of Card completion. */
    checklist.id    = demo::createId();
    checklist.title = L"Export checks";
    checklist.items.push_back({L"Keep progress", L"Action", true, demo::createId(), {}, {}});
    card.checklists.push_back(checklist);
    board.lists[0].cards.push_back(card);
    auto archived = demo::createCard(L"Archived activity", L"Retain archived content."); /* Retained archive original. */

    archived.attachments = {{demo::createId(), L"Archive file", L"archive.txt", false}};
    board.lists[0].archivedCards.push_back(archived);
    demo::Workspace workspace{board.id, {board}}; /* Complete saved export source. */
    workspace.profileDisplayName = L"Export Test Guide";
    workspace.profilePhoto       = L"iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+/l9sAAAAASUVORK5CYII=";
    workspace.weekStartsOnSunday = true;
    workspace.myDayHeightRatio   = 0.55;
    workspace.dailyPlans.push_back({L"2026-12-02", L"Keep a clear direction", {{board.id, card.id, card.title}}});
    workspace.activity.push_back({demo::createId(), L"2026-12-02 09:00:00", L"Export fixture activity"});
    auto listTemplate = demo::createList(L"Saved template"); /* Independently owned template data. */
    auto templateCard = demo::createCard(L"Template activity", L"Retain template Notes.");

    templateCard.attachments = {{demo::createId(), L"Template original", L"template.txt", false}};
    listTemplate.cards.push_back(templateCard);
    workspace.listTemplates.push_back(listTemplate);
    std::filesystem::copy_file(std::filesystem::path(fixturePath).parent_path() / L"SampleMedia" / L"plenact-sample-lake-v1.png",
                               attachments / L"cover-\u03bb.png");
    put(attachments / L"empty.txt", "");
    put(attachments / L"archive.txt", "Archived original\n");
    put(attachments / L"template.txt", "Template original\n");
    put(attachments / L"retained-orphan.bin", std::string("retained\0original", 17));
    workspace.appearance.mode           = 4;
    workspace.appearance.moods[3].title = L"Exported quiet space";
    demo::saveWorkspaceStore(store.wstring(), workspace);
    const auto sourceBytes = read(store);                             /* Saved file bytes must never change during export. */
    const auto coverBytes  = read(attachments / L"cover-\u03bb.png"); /* Original image must retain exact bytes. */
    auto snapshot          = demo::prepareUserDataExport(workspace);  /* Immutable saved values before any later draft edits. */

    workspace.profileDisplayName = L"Unsaved later draft";
    expect(demo::parseWorkspaceStore(snapshot.workspaceJson).appearance.mode == 4
               && demo::parseWorkspaceStore(snapshot.workspaceJson).appearance.moods[3].title == L"Exported quiet space",
           "User-data exports must retain customized daily moods.");
    expect(demo::parseWorkspaceStore(snapshot.workspaceJson).profileDisplayName == L"Export Test Guide",
           "Export snapshot must not follow later drafts.");
    expect(snapshot.referencedFiles.size() == 3, "Active, archived, and template originals must all be required.");
    demo::writeUserDataExport(snapshot, store.wstring(), destination.wstring());
    expect(read(store) == sourceBytes && read(attachments / L"cover-\u03bb.png") == coverBytes, "Export must not modify source data.");
    expect(read(destination).substr(0, 2) == "PK", "A completed export must be a ZIP file.");
    const auto goodArchive = read(destination); /* Existing destination retained across every rejected attempt. */
    auto mustFail          = [&](auto operation, char const* message) {

        bool failed = false; /* Confirm that unsafe/incomplete input was rejected. */

        try {

            operation();
        } catch (std::exception const&) {

            failed = true;
        }

        expect(failed, message);
        expect(read(destination) == goodArchive, "A failed export must preserve an existing destination.");
    };

    std::filesystem::rename(attachments / L"archive.txt", attachments / L"archive-moved.txt");
    mustFail(
        [&] {

            demo::writeUserDataExport(snapshot, store.wstring(), destination.wstring());
        },
        "A missing archived original must fail.");
    std::filesystem::rename(attachments / L"archive-moved.txt", attachments / L"archive.txt");
    HANDLE locked = CreateFileW((attachments / L"template.txt").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0,
                                nullptr); /* Simulate an unavailable original. */
    expect(locked != INVALID_HANDLE_VALUE, "Could not lock the test attachment.");
    mustFail(
        [&] {

            demo::writeUserDataExport(snapshot, store.wstring(), destination.wstring());
        },
        "A locked original must fail.");
    CloseHandle(locked);
    std::filesystem::create_directory(attachments / L"unexpected-folder");
    mustFail(
        [&] {

            demo::writeUserDataExport(snapshot, store.wstring(), destination.wstring());
        },
        "Unexpected directories must not be silently omitted.");
    std::filesystem::remove(attachments / L"unexpected-folder");
    mustFail(
        [&] {

            demo::writeUserDataExport(snapshot, store.wstring(), (store.parent_path() / L"unsafe.zip").wstring());
        },
        "Exports must not overwrite local workspace files.");
    mustFail(
        [&] {

            demo::writeUserDataExport(snapshot, store.wstring(), destination.wstring(), [&] {

                for (auto const& entry : std::filesystem::directory_iterator(destination.parent_path()))

                    if (entry.path().filename().wstring().find(L".Plenact-user-data-") == 0)

                        return true;

                return false;
            });

        },
        "Cancellation after staging must stop publication.");

    for (auto const& entry : std::filesystem::directory_iterator(destination.parent_path()))
        expect(entry.path() == destination, "Cancelled export must remove its temporary file.");
    expect(read(store) == sourceBytes, "Failure cases must not alter the source workspace.");
    auto plain = workspace; /* Saved model with no original-file references. */

    for (auto& list : plain.boards[0].lists) {

        list.archivedCards.clear();

        for (auto& item : list.cards) {

            item.attachments.clear();
            item.coverAttachmentId.clear();
        }
    }

    plain.listTemplates.clear();
    std::filesystem::create_directory(fixture.root / L"plain");
    const auto plainStore = fixture.root / L"plain" / L"workspace.json"; /* A valid workspace without an attachment directory. */

    demo::saveWorkspaceStore(plainStore.wstring(), plain);
    demo::writeUserDataExport(demo::prepareUserDataExport(plain), plainStore.wstring(),
                              (destination.parent_path() / L"plain.zip").wstring());
    expect(std::filesystem::is_regular_file(destination.parent_path() / L"plain.zip"),
           "An attachment-free workspace must export successfully.");

    wchar_t independent[32768]{}; /* Optional caller-owned output used by Python's independent ZIP reader. */
    const auto length = GetEnvironmentVariableW(L"PLENACT_EXPORT_TEST_OUTPUT", independent, static_cast<DWORD>(std::size(independent)));

    if (length) {

        expect(length < std::size(independent), "Independent test-output path is too long.");
        demo::writeUserDataExport(snapshot, store.wstring(), independent);
    }

    std::cout << "UserDataExport tests passed.\n";
}
