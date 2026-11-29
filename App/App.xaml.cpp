/**************************************************************************************************/
/** @file       App.xaml.cpp
 *  @brief      Plenact application object and launch wiring
 *  @details    Creates the MainWindow at launch, applies the Plenact window icon to the title bar
 *              and taskbar, and breaks into the debugger on unhandled exceptions in Debug builds.
 *              First authored code to run; the logical equivalent of main().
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

//Project Includes
#include "pch.h"
#include "App.xaml.h"
#include "MainWindow.xaml.h"
#include "Resource.h"

//Library Includes
#include <microsoft.ui.xaml.window.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;


//************************************************************************************************//
//                                       PRIVATE COMPONENTS                                       //
//************************************************************************************************//

/**************************************************************************************************/
/** @name       Anonymous namespace (App.xaml.cpp)
 *  @brief      Native application icon helpers
 *  @details    Loads appropriately sized executable icons and applies them to the desktop window.
 */
/**************************************************************************************************/
namespace
{

    /**********************************************************************************************/
    /** @fn         HICON loadPlenactIcon(int width, int height)
     *  @brief      Loads the Plenact application icon at the requested size
     *  @details    Resolves the executable's IDI_PLENACT resource as a shared image handle
     *
     *  @param    [in]  width   requested icon width in pixels
     *  @param    [in]  height  requested icon height in pixels
     *
     *  @return   (HICON) shared icon handle for the requested size
     *
     *  @pre    the Plenact icon resource is linked into the running executable
     *  @post   the returned handle is shared with the system and must not be destroyed
     */
    /**********************************************************************************************/
    HICON loadPlenactIcon(int width, int height)
    {

        auto const icon = /* Icon resource loaded for the current window/system metrics */
            static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_PLENACT), IMAGE_ICON, width, height, LR_SHARED));

        if (!icon) {

            auto const error = GetLastError(); /* Failure details or inline error control used by the current operation */

            throw winrt::hresult_error(error == ERROR_SUCCESS ? E_FAIL : HRESULT_FROM_WIN32(error),
                                       L"Could not load the Plenact window icon.");
        }

        return icon;
    }


    /**********************************************************************************************/
    /** @fn         void setPlenactWindowIcon(Window const& window)
     *  @brief      Applies the Plenact icon to a window's title bar and taskbar entry
     *  @details    Retrieves the native HWND from the WinUI Window and sends WM_SETICON for both
     *              the large and small icon sizes
     *
     *  @param    [in]  window  WinUI window to receive the icon
     *
     *  @pre    the window has been created and exposes IWindowNative
     *  @post   the window displays the Plenact icon in its title bar and taskbar
     */
    /**********************************************************************************************/
    void setPlenactWindowIcon(Window const& window)
    {

        auto const nativeWindow = window.as<::IWindowNative>(); /* Native-window interface used to access the Win32 owner handle */
        HWND handle{};                                          /* Win32 window handle receiving icon messages */

        winrt::check_hresult(nativeWindow->get_WindowHandle(&handle));

        /* Window icon sized for the current large-icon system metrics */

        auto const largeIcon = loadPlenactIcon(GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));

        /* Window icon sized for the current small-icon system metrics */

        auto const smallIcon = loadPlenactIcon(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));

        SendMessageW(handle, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(largeIcon));
        SendMessageW(handle, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(smallIcon));
    }
}


//************************************************************************************************//
//                                      FUNCTION DEFINITIONS                                      //
//************************************************************************************************//

/**************************************************************************************************/
/** @namespace  winrt::Plenact::implementation
 *  @brief      Application startup and window lifetime
 *  @details    Initializes the WinUI application and creates the main window when the application launches.
 */
/**************************************************************************************************/
namespace winrt::Plenact::implementation
{

    /**********************************************************************************************/
    /** @fn         App::App()
     *  @brief      Initializes the singleton application object
     *  @details    First line of authored code executed; the logical equivalent of main(). In
     *              Debug builds, installs an unhandled-exception hook that breaks into the
     *              debugger with the failure message available for inspection
     *
     *  @post   the application object is ready for OnLaunched
     *
     *  @note   XAML objects should not call InitializeComponent during construction; see
     *          https://github.com/microsoft/cppwinrt/tree/master/nuget#initializecomponent
     */
    /**********************************************************************************************/
    App::App()
    {

        // Xaml objects should not call InitializeComponent during construction.
        // See https://github.com/microsoft/cppwinrt/tree/master/nuget#initializecomponent

#if defined _DEBUG && !defined DISABLE_XAML_GENERATED_BREAK_ON_UNHANDLED_EXCEPTION
        UnhandledException([](IInspectable const&, UnhandledExceptionEventArgs const& e) {

            if (IsDebuggerPresent()) {

                auto errorMessage = e.Message(); /* Failure details retained for the current operation */

                __debugbreak();
            }

        });

#endif
    }


    /**********************************************************************************************/
    /** @fn         void App::OnLaunched(LaunchActivatedEventArgs const& e)
     *  @brief      Creates and activates the main Plenact window when the application launches
     *  @details    Constructs MainWindow, applies the Plenact window icon, and activates the
     *              window so it receives focus
     *
     *  @param    [in]  e   details about the launch request and process (unused)
     *
     *  @pre    the application object has been constructed
     *  @post   the main window is visible with the Plenact icon applied
     */
    /**********************************************************************************************/
    void App::OnLaunched([[maybe_unused]] LaunchActivatedEventArgs const& e)
    {

        window = make<MainWindow>();
        setPlenactWindowIcon(window);
        window.Activate();
    }
}
