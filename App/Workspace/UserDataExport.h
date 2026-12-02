/**************************************************************************************************/
/** @file       UserDataExport.h
 *  @brief      Complete Windows-local workspace and attachment ZIP export
 */
/**************************************************************************************************/
#pragma once

#include "DemoWorkspace.h"
#include <functional>
#include <stdexcept>


/**************************************************************************************************/
/** @namespace  demo
 *  @brief      Windows-local user-data export boundary
 *  @details    Snapshots saved model values without mutating them; this is not an iOS interchange API.
 */
/**************************************************************************************************/

namespace demo
{

    /** @struct     UserDataExportSnapshot
     *  @brief      Immutable saved-workspace text and its required attachment names
     */
    struct UserDataExportSnapshot
    {

        std::string workspaceJson;                 /* Complete native workspace representation, including embedded profile photo. */
        std::vector<std::wstring> referencedFiles; /* Originals required by active, archived, and template Cards. */
        std::string createdUtc;                    /* UTC snapshot timestamp recorded in the export manifest. */
    };


    /** @class      UserDataExportCancelled
     *  @brief      Signals an explicitly cancelled export without publishing a partial archive
     */
    class UserDataExportCancelled : public std::runtime_error
    {

    public:
        /** @fn         UserDataExportCancelled()
         *  @brief Identify a cooperative cancellation separately from an I/O failure.
         */
        UserDataExportCancelled() : std::runtime_error("Export cancelled.")
        {

        }


    };


    /** @fn         UserDataExportSnapshot prepareUserDataExport(Workspace const& workspace)
     *  @brief Capture all current persisted fields and required originals without saving editor drafts.
     *  @param workspace Saved model snapshot to export.
     */
    UserDataExportSnapshot prepareUserDataExport(Workspace const& workspace);
    /** @fn         void writeUserDataExport(UserDataExportSnapshot const&, std::wstring const&, std::wstring const&, std::function<bool()> const&)
     *  @brief Publish one complete Windows-local ZIP; cancellation/failure preserves the previous destination.
     *  @pre snapshot was produced by prepareUserDataExport; source/destination paths are absolute.
     */
    void writeUserDataExport(UserDataExportSnapshot const& snapshot, std::wstring const& workspacePath, std::wstring const& destination,
                             std::function<bool()> const& cancelled = {});
}
