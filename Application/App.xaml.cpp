#include "pch.h"
#include "App.xaml.h"
#include "MainWindow.xaml.h"
#include "Resource.h"

#include <microsoft.ui.xaml.window.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;

namespace
{
    HICON loadPlenactIcon(int width, int height)
    {
        auto const icon = static_cast<HICON>(LoadImageW(
            GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_PLENACT), IMAGE_ICON,
            width, height, LR_SHARED));
        if (!icon) {
            auto const error = GetLastError();
            throw winrt::hresult_error(
                error == ERROR_SUCCESS ? E_FAIL : HRESULT_FROM_WIN32(error),
                L"Could not load the Plenact window icon.");
        }
        return icon;
    }

    void setPlenactWindowIcon(Window const& window)
    {
        auto const nativeWindow = window.as<::IWindowNative>();
        HWND handle{};
        winrt::check_hresult(nativeWindow->get_WindowHandle(&handle));

        auto const largeIcon = loadPlenactIcon(GetSystemMetrics(SM_CXICON),
                                               GetSystemMetrics(SM_CYICON));
        auto const smallIcon = loadPlenactIcon(GetSystemMetrics(SM_CXSMICON),
                                               GetSystemMetrics(SM_CYSMICON));
        SendMessageW(handle, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(largeIcon));
        SendMessageW(handle, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(smallIcon));
    }
}

// To learn more about WinUI, the WinUI project structure,
// and more about our project templates, see: http://aka.ms/winui-project-info.

namespace winrt::Plenact::implementation
{
    /// <summary>
    /// Initializes the singleton application object.  This is the first line of authored code
    /// executed, and as such is the logical equivalent of main() or WinMain().
    /// </summary>
    App::App()
    {
        // Xaml objects should not call InitializeComponent during construction.
        // See https://github.com/microsoft/cppwinrt/tree/master/nuget#initializecomponent

#if defined _DEBUG && !defined DISABLE_XAML_GENERATED_BREAK_ON_UNHANDLED_EXCEPTION
        UnhandledException([](IInspectable const&, UnhandledExceptionEventArgs const& e)
        {
            if (IsDebuggerPresent())
            {
                auto errorMessage = e.Message();
                __debugbreak();
            }
        });
#endif
    }

    /// <summary>
    /// Invoked when the application is launched.
    /// </summary>
    /// <param name="e">Details about the launch request and process.</param>
    void App::OnLaunched([[maybe_unused]] LaunchActivatedEventArgs const& e)
    {
        window = make<MainWindow>();
        setPlenactWindowIcon(window);
        window.Activate();
    }
}

