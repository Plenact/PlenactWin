#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>

namespace
{
    namespace fs = std::filesystem;
    constexpr char signature[] = "PLENZIP1";

    std::wstring modulePath()
    {
        std::wstring path(32768, L'\0');
        DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0 || length == path.size()) {
            throw std::runtime_error("Could not locate the standalone executable.");
        }
        path.resize(length);
        return path;
    }

    fs::path createTempDirectory()
    {
        std::wstring base(32768, L'\0');
        DWORD length = GetTempPathW(static_cast<DWORD>(base.size()), base.data());
        if (length == 0 || length >= base.size()) {
            throw std::runtime_error("Could not locate the temporary directory.");
        }
        base.resize(length);
        GUID id;
        if (FAILED(CoCreateGuid(&id))) {
            throw std::runtime_error("Could not create a temporary directory name.");
        }
        wchar_t name[40]{};
        if (StringFromGUID2(id, name, static_cast<int>(std::size(name))) == 0) {
            throw std::runtime_error("Could not format the temporary directory name.");
        }
        auto path = fs::path(base) / (std::wstring(L"Plenact-") + name);
        if (!CreateDirectoryW(path.c_str(), nullptr)) {
            throw std::runtime_error("Could not create the temporary application directory.");
        }
        return path;
    }

    void writeArchive(fs::path const& directory)
    {
        std::ifstream input(modulePath(), std::ios::binary | std::ios::ate);
        if (!input) {
            throw std::runtime_error("Could not open the standalone executable.");
        }
        auto length = input.tellg();
        constexpr std::streamoff trailerSize = sizeof(std::uint64_t) + sizeof(signature) - 1;
        if (length < trailerSize) {
            throw std::runtime_error("The application payload is missing.");
        }
        input.seekg(-trailerSize, std::ios::end);
        std::uint64_t archiveLength{};
        std::array<char, sizeof(signature) - 1> marker{};
        input.read(reinterpret_cast<char*>(&archiveLength), sizeof(archiveLength));
        input.read(marker.data(), marker.size());
        if (!input || !std::equal(marker.begin(), marker.end(), signature)
            || archiveLength == 0
            || archiveLength > static_cast<std::uint64_t>(length - trailerSize)) {
            throw std::runtime_error("The application payload is invalid.");
        }
        input.seekg(length - trailerSize - static_cast<std::streamoff>(archiveLength));
        std::ofstream archive(directory / L"payload.zip", std::ios::binary);
        if (!archive) {
            throw std::runtime_error("Could not create the temporary application archive.");
        }
        std::array<char, 65536> buffer{};
        while (archiveLength > 0) {
            auto count = static_cast<std::streamsize>(
                std::min<std::uint64_t>(archiveLength, buffer.size()));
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

    DWORD runProcess(fs::path const& executable, std::wstring arguments, DWORD flags)
    {
        std::wstring command = L"\"" + executable.wstring() + L"\" " + arguments;
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, flags,
                            nullptr, nullptr, &startup, &process)) {
            throw std::runtime_error("Could not start an application component (Windows error "
                                     + std::to_string(GetLastError()) + ").");
        }
        CloseHandle(process.hThread);
        DWORD wait = WaitForSingleObject(process.hProcess, INFINITE);
        DWORD exitCode{};
        bool gotExitCode = GetExitCodeProcess(process.hProcess, &exitCode) != 0;
        CloseHandle(process.hProcess);
        if (wait != WAIT_OBJECT_0 || !gotExitCode) {
            throw std::runtime_error("Could not wait for an application component.");
        }
        return exitCode;
    }

    void extractArchive(fs::path const& directory)
    {
        std::wstring systemDirectory(32768, L'\0');
        auto length = GetSystemDirectoryW(systemDirectory.data(),
                                          static_cast<UINT>(systemDirectory.size()));
        if (length == 0 || length >= systemDirectory.size()) {
            throw std::runtime_error("Could not locate Windows system tools.");
        }
        systemDirectory.resize(length);
        auto tar = fs::path(systemDirectory) / L"tar.exe";
        auto archive = directory / L"payload.zip";
        auto arguments = L"-xf \"" + archive.wstring() + L"\" -C \"" + directory.wstring() + L"\"";
        if (runProcess(tar, arguments, CREATE_NO_WINDOW) != 0) {
            throw std::runtime_error("Could not extract the application payload.");
        }
        if (!DeleteFileW(archive.c_str())) {
            throw std::runtime_error("Could not remove the temporary application archive.");
        }
    }
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    fs::path directory;
    int result = 1;
    std::wstring errorMessage;
    try {
        directory = createTempDirectory();
        writeArchive(directory);
        extractArchive(directory);
        result = static_cast<int>(runProcess(directory / L"Plenact.exe", L"", 0));
    } catch (std::exception const& error) {
        std::string message(error.what());
        errorMessage.assign(message.begin(), message.end());
    }
    if (!directory.empty()) {
        std::error_code error;
        fs::remove_all(directory, error);
        if (error) {
            if (!errorMessage.empty()) {
                errorMessage += L"\n\n";
            }
            errorMessage += L"Could not remove temporary application files from:\n"
                + directory.wstring();
            result = 1;
        }
    }
    if (!errorMessage.empty()) {
        MessageBoxW(nullptr, errorMessage.c_str(), L"Plenact", MB_OK | MB_ICONERROR);
    }
    return result;
}
