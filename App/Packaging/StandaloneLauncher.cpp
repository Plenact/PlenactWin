/**************************************************************************************************/
/** @file       StandaloneLauncher.cpp
 *  @brief      Self-extracting launcher for the standalone Plenact executable
 *  @details    The standalone Release build appends a zip payload and trailer to this launcher.
 *              At run time it extracts the application, runtime, and demo data into a temporary
 *              directory, runs Plenact.exe from there, and removes the directory on exit.
 *
 *  @author     Justin Reina, Firmware Engineer
 *  @created    11/14/26
 *  @last rev   11/15/26
 *
 *  @section    Opens
 *      none listed
 *
 *  @section    Legal Disclaimer
 *      ©2026 Justin Reina. All rights reserved. All contents of this source file and/or any other
 *      related source files are the explicit property of Justin Reina. Do not distribute.
 *      Do not copy.
 */
/**************************************************************************************************/

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

//Windows SDK Includes
#define WIN32_LEAN_AND_MEAN /* Limit Windows headers to the APIs needed by the launcher */
#include <windows.h>
#include <objbase.h>

//Standard Library Includes
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>


//************************************************************************************************//
//                                       PRIVATE COMPONENTS                                       //
//************************************************************************************************//

/**************************************************************************************************/
/** @name       Anonymous namespace (StandaloneLauncher.cpp)
 *  @brief      Standalone extraction and child-process helpers
 *  @details    Reads the embedded payload, manages temporary extraction, and runs the packaged application process.
 */
/**************************************************************************************************/
namespace
{

    //Definitions

    namespace fs = std::filesystem; /* filesystem alias for payload handling */

    constexpr char signature[] = "PLENZIP1"; /* payload trailer magic appended by BuildStandalone.ps1 */


    /**********************************************************************************************/
    /** @fn         std::wstring modulePath()
     *  @brief      Returns the full path of the running standalone executable
     *  @details    Queries GetModuleFileNameW for the current module
     *
     *  @return   (std::wstring) absolute path to the running executable
     *
     *  @post   throws std::runtime_error if the path cannot be resolved
     */
    /**********************************************************************************************/
    std::wstring modulePath()
    {

        std::wstring path(32768, L'\0'); /* Filesystem location used for the current input or output operation */
        /* Number of characters returned or required by the native operation */
        DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));

        if (length == 0 || length == path.size()) {

            throw std::runtime_error("Could not locate the standalone executable.");
        }

        path.resize(length);

        return path;
    }


    /**********************************************************************************************/
    /** @fn         fs::path createTempDirectory()
     *  @brief      Creates a uniquely named temporary directory for the extracted application
     *  @details    Combines the user's temp path with a fresh GUID in the form Plenact-{GUID}
     *
     *  @return   (fs::path) path of the created temporary directory
     *
     *  @post   the directory exists; throws std::runtime_error on any failure
     */
    /**********************************************************************************************/
    fs::path createTempDirectory()
    {

        std::wstring base(32768, L'\0'); /* Original value retained while preparing the proposed change */
        /* Number of characters returned or required by the native operation */
        DWORD length = GetTempPathW(static_cast<DWORD>(base.size()), base.data());

        if (length == 0 || length >= base.size()) {

            throw std::runtime_error("Could not locate the temporary directory.");
        }

        base.resize(length);

        GUID id; /* Stable identity retained across callbacks and model updates */

        if (FAILED(CoCreateGuid(&id))) {

            throw std::runtime_error("Could not create a temporary directory name.");
        }

        wchar_t name[40]{}; /* Display name or retained field text used by this component */

        if (StringFromGUID2(id, name, static_cast<int>(std::size(name))) == 0) {

            throw std::runtime_error("Could not format the temporary directory name.");
        }

        /* Filesystem location used for the current input or output operation */
        auto path = fs::path(base) / (std::wstring(L"Plenact-") + name);

        if (!CreateDirectoryW(path.c_str(), nullptr)) {

            throw std::runtime_error("Could not create the temporary application directory.");
        }

        return path;
    }


    /**********************************************************************************************/
    /** @fn         void writeArchive(fs::path const& directory)
     *  @brief      Copies the embedded zip payload out of the executable into payload.zip
     *  @details    Validates the PLENZIP1 trailer appended by BuildStandalone.ps1 (payload length
     *              followed by the signature), then streams the archive bytes in 64 KiB blocks
     *
     *  @param    [in]  directory   temporary directory receiving payload.zip
     *
     *  @pre    the running executable carries a valid appended payload and trailer
     *  @post   payload.zip exists in the directory; throws std::runtime_error on any failure
     */
    /**********************************************************************************************/
    void writeArchive(fs::path const& directory)
    {

        std::ifstream input(modulePath(), std::ios::binary | std::ios::ate);

        if (!input) {

            throw std::runtime_error("Could not open the standalone executable.");
        }

        auto length = input.tellg(); /* Number of characters returned or required by the native operation */
        /* Byte count of the appended archive-length and signature trailer */
        constexpr std::streamoff trailerSize = sizeof(std::uint64_t) + sizeof(signature) - 1;

        if (length < trailerSize) {

            throw std::runtime_error("The application payload is missing.");
        }

        input.seekg(-trailerSize, std::ios::end);

        std::uint64_t archiveLength{}; /* Payload ZIP byte count read from the executable trailer */

        std::array<char, sizeof(signature) - 1> marker{}; /* Signature bytes read from the executable trailer */

        input.read(reinterpret_cast<char*>(&archiveLength), sizeof(archiveLength));
        input.read(marker.data(), marker.size());

        if (!input || !std::equal(marker.begin(), marker.end(), signature) || archiveLength == 0
            || archiveLength > static_cast<std::uint64_t>(length - trailerSize)) {

            throw std::runtime_error("The application payload is invalid.");
        }

        input.seekg(length - trailerSize - static_cast<std::streamoff>(archiveLength));

        std::ofstream archive(directory / L"payload.zip", std::ios::binary);

        if (!archive) {

            throw std::runtime_error("Could not create the temporary application archive.");
        }

        std::array<char, 65536> buffer{}; /* Fixed-size transfer buffer for copying the appended payload */

        while (archiveLength > 0) {

            /* Number of matching entries accumulated for the current result */
            auto count = static_cast<std::streamsize>(std::min<std::uint64_t>(archiveLength, buffer.size()));

            input.read(buffer.data(), count);
            archive.write(buffer.data(), count);

            if (!input || !archive) {

                throw std::runtime_error("Could not copy the application payload.");
            }

            archiveLength -= static_cast<std::uint64_t>(count);
        }

        archive.close();

        if (!archive) {

            throw std::runtime_error("Could not finish writing the application archive.");
        }
    }


    /**********************************************************************************************/
    /** @fn         DWORD runProcess(fs::path const& executable, std::wstring arguments, DWORD flags)
     *  @brief      Runs a process and waits for it to finish
     *  @details    Quotes the executable path, launches with CreateProcessW, and blocks until the
     *              process exits
     *
     *  @param    [in]  executable  full path of the program to run
     *  @param    [in]  arguments   command-line arguments passed after the program name
     *  @param    [in]  flags       process-creation flags (e.g. CREATE_NO_WINDOW)
     *
     *  @return   (DWORD) exit code of the completed process
     *
     *  @post   process handles are closed; throws std::runtime_error on launch or wait failure
     */
    /**********************************************************************************************/
    DWORD runProcess(fs::path const& executable, std::wstring arguments, DWORD flags)
    {

        /* Invocation callback or command line used by this operation */
        std::wstring command = L"\"" + executable.wstring() + L"\" " + arguments;
        STARTUPINFOW startup{}; /* Native process startup settings for launching the application */

        startup.cb = sizeof(startup);

        PROCESS_INFORMATION process{}; /* Native process and thread handles returned by CreateProcessW */

        if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, flags, nullptr, nullptr, &startup, &process)) {

            throw std::runtime_error("Could not start an application component (Windows error " + std::to_string(GetLastError()) + ").");
        }

        CloseHandle(process.hThread);

        DWORD wait = WaitForSingleObject(process.hProcess, INFINITE); /* Wait result for the launched application process */
        DWORD exitCode{};                                             /* Application process exit status retrieved after termination */
        bool gotExitCode = GetExitCodeProcess(process.hProcess, &exitCode) != 0; /* Whether Windows returned the application exit status */

        CloseHandle(process.hProcess);

        if (wait != WAIT_OBJECT_0 || !gotExitCode) {

            throw std::runtime_error("Could not wait for an application component.");
        }

        return exitCode;
    }


    /**********************************************************************************************/
    /** @fn         void extractArchive(fs::path const& directory)
     *  @brief      Extracts payload.zip in place and removes the archive
     *  @details    Runs the Windows-provided tar.exe from the system directory with no visible
     *              window, then deletes payload.zip after a successful extraction
     *
     *  @param    [in]  directory   temporary directory containing payload.zip
     *
     *  @pre    writeArchive() has produced payload.zip in the directory
     *  @post   the application files are extracted and the archive is removed; throws
     *          std::runtime_error on any failure
     */
    /**********************************************************************************************/
    void extractArchive(fs::path const& directory)
    {

        std::wstring systemDirectory(32768, L'\0'); /* Filesystem location used for system Directory */
        /* Number of characters returned or required by the native operation */
        auto length = GetSystemDirectoryW(systemDirectory.data(), static_cast<UINT>(systemDirectory.size()));

        if (length == 0 || length >= systemDirectory.size()) {

            throw std::runtime_error("Could not locate Windows system tools.");
        }

        systemDirectory.resize(length);

        auto tar     = fs::path(systemDirectory) / L"tar.exe"; /* System archive extraction executable */
        auto archive = directory / L"payload.zip";             /* Temporary ZIP file receiving the embedded application payload */
        /* Quoted archive extraction arguments and destination directory */
        auto arguments = L"-xf \"" + archive.wstring() + L"\" -C \"" + directory.wstring() + L"\"";

        if (runProcess(tar, arguments, CREATE_NO_WINDOW) != 0) {

            throw std::runtime_error("Could not extract the application payload.");
        }

        if (!DeleteFileW(archive.c_str())) {

            throw std::runtime_error("Could not remove the temporary application archive.");
        }
    }
}


//************************************************************************************************//
//                                      FUNCTION DEFINITIONS                                      //
//************************************************************************************************//

/**************************************************************************************************/
/** @fn         int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
 *  @brief      Standalone launcher entry point
 *  @details    Extracts the embedded application into a temporary directory, runs Plenact.exe
 *              from there, and removes the directory afterwards. Any failure is reported in a
 *              message box and reflected in a nonzero exit code
 *
 *  @return   (int) exit code of Plenact.exe, or 1 on launcher failure
 *
 *  @pre    the executable was produced by BuildStandalone.ps1 with an appended payload
 *  @post   temporary files are removed even when the application or extraction fails
 */
/**************************************************************************************************/
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{

    fs::path directory;        /* Temporary extraction directory removed after the child process exits */
    int result = 1;            /* Result accumulated for the caller of this operation */
    std::wstring errorMessage; /* Failure details retained for the current operation */

    try {

        directory = createTempDirectory();
        writeArchive(directory);
        extractArchive(directory);
        result = static_cast<int>(runProcess(directory / L"Plenact.exe", L"", 0));
    } catch (std::exception const& error) {

        std::string message(error.what()); /* Exception text converted for the launcher error dialog */

        errorMessage.assign(message.begin(), message.end());
    }

    if (!directory.empty()) {

        std::error_code error; /* Failure details or inline error control used by the current operation */

        fs::remove_all(directory, error);

        if (error) {

            if (!errorMessage.empty()) {

                errorMessage += L"\n\n";
            }

            errorMessage += L"Could not remove temporary application files from:\n" + directory.wstring();
            result = 1;
        }
    }

    if (!errorMessage.empty()) {

        MessageBoxW(nullptr, errorMessage.c_str(), L"Plenact", MB_OK | MB_ICONERROR);
    }

    return result;
}
