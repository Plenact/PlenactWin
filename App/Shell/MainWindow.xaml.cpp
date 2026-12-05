/**************************************************************************************************/
/** @file       MainWindow.xaml.cpp
 *  @brief      Main Plenact window: Board rendering, navigation, editing dialogs, and drag & drop
 *  @details    Code-behind for MainWindow.xaml. Loads and seeds the workspace at startup, renders
 *              the selected Board's Lists and Cards for the Today, Week, Plans, Activity, and
 *              custom views, hosts the Board/List/Card editing dialogs with confirmation flows,
 *              and persists every change through the DemoWorkspace model
 */
/**************************************************************************************************/

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

//Project Includes
#include "pch.h"
#include "MainWindow.xaml.h"
#include "TodaySlogan.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

//Library Includes
#include <winrt/Windows.UI.Text.h>
#include <winrt/Windows.System.h>
#include <winrt/Microsoft.UI.Input.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Documents.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>

//Standard Library Includes
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cwctype>
#include <filesystem>
#include <iomanip>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <utility>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;


//************************************************************************************************//
//                                       PRIVATE COMPONENTS                                       //
//************************************************************************************************//

/**************************************************************************************************/
/** @name       Anonymous namespace (MainWindow.xaml.cpp)
 *  @brief      Window presentation, storage-path, and record lookup helpers
 *  @details    Builds shared controls, formats calendar values, locates local files, and resolves workspace records.
 */
/**************************************************************************************************/

namespace
{
    /**********************************************************************************************/
    /** @fn         SolidColorBrush color(uint8_t red, uint8_t green, uint8_t blue)
     *  @brief      Creates an opaque brush from RGB components
     *
     *  @param    [in]  red     red component (0-255)
     *  @param    [in]  green   green component (0-255)
     *  @param    [in]  blue    blue component (0-255)
     *
     *  @return   (SolidColorBrush) opaque brush in the requested color
     */
    /**********************************************************************************************/
    SolidColorBrush color(uint8_t red, uint8_t green, uint8_t blue)
    {
        return SolidColorBrush(Windows::UI::Color{255, red, green, blue});
    }


    /**********************************************************************************************/
    /** @fn         TextBlock label(std::wstring const& value, double size = 14)
     *  @brief      Creates a wrapped text block in the standard Plenact ink color
     *
     *  @param    [in]  value   text to display
     *  @param    [in]  size    font size in points (default 14)
     *
     *  @return   (TextBlock) configured text block
     */
    /**********************************************************************************************/
    TextBlock label(std::wstring const& value, double size = 14)
    {
        TextBlock result; /* Result accumulated for the caller of this operation */

        result.Text(value);
        result.FontSize(size);
        result.Foreground(color(43, 58, 52));
        result.TextWrapping(TextWrapping::Wrap);

        return result;
    }


    /**********************************************************************************************/
    /** @fn         TextBlock heading(std::wstring const& value, double size = 14)
     *  @brief      Creates a semibold label for headings
     *
     *  @param    [in]  value   text to display
     *  @param    [in]  size    font size in points (default 14)
     *
     *  @return   (TextBlock) semibold text block
     */
    /**********************************************************************************************/
    TextBlock heading(std::wstring const& value, double size = 14)
    {
        auto result = label(value, size); /* Result accumulated for the caller of this operation */

        result.FontWeight(Windows::UI::Text::FontWeights::SemiBold());

        return result;
    }


    /**********************************************************************************************/
    /** @fn         void addDetail(StackPanel const& content, std::wstring const& title,
     *                             std::wstring const& value)
     *  @brief      Appends a titled detail row to a Card-details panel
     *
     *  @param    [in]  content   panel receiving the detail
     *  @param    [in]  title     muted detail caption, e.g. Start
     *  @param    [in]  value     detail text
     */
    /**********************************************************************************************/
    void addDetail(StackPanel const& content, std::wstring const& title, std::wstring const& value)
    {
        StackPanel detail; /* Display surface grouping detail in add Detail */

        detail.Spacing(4);

        auto detailTitle = heading(title, 12); /* Small heading describing the current detail section */

        detailTitle.Foreground(color(103, 116, 108));
        detail.Children().Append(detailTitle);
        detail.Children().Append(label(value, 13));
        content.Children().Append(detail);
    }


    /**********************************************************************************************/
    /** @fn         Grid sectionHeading(std::wstring const& symbol, std::wstring const& title)
     *  @brief      Creates a section heading row with a symbol icon and title
     *  @details    Used by the Card details dialog for the Notes, checklist, and Comments sections
     *
     *  @param    [in]  symbol  single-glyph icon text, e.g. ☑
     *  @param    [in]  title   section title
     *
     *  @return   (Grid) two-column heading row
     */
    /**********************************************************************************************/
    Grid sectionHeading(std::wstring const& symbol, std::wstring const& title)
    {
        Grid row;                    /* Single displayed result, action, or activity entry */
        ColumnDefinition iconColumn; /* Layout definition controlling space for icon Column */

        iconColumn.Width(GridLength{28, GridUnitType::Pixel});
        row.ColumnDefinitions().Append(iconColumn);

        ColumnDefinition textColumn; /* Layout definition controlling space for text Column */

        textColumn.Width(GridLength{1, GridUnitType::Star});
        row.ColumnDefinitions().Append(textColumn);

        auto icon = label(symbol, 18); /* Icon resource loaded for the current window/system metrics */

        icon.FontFamily(FontFamily(L"Segoe UI Symbol"));
        icon.Foreground(color(67, 78, 73));
        row.Children().Append(icon);

        auto text = heading(title, 15); /* Prepared text read from the current draft or assembled for display */

        text.VerticalAlignment(VerticalAlignment::Center);
        Grid::SetColumn(text, 1);
        row.Children().Append(text);

        return row;
    }


    /**********************************************************************************************/
    /** @fn         std::wstring fixturePath()
     *  @brief      Returns the path of the checked-in synthetic fixture next to the executable
     *  @details    Resolves demo-data\complete-workspace.json relative to the running module
     *
     *  @return   (std::wstring) absolute fixture path
     *
     *  @post   throws std::runtime_error when the module path cannot be resolved
     */
    /**********************************************************************************************/
    std::wstring fixturePath()
    {
        std::wstring path(32768, L'\0'); /* Filesystem location used for the current input or output operation */
        /* Number of characters returned or required by the native operation */
        DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));

        if (length == 0 || length == path.size()) {

            throw std::runtime_error("Could not locate the running application.");
        }

        path.resize(length);

        return (std::filesystem::path(path).parent_path() / L"demo-data" / L"complete-workspace.json").wstring();
    }


    /**********************************************************************************************/
    /** @fn         std::wstring workspacePath()
     *  @brief      Returns the live workspace location under %LOCALAPPDATA%\Plenact
     *
     *  @return   (std::wstring) absolute path of workspace.json
     *
     *  @post   throws std::runtime_error when LOCALAPPDATA cannot be read
     */
    /**********************************************************************************************/
    std::wstring workspacePath()
    {
        /* Number of characters returned or required by the native operation */
        DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);

        if (length == 0) {

            throw std::runtime_error("Could not locate the local application data directory.");
        }

        std::wstring localAppData(length, L'\0'); /* LOCALAPPDATA directory resolved from the environment */
        /* Number of characters returned by the environment lookup */
        DWORD written = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData.data(), length);

        if (written == 0 || written >= length) {

            throw std::runtime_error("Could not read the local application data directory.");
        }

        localAppData.resize(written);

        return (std::filesystem::path(localAppData) / L"Plenact" / L"workspace.json").wstring();
    }


    /**********************************************************************************************/
    /** @fn         std::wstring trimmed(std::wstring value)
     *  @brief      Removes leading and trailing whitespace
     *
     *  @param    [in]  value   text to trim
     *
     *  @return   (std::wstring) trimmed text, possibly empty
     */
    /**********************************************************************************************/
    std::wstring trimmed(std::wstring value)
    {
        /* Beginning of the retained non-whitespace range */
        auto first = std::find_if_not(value.begin(), value.end(), [](wchar_t character) {

            return std::iswspace(character);
        });

        /* Matching last position in the current retained collection */
        auto last = std::find_if_not(value.rbegin(), value.rend(), [](wchar_t character) {

                        return std::iswspace(character);
                    }).base();

        return first < last ? std::wstring(first, last) : std::wstring{};
    }


    /**********************************************************************************************/
    /** @fn         std::wstring dateInputValue(std::wstring const& value)
     *  @brief      Extracts the YYYY-MM-DD portion of a stored date for the edit dialog
     *
     *  @param    [in]  value   stored Card date text
     *
     *  @return   (std::wstring) date prefix, or empty when the value has no date shape
     */
    /**********************************************************************************************/
    std::wstring dateInputValue(std::wstring const& value)
    {
        return value.size() >= 10 && value[4] == L'-' && value[7] == L'-' ? value.substr(0, 10) : std::wstring{};
    }


    /**********************************************************************************************/
    /** @fn         std::wstring updatedDateValue(std::wstring const& original, std::wstring const& input)
     *  @brief      Merges an edited date input with the original stored value
     *  @details    Unchanged inputs keep the original (preserving any time portion), cleared
     *              inputs remove the date, and new dates retain an original date-and-time suffix
     *
     *  @param    [in]  original    stored Card date text
     *  @param    [in]  input       date text from the edit dialog
     *
     *  @return   (std::wstring) stored value to save
     *
     *  @post   throws std::invalid_argument for invalid new dates
     */
    /**********************************************************************************************/
    std::wstring updatedDateValue(std::wstring const& original, std::wstring const& input)
    {
        auto date = trimmed(input); /* Calendar value or stored date document being inspected */

        if (date == dateInputValue(original)) {

            return original;
        }

        if (date.empty()) {

            return {};
        }

        if (!demo::isValidCalendarDate(date)) {

            throw std::invalid_argument("Enter a valid date in YYYY-MM-DD format.");
        }

        if (original.size() > 10 && original[10] == L'T') {

            return date + original.substr(10);
        }

        return date;
    }


    /**********************************************************************************************/
    /** @fn         template<typename Workspace> auto& boardById(Workspace& workspace,
     *                                                           std::wstring const& id)
     *  @brief      Finds a Board by ID in a const or mutable workspace
     *
     *  @param    [in]  workspace   workspace to search
     *  @param    [in]  id          Board ID to find
     *
     *  @return   (demo::Board&) matching Board, const-qualified to match the workspace
     *
     *  @post   throws std::logic_error when the Board is missing
     */
    /**********************************************************************************************/
    template<typename Workspace>
    auto& boardById(Workspace& workspace, std::wstring const& id)
    {
        /* Matching found position in the current retained collection */
        auto found = std::find_if(workspace.boards.begin(), workspace.boards.end(), [&id](auto const& board) {

            return board.id == id;
        });

        if (found == workspace.boards.end()) {

            throw std::logic_error("The Board is missing from the workspace.");
        }

        return *found;
    }


    /**********************************************************************************************/
    /** @fn         template<typename Workspace> auto& selectedBoard(Workspace& workspace)
     *  @brief      Returns the workspace's currently selected Board
     *
     *  @param    [in]  workspace   workspace to read
     *
     *  @return   (demo::Board&) selected Board, const-qualified to match the workspace
     *
     *  @post   throws std::logic_error when the selected Board is missing
     */
    /**********************************************************************************************/
    template<typename Workspace>
    auto& selectedBoard(Workspace& workspace) /* Retained selected Board snapshot used by selected Board */
    {
        return boardById(workspace, workspace.selectedBoardId);
    }


    /**********************************************************************************************/
    /** @fn         demo::Card& workspaceCard(demo::Workspace&, std::wstring const&, std::wstring const&, std::wstring const&)
     *  @brief      Resolves a mutable Card through its owning Board and List
     *
     *  @param      workspace  Workspace owning the records used by this operation
     *  @param      boardId  Stable identity of the owning or destination Board
     *  @param      listId  Stable identity of the List containing the selected Card
     *  @param      cardId  Stable identity of the Card being viewed or changed
     */
    /**********************************************************************************************/
    demo::Card& workspaceCard(demo::Workspace& workspace, std::wstring const& boardId, std::wstring const& listId,
                              std::wstring const& cardId)
    {
        auto& lists = boardById(workspace, boardId).lists; /* List records or identities belonging to the current Board */
        /* List record or identity used to locate the selected content */
        auto list = std::find_if(lists.begin(), lists.end(), [&listId](auto const& item) {

            return item.id == listId;
        });

        if (list != lists.end()) {

            /* Card record being inspected or updated in this operation */
            auto card = std::find_if(list->cards.begin(), list->cards.end(), [&cardId](auto const& item) {

                return item.id == cardId;
            });

            if (card != list->cards.end()) {

                return *card;
            }
        }

        throw std::logic_error("The Card could not be found.");
    }


    /**********************************************************************************************/
    /** @fn         std::wstring formatDate(SYSTEMTIME const& date)
     *  @brief      Formats a date as zero-padded YYYY-MM-DD
     *
     *  @param    [in]  date    date to format
     *
     *  @return   (std::wstring) formatted date text
     */
    /**********************************************************************************************/
    std::wstring formatDate(SYSTEMTIME const& date)
    {
        std::wostringstream value; /* Current decoded value or display object being prepared for its caller */

        value << std::setfill(L'0') << std::setw(4) << date.wYear << L'-' << std::setw(2) << date.wMonth << L'-' << std::setw(2)
              << date.wDay;

        return value.str();
    }


    /**********************************************************************************************/
    /** @fn         std::wstring dateOffset(SYSTEMTIME date, int days)
     *  @brief      Formats the date a given number of days away as YYYY-MM-DD
     *
     *  @param    [in]  date    starting date
     *  @param    [in]  days    signed day offset
     *
     *  @return   (std::wstring) formatted shifted date
     */
    /**********************************************************************************************/
    std::wstring dateOffset(SYSTEMTIME date, int days)
    {
        return formatDate(demo::calendarDayOffset(date, days));
    }


    /**********************************************************************************************/
    /** @fn         std::wstring localTimestamp()
     *  @brief      Formats the current local time for Activity entries
     *
     *  @return   (std::wstring) timestamp as YYYY-MM-DD HH:MM:SS
     */
    /**********************************************************************************************/
    std::wstring localTimestamp()
    {
        SYSTEMTIME time{}; /* Local calendar fields used for time */

        GetLocalTime(&time);

        std::wostringstream value; /* Current decoded value or display object being prepared for its caller */

        value << formatDate(time) << L' ' << std::setfill(L'0') << std::setw(2) << time.wHour << L':' << std::setw(2) << time.wMinute
              << L':' << std::setw(2) << time.wSecond;

        return value.str();
    }


    /**********************************************************************************************/
    /** @fn         std::wstring cardSummary(demo::Card const& card)
     *  @brief      Builds the muted metadata line shown under a Card title
     *  @details    Mentions Notes when present and summarizes checklist completion as done/total
     *
     *  @param    [in]  card    Card to summarize
     *
     *  @return   (std::wstring) summary text, or empty when there is nothing to show
     */
    /**********************************************************************************************/
    std::wstring cardSummary(demo::Card const& card)
    {
        std::wstring summary = card.completed ? L"Completed" : L""; /* Compact Card status and metadata summary */

        if (!card.description.empty()) {

            if (!summary.empty()) {

                summary += L" | ";
            }

            summary += L"Notes";
        }

        std::size_t completed = 0; /* Card completion flag or count of completed checklist actions */
        std::size_t total     = 0; /* Total checklist action count for the Card summary */

        for (auto const& checklist : card.checklists) { /* Current checklist from card.checklists; iteration preserves collection order */

            for (auto const& item : checklist.items) { /* Current item from checklist.items; iteration preserves collection order */

                ++total;

                if (item.completed) {

                    ++completed;
                }
            }
        }

        if (total != 0) {

            if (!summary.empty()) {

                summary += L"   ·   ";
            }

            summary += L"Checklist " + std::to_wstring(completed) + L"/" + std::to_wstring(total);
        }

        return summary;
    }
}


//************************************************************************************************//
//                                      FUNCTION DEFINITIONS                                      //
//************************************************************************************************//

/**************************************************************************************************/
/** @namespace  winrt::Plenact::implementation
 *  @brief      Desktop window orchestration
 *  @details    Implements startup, navigation, shortcuts, rendering, editors, reminders, and drag-and-drop interactions.
 */
/**************************************************************************************************/

namespace winrt::Plenact::implementation
{
    /**********************************************************************************************/
    /** @fn         void MainWindow::Root_Loaded(IInspectable const&, RoutedEventArgs const&)
     *  @brief      One-time window initialization: title bar, slogan timer, and workspace load
     *  @details    Extends content into the custom title bar, starts the minute timer that
     *              refreshes the slogan and week titles, loads or creates the saved workspace from
     *              the fixture seed, applies the additive migrations (demo week Lists, week-Board
     *              flags, sample Boards, Today Lists, current weekday, week titles), saves when
     *              anything changed, and shows the current view. Errors replace the Board area
     *              with a message
     *
     *  @post   the workspace is loaded and the UI reflects the selected Board
     */
    /**********************************************************************************************/
    void MainWindow::Root_Loaded(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        if (m_loaded) {

            return;
        }

        m_loaded = true;

        try {

            ExtendsContentIntoTitleBar(true);
            SetTitleBar(TitleBar());
            Root().SizeChanged([this](auto const&, SizeChangedEventArgs const& args) {

                if (CardOverlay().Visibility() == Visibility::Visible
                    && (args.NewSize().Width < 850) != (args.PreviousSize().Width < 850)) {

                    renderCardWorkspace();
                }

            });

            // Observe handled input too, so buttons, editors, and scrolling keep the startup sheet open.
            Input::PointerEventHandler startupInput{[weak = get_weak()](auto const&, auto const&) {

                if (auto self = weak.get()) {

                    self->cancelMyDayStartupDismissal();
                }

            }};

            Root().AddHandler(UIElement::PointerPressedEvent(), box_value(startupInput), true);
            Root().AddHandler(UIElement::PointerMovedEvent(), box_value(startupInput), true);
            Root().AddHandler(UIElement::PointerWheelChangedEvent(), box_value(startupInput), true);
            Closed([weak = get_weak()](auto const&, auto const&) {

                if (auto self = weak.get()) {

                    self->cancelMyDayStartupDismissal();
                }

            });

            MyDayResizeThumb().as<IUIElementProtected>().ProtectedCursor(
                Microsoft::UI::Input::InputSystemCursor::Create(Microsoft::UI::Input::InputSystemCursorShape::SizeNorthSouth));
            MyDayResizeThumb().DragStarted([this](auto const&, Primitives::DragStartedEventArgs const&) {

                MyDayResizeThumb().Focus(FocusState::Pointer);
            });

            MyDayResizeThumb().DragDelta([this](auto const&, Primitives::DragDeltaEventArgs const& args) {

                resizeMyDay(MyDaySheet().ActualHeight() - args.VerticalChange(), false);
            });

            MyDayResizeThumb().DragCompleted([this](auto const&, Primitives::DragCompletedEventArgs const&) {

                resizeMyDay(MyDaySheet().Height(), true);
            });

            MyDayResizeThumb().KeyDown([this](auto const&, Input::KeyRoutedEventArgs const& args) {

                using Windows::System::VirtualKey;

                if (args.Key() == VirtualKey::Up || args.Key() == VirtualKey::Down) {

                    resizeMyDay(MyDaySheet().ActualHeight() + (args.Key() == VirtualKey::Up ? 32 : -32), true);
                } else if (args.Key() == VirtualKey::Home) {

                    resizeMyDay(-1, true);
                } else if (args.Key() == VirtualKey::End) {

                    resizeMyDay(BoardScroll().ActualHeight() * 0.85, true);
                } else {

                    return;
                }

                args.Handled(true);
            });

            CloseMyDayButton().Click([this](auto const&, auto const&) {

                dismissMyDay();
            });

            MyDayBackdrop().PointerPressed([this](auto const&, Input::PointerRoutedEventArgs const& args) {

                dismissMyDay();
                args.Handled(true);
            });

            MyDayOverlay().SizeChanged([this](auto const&, SizeChangedEventArgs const&) {

                updateMyDayHeight();
            });

            NotificationsFlyout().Opening([this](auto const&, auto const&) {

                updateNotifications();
            });

            for (int index = 0; index < 9; ++index) { /* Traversal index index; loop continues while index < 9 */

                Input::KeyboardAccelerator shortcut; /* Ctrl+number accelerator for one visible navigation position */

                shortcut.Key(static_cast<Windows::System::VirtualKey>(static_cast<int>(Windows::System::VirtualKey::Number1) + index));
                shortcut.Modifiers(Windows::System::VirtualKeyModifiers::Control);
                shortcut.Invoked([this, index](auto const&, Input::KeyboardAcceleratorInvokedEventArgs const& args) {

                    args.Handled(tryNavigateViewShortcut(index));
                });

                Root().KeyboardAccelerators().Append(shortcut);
            }

            Input::KeyboardAccelerator sidebarShortcut; /* Ctrl+Space accelerator that toggles the navigation sidebar */

            sidebarShortcut.Key(Windows::System::VirtualKey::Space);
            sidebarShortcut.Modifiers(Windows::System::VirtualKeyModifiers::Control);
            sidebarShortcut.Invoked([this](auto const&, Input::KeyboardAcceleratorInvokedEventArgs const& args) {

                args.Handled(tryToggleNavigationShortcut());
            });

            Root().KeyboardAccelerators().Append(sidebarShortcut);

            // Preview runs before focused text boxes and other controls consume the chord.
            Root().PreviewKeyDown([this](auto const&, Input::KeyRoutedEventArgs const& args) {

                cancelMyDayStartupDismissal();

                using Windows::System::VirtualKey;

                if (CardOverlay().Visibility() == Visibility::Visible) {

                    if (args.Key() == VirtualKey::Escape && !hasModalEditor()) {

                        closeCardWorkspace();
                        args.Handled(true);
                    }

                    return;
                }

                if (args.Key() == VirtualKey::Escape && m_currentView == WorkspaceView::MyDay
                    && VisualTreeHelper::GetOpenPopupsForXamlRoot(Root().XamlRoot()).Size() == 0) {

                    dismissMyDay();
                    args.Handled(true);

                    return;
                }

                /* Queries whether the specified modifier key is currently pressed */
                auto down = [](VirtualKey key) {

                    return (Microsoft::UI::Input::InputKeyboardSource::GetKeyStateForCurrentThread(key)
                            & Windows::UI::Core::CoreVirtualKeyStates::Down)
                        != Windows::UI::Core::CoreVirtualKeyStates::None;
                };

                if (args.Key() == VirtualKey::Space && !down(VirtualKey::Control) && !down(VirtualKey::Shift) && !down(VirtualKey::Menu)
                    && !down(VirtualKey::LeftWindows) && !down(VirtualKey::RightWindows) && tryOpenMyDayShortcut()) {

                    args.Handled(true);

                    return;
                }

                if (!down(VirtualKey::Control) || down(VirtualKey::Shift) || down(VirtualKey::Menu) || down(VirtualKey::LeftWindows)
                    || down(VirtualKey::RightWindows)) {

                    return;
                }

                if (args.Key() == VirtualKey::Space) {

                    args.Handled(tryToggleNavigationShortcut());

                    return;
                }

                /* Position in the currently displayed or serialized collection */
                const int index = static_cast<int>(args.Key()) - static_cast<int>(VirtualKey::Number1);

                if (index >= 0 && index < 9 && tryNavigateViewShortcut(index)) {

                    args.Handled(true);
                }

            });

            BoardPickerButton().PointerEntered([this](auto const&, auto const&) {

                m_boardTitleHovered = true;
                animateBoardTitle(m_boardTitlePressed ? 1.0 : -2.0);
            });

            BoardPickerButton().PointerExited([this](auto const&, auto const&) {

                m_boardTitleHovered = false;

                if (!m_boardTitlePressed) {

                    animateBoardTitle(0);
                }

            });

            Input::PointerEventHandler titlePress{[this](auto const&, Input::PointerRoutedEventArgs const& args) {

                if (args.GetCurrentPoint(BoardPickerButton()).Properties().IsLeftButtonPressed()) {

                    m_boardTitlePressed = true;
                    animateBoardTitle(1, 80);
                }

            }}; /* Observe Button-handled presses without changing click behavior. */
            Input::PointerEventHandler titleRelease{[this](auto const&, auto const&) {

                m_boardTitlePressed = false;
                animateBoardTitle(m_boardTitleHovered ? -2.0 : 0.0);
            }}; /* Release, cancelled activation, and lost capture all leave the held state. */

            BoardPickerButton().AddHandler(UIElement::PointerPressedEvent(), box_value(titlePress), true);
            BoardPickerButton().AddHandler(UIElement::PointerReleasedEvent(), box_value(titleRelease), true);
            BoardPickerButton().AddHandler(UIElement::PointerCanceledEvent(), box_value(titleRelease), true);
            BoardPickerButton().AddHandler(UIElement::PointerCaptureLostEvent(), box_value(titleRelease), true);
            Input::KeyEventHandler titleKeyDown{[this](auto const&, Input::KeyRoutedEventArgs const& args) {

                if (!m_boardTitlePressed
                    && (args.Key() == Windows::System::VirtualKey::Space || args.Key() == Windows::System::VirtualKey::Enter)) {

                    m_boardTitlePressed = true;
                    animateBoardTitle(1, 80);
                }

            }}; /* Match the soft press for keyboard activation without swallowing keys. */
            Input::KeyEventHandler titleKeyUp{[this](auto const&, Input::KeyRoutedEventArgs const& args) {

                if (args.Key() == Windows::System::VirtualKey::Space || args.Key() == Windows::System::VirtualKey::Enter) {

                    m_boardTitlePressed = false;
                    animateBoardTitle(m_boardTitleHovered ? -2.0 : 0.0);
                }

            }};

            BoardPickerButton().AddHandler(UIElement::KeyDownEvent(), box_value(titleKeyDown), true);
            BoardPickerButton().AddHandler(UIElement::KeyUpEvent(), box_value(titleKeyUp), true);
            BoardPickerButton().LostFocus([this](auto const&, auto const&) {

                m_boardTitlePressed = false;
                animateBoardTitle(m_boardTitleHovered ? -2.0 : 0.0);
            });

            AddViewButton().PointerEntered([this](auto const&, auto const&) {

                m_addViewHovered = true;
                updateAddViewButton();
            });

            AddViewButton().PointerExited([this](auto const&, auto const&) {

                m_addViewHovered = false;
                updateAddViewButton();
            });

            AddViewButton().GotFocus([this](auto const&, auto const&) {

                updateAddViewButton();
            });

            AddViewButton().LostFocus([this](auto const&, auto const&) {

                updateAddViewButton();
            });

            DesktopNavigation().PaneOpening([this](auto const&, auto const&) {

                updateProfileLayout(true);
            });

            DesktopNavigation().PaneClosed([this](auto const&, auto const&) {

                updateProfileLayout(false);
            });

            BoardScroll().DragOver([this](auto const&, DragEventArgs const& args) {

                if (!m_dragList) {

                    return;
                }

                showListDropPosition(listDropIndex(args));
                args.AcceptedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
                args.DragUIOverride().Caption(L"Reorder List");
                args.Handled(true);
            });

            BoardScroll().DragLeave([this](auto const&, DragEventArgs const&) {

                if (m_dragList) {

                    showListDropPosition(std::nullopt);
                }

            });

            BoardScroll().Drop([this](auto const&, DragEventArgs const& args) {

                if (!m_dragList) {

                    return;
                }

                m_pendingListPosition = listDropIndex(args);
                showListDropPosition(std::nullopt);
                args.AcceptedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
                args.Handled(true);
            });

            updateSlogan();

            /* UI dispatcher retained for keyboard event routing */
            auto const dispatcher = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();

            m_sloganTimer = dispatcher.CreateTimer();
            m_sloganTimer.Interval(std::chrono::minutes{1});
            m_sloganTimer.IsRepeating(true);
            m_sloganTimer.Tick([this](auto const&, auto const&) {

                updateSlogan();
                updateWeekTitle();
            });

            m_workspacePath = workspacePath();

            /* Synthetic initial Board used only when a local workspace is first created */
            auto seed                 = demo::makeDemoBoard(demo::loadWorkspace(fixturePath()));
            auto const demoBoardId    = seed.id; /* Stable identity retained for demo Board lookup and callbacks */
            const auto sampleBaseline = seed;    /* Unmodified sample content used to protect edited Cards during enrichment */

            m_workspace = demo::loadOrCreateWorkspace(m_workspacePath, std::move(seed));

            auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */
            /* Retained demo Board snapshot used by Root Loaded */
            auto demoBoard = std::find_if(updated.boards.begin(), updated.boards.end(), [&demoBoardId](auto const& board) {

                return board.id == demoBoardId;
            });

            bool changed = false; /* Whether the operation added or changed retained workspace content */

            if (demoBoard != updated.boards.end()) {

                changed = demo::ensureDemoWeekLists(*demoBoard);

                if (!demoBoard->isWeekBoard) {

                    demoBoard->isWeekBoard = true;
                    changed                = true;
                }

                if (demoBoard->title == L"Synthetic board" && !demoBoard->followsCurrentWeek) {

                    demoBoard->followsCurrentWeek = true;
                    changed                       = true;
                }
            }

            SYSTEMTIME today{}; /* Current local calendar date used for scheduling or week titles */

            GetLocalTime(&today);
            changed = demo::ensureDemoBoards(updated) || changed;
            /* Bundled originals installed beside the local workspace before sample enrichment */
            const auto sampleMedia = (std::filesystem::path(fixturePath()).parent_path() / L"media").wstring();

            if (demo::installSampleMedia(m_workspacePath, sampleMedia)) {

                changed = demo::ensureRichSampleContent(updated, sampleBaseline) || changed;
            }

            for (auto& board : updated.boards) { /* Current board from updated.boards; iteration preserves collection order */

                if (board.isWeekBoard) {

                    changed = demo::ensureTodayLists(board) || changed;
                    changed = demo::ensureCurrentDayList(board, today) || changed;
                }
            }

            changed = demo::updateWeekBoardTitles(updated, today) || changed;

            if (changed) {

                demo::saveWorkspaceStore(m_workspacePath, updated);
                m_workspace = std::move(updated);
            }

            updateBoardsMenu();
            updateWeekStartMenu();
            startMyDayStartupPresentation();
            m_sloganTimer.Start();
        } catch (hresult_error const& error) {

            BoardColumns().Children().Clear();
            BoardColumns().Children().Append(label(std::wstring(error.message())));
        } catch (std::exception const& error) {

            BoardColumns().Children().Clear();
            BoardColumns().Children().Append(label(std::wstring(to_hstring(error.what()))));
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::Exit_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Exits Plenact from the System menu
     */
    /**********************************************************************************************/
    void MainWindow::Exit_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        Application::Current().Exit();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::ShowSystemStatus_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Shows the local-only storage status dialog
     *  @details    States that nothing is sent to a service or synchronized
     */
    /**********************************************************************************************/
    void MainWindow::ShowSystemStatus_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        DesktopNavigation().IsPaneOpen(false);

        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"System status"));
        dialog.Content(label(L"Plenact stores your Boards, Lists, Cards, and Notes locally on this "
                             L"PC. Nothing is sent to a service or synchronized."));
        dialog.CloseButtonText(L"Close");
        dialog.ShowAsync();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::ShowAbout_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Shows the About dialog with the Plenact logo and version
     */
    /**********************************************************************************************/
    void MainWindow::ShowAbout_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        DesktopNavigation().IsPaneOpen(false);

        try {

            StackPanel content; /* Child controls owned by the current editor or preview */

            content.HorizontalAlignment(HorizontalAlignment::Center);
            content.Spacing(8);

            Image logo; /* Application logo control displayed in the dialog */

            logo.Width(88);
            logo.Height(88);
            logo.Stretch(Stretch::Uniform);
            logo.HorizontalAlignment(HorizontalAlignment::Center);

            Microsoft::UI::Xaml::Media::Imaging::BitmapImage logoSource; /* Bitmap source loaded for the application logo */

            logoSource.UriSource(Windows::Foundation::Uri(L"ms-appx:///Assets/Plenact.png"));
            logo.Source(logoSource);
            content.Children().Append(logo);

            auto name = heading(L"Plenact", 20); /* Display name or retained field text used by this component */

            name.HorizontalAlignment(HorizontalAlignment::Center);
            content.Children().Append(name);

            auto version = label(L"Version 1.0.0.0", 13); /* Application version text displayed in the About dialog */

            version.HorizontalAlignment(HorizontalAlignment::Center);
            content.Children().Append(version);
            content.Children().Append(label(L"Plenact for Windows desktop.", 13));

            ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

            dialog.XamlRoot(Root().XamlRoot());
            dialog.Title(box_value(L"About Plenact"));
            dialog.Content(content);
            dialog.CloseButtonText(L"Close");
            dialog.ShowAsync();
        } catch (hresult_error const& error) {

            showError(std::wstring(error.message()));
        } catch (std::exception const& error) {

            showError(std::wstring(to_hstring(error.what())));
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::WeekStartsMonday_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Applies the Monday week-start preference from Settings
     */
    /**********************************************************************************************/
    void MainWindow::WeekStartsMonday_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        DesktopNavigation().IsPaneOpen(false);

        setWeekStart(false);
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::WeekStartsSunday_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Applies the Sunday week-start preference from Settings
     */
    /**********************************************************************************************/
    void MainWindow::WeekStartsSunday_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        DesktopNavigation().IsPaneOpen(false);

        setWeekStart(true);
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::BoardPickerButton_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Opens the Board picker flyout from the header button
     */
    /**********************************************************************************************/
    void MainWindow::BoardPickerButton_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        showBoardPicker();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::Search_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Finds Card titles and Notes across local Boards and opens existing Card details
     */
    /**********************************************************************************************/
    void MainWindow::Search_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        if (!m_loaded) {

            return;
        }


        /********************************************************************************************/
        /** @struct        CardMatch
         *  @brief      Retains stable source coordinates for one workspace search result
         */
        /********************************************************************************************/
        struct CardMatch
        {
            std::wstring boardId; /* Board owning the result */
            std::wstring listId;  /* List owning the result */
            std::wstring cardId;  /* Card to open */
        };


        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Search workspace"));
        dialog.CloseButtonText(L"Close");

        TextBox query; /* Normalized search text matched against retained workspace content */

        query.PlaceholderText(L"Search Card titles and Notes");
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(query, L"Search Card titles and Notes");

        TextBlock status; /* Native operation status or user-facing progress text */

        status.Text(L"Search across all local Boards.");
        status.TextWrapping(TextWrapping::Wrap);

        StackPanel results; /* Collection of matching content or Library result rows */

        results.Spacing(4);

        ScrollViewer scroller; /* Scroll container keeping dialog contents accessible */

        scroller.MaxHeight(320);
        scroller.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
        scroller.Content(results);

        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(8);
        content.Children().Append(query);
        content.Children().Append(status);
        content.Children().Append(scroller);
        dialog.Content(content);

        /* Selected input, record, or identity retained before rebuilding the UI */
        auto selected   = std::make_shared<std::optional<CardMatch>>();
        auto weakDialog = make_weak(dialog); /* Weak dialog reference used without extending its lifetime */

        query.TextChanged([this, weakDialog, results, status, selected](IInspectable const& sender, TextChangedEventArgs const&) {

            /* Draft text field for text; persisted only after explicit Save */
            const auto text  = std::wstring(sender.as<TextBox>().Text());
            const auto start = text.find_first_not_of(L" \t\r\n"); /* Editor or retained value for the activity start date */

            results.Children().Clear();

            if (start == std::wstring::npos) {

                status.Text(L"Search across all local Boards.");

                return;
            }

            /* Trimmed search term used for case-insensitive matching */
            const auto term = text.substr(start, text.find_last_not_of(L" \t\r\n") - start + 1);
            /* Tests whether a candidate contains the current search term */
            auto contains = [&term](std::wstring const& value) {

                return !value.empty()
                    && FindNLSStringEx(LOCALE_NAME_USER_DEFAULT, FIND_FROMSTART | NORM_IGNORECASE, value.c_str(), -1, term.c_str(), -1,
                                       nullptr, nullptr, nullptr, 0)
                           >= 0;
            };

            /* Current board from m_workspace.boards; iteration preserves collection order */
            for (auto const& board : m_workspace.boards) {

                for (auto const& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

                    for (auto const& card : list.cards) { /* Current card from list.cards; iteration preserves collection order */

                        if (!contains(card.title) && !contains(card.description)) {

                            continue;
                        }

                        Button result; /* Result accumulated for the caller of this operation */

                        result.HorizontalAlignment(HorizontalAlignment::Stretch);

                        TextBlock label; /* Wrapping display text or information-only menu heading */

                        label.Text(card.title + L"\n" + board.title + L" / " + list.title);
                        label.TextWrapping(TextWrapping::Wrap);
                        result.Content(label);

                        result.Click([weakDialog, selected, match = CardMatch{board.id, list.id, card.id}](IInspectable const&,
                                                                                                           RoutedEventArgs const&) {

                            if (auto openDialog = weakDialog.get()) {

                                *selected = match;
                                openDialog.Hide();
                            }

                        });

                        results.Children().Append(result);
                    }
                }
            }

            status.Text(results.Children().Size() == 0 ? L"No matching Cards." : L"Select a Card to open it.");
        });

        dialog.Opened([query](ContentDialog const&, ContentDialogOpenedEventArgs const&) {

            query.Focus(FocusState::Programmatic);
        });

        auto operation = dialog.ShowAsync(); /* Pending asynchronous dialog operation */

        operation.Completed([weak = get_weak(), selected](auto const&, Windows::Foundation::AsyncStatus completion) {

            if (auto self = weak.get(); self && completion == Windows::Foundation::AsyncStatus::Completed && *selected) {

                const auto& match = **selected; /* Single retained search result used to navigate by stable identity */

                self->showCard(match.boardId, match.listId, match.cardId);
            }

        });

    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::setWeekStart(bool sunday)
     *  @brief      Saves the week-start preference and refreshes the UI
     *  @details    No-ops (beyond re-checking the menu) when the preference is unchanged
     *
     *  @param    [in]  sunday  true for Sunday-first weekday ordering
     *
     *  @post   the preference is persisted and Week reorders its columns
     */
    /**********************************************************************************************/
    void MainWindow::setWeekStart(bool sunday)
    {
        if (m_workspace.weekStartsOnSunday == sunday) {

            updateWeekStartMenu();

            return;
        }

        try {

            auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

            updated.weekStartsOnSunday = sunday;
            commitWorkspace(std::move(updated));
        } catch (hresult_error const& error) {

            showError(std::wstring(error.message()));
        } catch (std::exception const& error) {

            showError(std::wstring(to_hstring(error.what())));
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::ShowDemoHelp_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Shows the How-to-use-this-demo dialog
     *  @details    Summarizes navigation, views, editing, drag & drop, and local persistence
     */
    /**********************************************************************************************/
    void MainWindow::ShowDemoHelp_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        DesktopNavigation().IsPaneOpen(false);

        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"How to use this demo"));
        dialog.Content(label(L"Week Boards offer Today and Week. Other Boards offer Plans, Activity, "
                             L"and + Add view to save a named selection of their existing Lists. "
                             L"Plans on non-week Boards shows all Lists. "
                             L"Today shares the current weekday List with Week, alongside "
                             L"On the Table, In the Queue, and Scheduled. These three Lists are always "
                             L"available on week Boards. Scheduled does not assign dates or reminders. Week shows a column "
                             L"for each weekday with sample Cards. Choose whether the week starts "
                             L"on Sunday or Monday in System > Settings. Plans shows the Board's "
                             L"other Lists; Activity shows local changes. Create, rename, or delete Boards "
                             L"from the menu. Deleting a Board also deletes its Lists and Cards; "
                             L"at least one Board must remain. Add Lists from Plans and Cards in any view. Right-click "
                             L"a List header to rename it, and right-click a Card to delete it or move it to "
                             L"another List. Open a Card and choose Edit to change its title, dates, "
                             L"or Notes. Drag Lists and Cards to reorder them. Changes are saved "
                             L"locally on this PC."));
        dialog.CloseButtonText(L"Close");
        dialog.ShowAsync();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::MyDay_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Returns to the desktop My day home from any Board
     */
    /**********************************************************************************************/
    void MainWindow::MyDay_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        if (!m_workspace.boards.empty()) {

            m_currentView = WorkspaceView::MyDay;
            showCurrentView();
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::Today_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Switches to the Today view
     */
    /**********************************************************************************************/
    void MainWindow::Today_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_currentView = WorkspaceView::Today;
        showCurrentView();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::Week_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Switches to the Week view
     */
    /**********************************************************************************************/
    void MainWindow::Week_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_currentView = WorkspaceView::Week;
        showCurrentView();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::Plans_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Opens the selected Board directly as Kanban columns
     */
    /**********************************************************************************************/
    void MainWindow::Plans_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_planListId.clear();
        m_currentView = WorkspaceView::Plans;
        showCurrentView();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::Activity_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Switches to the Activity view
     */
    /**********************************************************************************************/
    void MainWindow::Activity_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_currentView = WorkspaceView::Activity;
        showCurrentView();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::updateSlogan()
     *  @brief      Refreshes the header slogan when the daily rotation changes
     */
    /**********************************************************************************************/
    void MainWindow::updateSlogan()
    {
        if (!m_appearancePreview)
            applyAppearance(m_workspace.appearance);
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::applyAppearance(demo::DailyAppearance const& settings, int previewIndex)
     *  @brief      Applies a readable mood and stable daily wording without changing navigation.
     */
    /**********************************************************************************************/
    void MainWindow::applyAppearance(demo::DailyAppearance const& settings, int previewIndex)
    {
        SYSTEMTIME now{}; /* Local wall clock, including day changes and system time adjustments. */

        GetLocalTime(&now);
        auto index       = previewIndex < 0 ? demo::dailyMoodIndex(settings, now.wHour * 60 + now.wMinute)
                                            : static_cast<size_t>(previewIndex); /* Selected phase. */
        auto const& mood = settings.moods.at(index);                             /* Verified draft or saved phase. */
        auto const& subtitle =
            mood.subtitles[(now.wYear * 366u + now.wMonth * 31u + now.wDay) % mood.subtitles.size()]; /* Stable choice all day. */
        auto key = mood.firstColor + mood.lastColor + mood.title + L"\n" + subtitle;                  /* Appearance identity. */

        if (key == m_appearanceKey)

            return;
        auto color = [](std::wstring const& value) {

            auto rgb = std::stoul(value.substr(1), nullptr, 16); /* Verified hexadecimal RGB. */

            return Windows::UI::Color{255, static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb)};
        };

        auto first   = color(mood.firstColor); /* Header and first gradient endpoint. */
        auto last    = color(mood.lastColor);  /* Final gradient endpoint. */
        auto channel = [](uint8_t value) {

            double component = value / 255.0; /* Linearized sRGB for readable foreground selection. */

            return component <= 0.04045 ? component / 12.92 : std::pow((component + 0.055) / 1.055, 2.4);
        };

        auto foreground = [&](Windows::UI::Color background) {

            double luminance =
                0.2126 * channel(background.R) + 0.7152 * channel(background.G) + 0.0722 * channel(background.B); /* Surface contrast. */
            auto darkInk         = color(L"#233F36"); /* Preserve Plenact green wherever it remains readable. */
            double darkLuminance = 0.2126 * channel(darkInk.R) + 0.7152 * channel(darkInk.G) + 0.0722 * channel(darkInk.B);

            return (luminance + 0.05) / (darkLuminance + 0.05) >= 4.5 ? darkInk : color(luminance > 0.179 ? L"#000000" : L"#FFFFFF");
        }; /* Select ink independently for the workspace header and quieter title bar. */

        auto ink = foreground(first); /* Existing workspace header contrast. */
        std::array<wchar_t const*, 4> titlePresets{L"#F4ECE5", L"#F0EDE4", L"#DED5CE",
                                                   L"#202C2C"}; /* Morning, Day, Evening, Night neutrals. */
        auto titleColor = color(titlePresets[index]);           /* Dedicated title-bar companion for an unchanged preset palette. */

        demo::DailyAppearance defaultAppearance;               /* Own the preset palette throughout comparison. */
        auto const& defaults = defaultAppearance.moods[index]; /* Palette comparison ignores changes to wording and start times. */
        auto sameColor       = [](std::wstring const& left, std::wstring const& right) {

            return std::stoul(left.substr(1), nullptr, 16) == std::stoul(right.substr(1), nullptr, 16);
        }; /* Hexadecimal spelling and case do not affect preset recognition. */

        if (!sameColor(mood.firstColor, defaults.firstColor) || !sameColor(mood.lastColor, defaults.lastColor)) {

            double brightness =
                0.2126 * channel(first.R) + 0.7152 * channel(first.G) + 0.0722 * channel(first.B); /* Customized palette family. */
            auto base = color(brightness > 0.179 ? L"#F0EEEA" : L"#202626"); /* Readable neutral frame for custom light or dark palettes. */
            auto mix  = [](uint8_t neutral, uint8_t tint) {

                return static_cast<uint8_t>((neutral * 85 + tint * 15 + 50) / 100);
            }; /* Retain only a restrained hint of the user's chosen color. */

            titleColor = Windows::UI::Color{255, mix(base.R, first.R), mix(base.G, first.G), mix(base.B, first.B)};
        }

        auto titleInk = foreground(titleColor); /* Caption controls and title text share the title bar's own contrast. */

        WindowTitleSurface().Background(Media::SolidColorBrush(titleColor));
        MyDayHeaderSurface().Background(Media::SolidColorBrush(titleColor));
        MyDayResizeThumb().Foreground(Media::SolidColorBrush(titleInk));
        CloseMyDayButton().Foreground(Media::SolidColorBrush(titleInk));
        CloseMyDayButton().Resources().Insert(box_value(L"ButtonForegroundPointerOver"), Media::SolidColorBrush(titleInk));
        CloseMyDayButton().Resources().Insert(box_value(L"ButtonForegroundPressed"), Media::SolidColorBrush(titleInk));
        CloseMyDayButton().Resources().Insert(box_value(L"ButtonBackgroundPointerOver"),
                                              Media::SolidColorBrush(Windows::UI::Color{20, titleInk.R, titleInk.G, titleInk.B}));
        CloseMyDayButton().Resources().Insert(box_value(L"ButtonBackgroundPressed"),
                                              Media::SolidColorBrush(Windows::UI::Color{32, titleInk.R, titleInk.G, titleInk.B}));
        MoodHeader().Background(Media::SolidColorBrush(first));
        ApplicationMenuIcon().Foreground(Media::SolidColorBrush(titleInk));
        AppWindow().TitleBar().ButtonForegroundColor(titleInk);
        AppWindow().TitleBar().ButtonBackgroundColor(titleColor);
        AppWindow().TitleBar().ButtonInactiveForegroundColor(titleInk);
        AppWindow().TitleBar().ButtonInactiveBackgroundColor(titleColor);
        WindowMoodTitle().Foreground(Media::SolidColorBrush(titleInk));
        WindowMoodTitle().Text(mood.title + L" | Plenact");
        Title(mood.title + L" | Plenact");
        BoardPickerButton().Foreground(Media::SolidColorBrush(ink));
        BoardPickerButton().Resources().Insert(box_value(L"ButtonForegroundPointerOver"), Media::SolidColorBrush(ink));
        BoardPickerButton().Resources().Insert(box_value(L"ButtonForegroundPressed"), Media::SolidColorBrush(ink));

        for (auto button : {HeaderCreateButton(), HeaderSecondaryButton(), HeaderLatestButton(), HeaderSettingsButton(),
                            HeaderSearchButton(), NotificationsButton()}) {

            button.Foreground(Media::SolidColorBrush(ink));
            button.Resources().Insert(box_value(L"ButtonForegroundPointerOver"), Media::SolidColorBrush(ink));
            button.Resources().Insert(box_value(L"ButtonForegroundPressed"), Media::SolidColorBrush(ink));
        }

        FocusSlogan().Foreground(Media::SolidColorBrush(ink));
        FocusSlogan().Text(subtitle);
        auto gradient =
            MoodSurface().Background().as<Media::LinearGradientBrush>(); /* Existing brush retains interrupted transition colors. */
        auto stops     = gradient.GradientStops();                       /* Three endpoints in the established desktop backdrop. */
        auto oldFirst  = stops.GetAt(0).Color();                         /* Effective colors before stopping the previous transition. */
        auto oldMiddle = stops.GetAt(1).Color();
        auto oldLast   = stops.GetAt(2).Color();

        if (m_moodAnimation)
            m_moodAnimation.Stop();
        stops.GetAt(0).Color(oldFirst);
        stops.GetAt(1).Color(oldMiddle);
        stops.GetAt(2).Color(oldLast);
        Windows::UI::Color middle{255, static_cast<uint8_t>((first.R + last.R) / 2), static_cast<uint8_t>((first.G + last.G) / 2),
                                  static_cast<uint8_t>((first.B + last.B) / 2)}; /* Blended center. */
        using namespace Media::Animation;
        m_moodAnimation = Storyboard();
        std::array<Windows::UI::Color, 3> colors{first, middle, last}; /* Target gradient. */
        bool animate =
            !m_appearanceKey.empty() && Windows::UI::ViewManagement::UISettings().AnimationsEnabled(); /* Initial render is immediate. */

        for (uint32_t i = 0; i < 3; ++i) {

            auto stop = stops.GetAt(i); /* Animated stop. */

            if (animate) {

                ColorAnimation transition; /* Gentle palette transition without layout changes. */

                transition.From(stop.Color());
                transition.To(colors[i]);
                transition.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds{800}));
                transition.EnableDependentAnimation(true);
                Storyboard::SetTarget(transition, stop);
                Storyboard::SetTargetProperty(transition, L"Color");
                m_moodAnimation.Children().Append(transition);
            } else {

                stop.Color(colors[i]);
            }
        }

        if (animate)
            m_moodAnimation.Begin();
        m_appearanceKey = std::move(key);
    }


    /**********************************************************************************************/
    /** @fn         demo::Board& MainWindow::currentBoard()
     *  @brief      Returns the selected Board for modification
     *
     *  @return   (demo::Board&) selected Board
     */
    /**********************************************************************************************/
    demo::Board& MainWindow::currentBoard()
    {
        return selectedBoard(m_workspace);
    }


    /**********************************************************************************************/
    /** @fn         demo::Board const& MainWindow::currentBoard() const
     *  @brief      Returns the selected Board for reading
     *
     *  @return   (demo::Board const&) selected Board
     */
    /**********************************************************************************************/
    demo::Board const& MainWindow::currentBoard() const
    {
        return selectedBoard(m_workspace);
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::updateWeekTitle()
     *  @brief      Minute-timer refresh of week titles and the current day
     *  @details    Commits when a week-Board title changed or the local date rolled over, which
     *              also re-renders Today for the new weekday; errors stop the timer and report
     */
    /**********************************************************************************************/
    void MainWindow::updateWeekTitle()
    {
        try {

            SYSTEMTIME today{}; /* Current local calendar date used for scheduling or week titles */

            GetLocalTime(&today);

            auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

            if (demo::updateWeekBoardTitles(updated, today) || m_displayedDate != formatDate(today)) {

                commitWorkspace(std::move(updated));
            }

        } catch (hresult_error const& error) {

            m_sloganTimer.Stop();
            showError(std::wstring(error.message()));
        } catch (std::exception const& error) {

            m_sloganTimer.Stop();
            showError(std::wstring(to_hstring(error.what())));
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::commitWorkspace(demo::Workspace workspace, std::wstring activity, std::vector<std::wstring> activityBoards)
     *  @brief      Persists a modified workspace copy and refreshes the whole UI
     *  @details    Reapplies the week-Board invariants (Today Lists, current weekday, titles),
     *              prepends an optional Activity entry capped at 100, saves atomically, swaps the
     *              in-memory workspace, and rebuilds the menus and current view
     *
     *  @param    [in]  workspace   modified copy to persist
     *  @param    [in]  activity    optional Activity description for this change
     *
     *  @param    [in]  activityBoards  affected Board IDs; defaults to the draft selected Board
     *
     *  @post   the saved store and UI both reflect the new workspace; throws on save failure
     */
    /**********************************************************************************************/
    void MainWindow::commitWorkspace(demo::Workspace workspace, std::wstring activity, std::vector<std::wstring> activityBoards)
    {
        SYSTEMTIME today{}; /* Current local calendar date used for scheduling or week titles */

        GetLocalTime(&today);

        for (auto& board : workspace.boards) { /* Current board from workspace.boards; iteration preserves collection order */

            if (board.isWeekBoard) {

                demo::ensureTodayLists(board);
                demo::ensureCurrentDayList(board, today);
            }
        }

        demo::updateWeekBoardTitles(workspace, today);

        if (!activity.empty()) {

            if (activityBoards.empty()) {

                activityBoards.push_back(workspace.selectedBoardId);
            }

            demo::ActivityEntry entry{demo::createId(), localTimestamp(), std::move(activity)}; /* New scoped history record. */

            for (auto const& id : activityBoards) {

                if (id.empty() || std::find(entry.boardIds.begin(), entry.boardIds.end(), id) != entry.boardIds.end()) {

                    continue;
                }

                entry.boardIds.push_back(id);
                auto findTitle = [&id](demo::Workspace const& source) {

                    auto board = std::find_if(source.boards.begin(), source.boards.end(), [&id](auto const& value) {

                        return value.id == id;
                    }); /* Board names are snapshotted so historical context survives removal. */

                    return board == source.boards.end() ? std::wstring{} : board->title;
                };

                auto title = findTitle(workspace); /* Prefer the new name, or the previous name for a deleted Board. */

                if (title.empty()) {

                    title = findTitle(m_workspace);
                }

                if (!entry.boardContext.empty()) {

                    entry.boardContext += L" · ";
                }

                entry.boardContext += title.empty() ? L"Removed Board" : title;
            }

            workspace.activity.insert(workspace.activity.begin(), std::move(entry));

            if (workspace.activity.size() > 100) {

                workspace.activity.resize(100);
            }
        }

        demo::saveWorkspaceStore(m_workspacePath, workspace);
        m_renderedDayBoardId.clear(); /* Successful model edits require fresh Card controls. */
        m_workspace = std::move(workspace);
        updateBoardsMenu();
        updateWeekStartMenu();
        updateSlogan();
        showCurrentView();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::updateBoardsMenu()
     *  @brief      Rebuilds Board management commands and the separate Board switcher
     *  @details    The header switcher lists Boards and Create board; the Application menu keeps
     *              management commands and explicit selected-Board context, without a duplicate picker.
     *              Commands dismiss the sidebar; Delete requires another Board.
     */
    /**********************************************************************************************/
    void MainWindow::updateBoardsMenu()
    {
        auto items = BoardsMenu().Items(); /* Ordered checklist actions or UI rows owned by the current collection */

        items.Clear();

        if (!m_boardPickerFlyout) {

            m_boardPickerFlyout = MenuFlyout();
            m_boardPickerFlyout.Placement(Primitives::FlyoutPlacementMode::BottomEdgeAlignedLeft);
        }

        m_boardPickerFlyout.XamlRoot(Root().XamlRoot());

        auto pickerItems = m_boardPickerFlyout.Items(); /* Navigation menu item collection rebuilt for the workspace */

        pickerItems.Clear();

        // Section labels are informational; destination entries remain keyboard accessible.
        auto heading =
            [&pickerItems](hstring const& title) {                       /* Section title displayed above its related controls */

                                                   MenuFlyoutItem label; /* Wrapping display text or information-only menu heading */

                                                   label.Text(title);
                                                   label.IsEnabled(false);
                                                   pickerItems.Append(label);
            };

        const bool boardOpen = m_currentView != WorkspaceView::MyDay && m_currentView != WorkspaceView::Library; /* Active Board surface. */
        MenuFlyoutItem context; /* Management context is explicit even when Library or My day is showing. */

        context.Text(L"Selected board: " + currentBoard().title);
        context.IsEnabled(false);
        items.Append(context);
        items.Append(MenuFlyoutSeparator());

        for (bool weekly : {true, false}) {

            /* Whether the workspace contains Boards in this menu category */
            const bool hasBoards = std::any_of(m_workspace.boards.begin(), m_workspace.boards.end(), [weekly](auto const& board) {

                return board.isWeekBoard == weekly;
            });

            if (!hasBoards) {

                continue;
            }

            if (pickerItems.Size()) {

                pickerItems.Append(MenuFlyoutSeparator());
            }

            heading(weekly ? L"Weekly planning" : L"Your Boards");

            /* Current board from m_workspace.boards; iteration preserves collection order */
            for (auto const& board : m_workspace.boards) {

                if (board.isWeekBoard != weekly) {

                    continue;
                }

                RadioMenuFlyoutItem pickerItem; /* Selectable Board entry in the workspace picker */

                pickerItem.Text(board.isWeekBoard && board.followsCurrentWeek ? L"Current week · " + board.title : board.title);
                pickerItem.GroupName(L"BoardPicker");
                pickerItem.IsChecked(boardOpen && board.id == m_workspace.selectedBoardId);
                auto id = board.id; /* Stable identity retained across callbacks and model updates */

                pickerItem.Click([this, id](auto const& sender, RoutedEventArgs const& args) {

                    DesktopNavigation().IsPaneOpen(false);
                    selectBoard(id);

                    if ((m_currentView == WorkspaceView::Library || m_currentView == WorkspaceView::MyDay)
                        && m_workspace.selectedBoardId == id) {

                        Plans_Click(sender, args);
                    }

                });

                pickerItems.Append(pickerItem);
            }
        }

        pickerItems.Append(MenuFlyoutSeparator());
        MenuFlyoutItem create; /* Discoverable creation beside the Board switching choices. */

        create.Text(L"+ Create board...");
        create.Click([this](auto const&, RoutedEventArgs const&) {

            DesktopNavigation().IsPaneOpen(false);
            createBoard();
        });

        pickerItems.Append(create);

        MenuFlyoutItem newBoard; /* Retained new Board snapshot used by update Boards Menu */

        newBoard.Text(L"New board...");
        newBoard.Click([this](auto const&, RoutedEventArgs const&) {

            DesktopNavigation().IsPaneOpen(false);
            createBoard();
        });

        items.Append(newBoard);

        MenuFlyoutItem renameCurrent; /* Command for renaming the selected Board */

        renameCurrent.Text(L"Rename current board...");
        renameCurrent.Click([this](auto const&, RoutedEventArgs const&) {

            DesktopNavigation().IsPaneOpen(false);
            renameBoard();
        });

        items.Append(renameCurrent);
        items.Append(MenuFlyoutSeparator());

        MenuFlyoutItem deleteCurrent; /* Command for deleting the selected Board */

        deleteCurrent.Text(L"Delete current board...");
        deleteCurrent.IsEnabled(m_workspace.boards.size() > 1);
        deleteCurrent.Click([this](auto const&, RoutedEventArgs const&) {

            DesktopNavigation().IsPaneOpen(false);
            deleteBoard();
        });

        items.Append(deleteCurrent);
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::showBoardPicker()
     *  @brief      Shows the Board picker flyout at the header button
     *
     *  @pre    updateBoardsMenu() has created the flyout
     */
    /**********************************************************************************************/
    void MainWindow::showBoardPicker()
    {
        try {

            updateBoardsMenu();
            m_boardPickerFlyout.XamlRoot(Root().XamlRoot());
            m_boardPickerFlyout.ShowAt(BoardPickerButton());
        } catch (hresult_error const& error) {

            showError(std::wstring(error.message()));
        } catch (std::exception const& error) {

            showError(std::wstring(to_hstring(error.what())));
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::selectBoard(std::wstring const& id)
     *  @brief      Selects a Board and persists the selection
     *  @details    Switching Boards from a custom view returns navigation to Plans
     *
     *  @param    [in]  id  ID of the Board to select
     */
    /**********************************************************************************************/
    void MainWindow::selectBoard(std::wstring const& id)
    {
        if (m_currentView == WorkspaceView::MyDay) {

            dismissMyDay();
        }

        if (m_workspace.selectedBoardId == id) {

            return;
        }

        try {

            auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

            updated.selectedBoardId = id;
            commitWorkspace(std::move(updated));
        } catch (hresult_error const& error) {

            showError(std::wstring(error.message()));
        } catch (std::exception const& error) {

            showError(std::wstring(to_hstring(error.what())));
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::updateWeekStartMenu()
     *  @brief      Synchronizes the Settings week-start radio items with the saved preference
     */
    /**********************************************************************************************/
    void MainWindow::updateWeekStartMenu()
    {
        WeekStartsMonday().IsChecked(!m_workspace.weekStartsOnSunday);
        WeekStartsSunday().IsChecked(m_workspace.weekStartsOnSunday);
        AccountWeekStartsMonday().IsChecked(!m_workspace.weekStartsOnSunday);
        AccountWeekStartsSunday().IsChecked(m_workspace.weekStartsOnSunday);
        auto const& name = m_workspace.profileDisplayName; /* Display name or retained field text used by this component */
        bool hasName     = !name.empty();                  /* Whether the editor contains a nonempty trimmed title */
        /* Number of characters returned or required by the native operation */
        std::size_t length = hasName && name[0] >= 0xD800 && name[0] <= 0xDBFF && name.size() > 1 ? 2 : 1;

        UserAvatarIcon().FontFamily(Microsoft::UI::Xaml::Media::FontFamily(hasName ? L"Segoe UI" : L"Segoe MDL2 Assets"));
        UserAvatarIcon().Glyph(hasName ? name.substr(0, length) : L"\uE77B");
        ProfileMenuName().Text(m_workspace.profileDisplayName.empty() ? L"Local profile" : m_workspace.profileDisplayName);
        updateProfilePortrait();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::showTextPrompt(std::wstring title, std::wstring placeholder,
     *                                              std::wstring initialValue,
     *                                              std::function<void(std::wstring const&)> const& save)
     *  @brief      Shows a single-field naming dialog with validation
     *  @details    Save is the default button; blank names are rejected inline, and exceptions
     *              thrown by the save operation keep the dialog open with their message shown
     *
     *  @param    [in]  title         dialog title
     *  @param    [in]  placeholder   input placeholder text
     *  @param    [in]  initialValue  prefilled input value (for renames)
     *  @param    [in]  save          operation invoked with the trimmed name on Save
     */
    /**********************************************************************************************/
    void MainWindow::showTextPrompt(std::wstring title, std::wstring placeholder, std::wstring initialValue,
                                    std::function<void(std::wstring const&)> const& save)
    {
        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(title));
        dialog.PrimaryButtonText(L"Save");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Primary);

        TextBox input; /* Draft text field for input; persisted only after explicit Save */

        input.PlaceholderText(placeholder);
        input.Text(initialValue);
        input.MaxLength(120);

        TextBlock errorText; /* Inline failure message that leaves the editor draft available */

        errorText.Foreground(color(164, 52, 45));
        errorText.TextWrapping(TextWrapping::Wrap);
        errorText.Visibility(Visibility::Collapsed);

        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(8);
        content.Children().Append(input);
        content.Children().Append(errorText);
        dialog.Content(content);

        auto saveOperation = save; /* Save callback retained across asynchronous dialog completion */

        dialog.PrimaryButtonClick([input, errorText, saveOperation](ContentDialog const&, ContentDialogButtonClickEventArgs const& args) {

            auto value = trimmed(std::wstring(input.Text())); /* Current decoded value or display object being prepared for its caller */

            if (value.empty()) {

                errorText.Text(L"Enter a name before saving.");
                errorText.Visibility(Visibility::Visible);
                args.Cancel(true);

                return;
            }

            try {

                saveOperation(value);
            } catch (hresult_error const& error) {

                errorText.Text(error.message());
                errorText.Visibility(Visibility::Visible);
                args.Cancel(true);
            } catch (std::exception const& error) {

                errorText.Text(to_hstring(error.what()));
                errorText.Visibility(Visibility::Visible);
                args.Cancel(true);
            }

        });

        dialog.ShowAsync();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::showError(std::wstring const& message)
     *  @brief      Shows a Could-not-save-changes error dialog
     *
     *  @param    [in]  message     error text to display
     */
    /**********************************************************************************************/
    void MainWindow::showError(std::wstring const& message)
    {
        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Could not save changes"));
        dialog.Content(label(message));
        dialog.CloseButtonText(L"Close");
        dialog.ShowAsync();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::showCurrentView(bool reuseDayBoard)
     *  @brief      Renders the current navigation view for the selected Board
     *  @details    Switching Boards clears any custom view selection and returns to Plans; Today
     *              and Week fall back to Plans on non-week Boards; the displayed date is recorded
     *              so the minute timer can detect day changes
     */
    /**********************************************************************************************/
    void MainWindow::showCurrentView(bool reuseDayBoard)
    {
        cancelMyDayStartupDismissal();

        closeCardWorkspace();

        // My day always layers over today's current weekly Board, including on startup.
        if (m_currentView == WorkspaceView::MyDay && !currentBoard().followsCurrentWeek) {

            /* Matching weekly position in the current retained collection */
            auto weekly = std::find_if(m_workspace.boards.begin(), m_workspace.boards.end(), [](auto const& candidate) {

                return candidate.isWeekBoard && candidate.followsCurrentWeek;
            });

            if (weekly == m_workspace.boards.end()) {

                weekly = std::find_if(m_workspace.boards.begin(), m_workspace.boards.end(), [](auto const& candidate) {

                    return candidate.isWeekBoard;
                });

            }

            if (weekly != m_workspace.boards.end() && weekly->id != m_workspace.selectedBoardId) {

                auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

                updated.selectedBoardId = weekly->id;
                commitWorkspace(std::move(updated));

                return;
            }
        }

        if (m_currentView != WorkspaceView::MyDay) {

            hideMyDaySheet();
        }

        auto const& board = currentBoard(); /* Board record owning the current Lists */

        if (m_viewBoardId != board.id) {

            if (m_currentView == WorkspaceView::Custom || m_currentView == WorkspaceView::PlanLists) {

                m_currentView = WorkspaceView::Plans;
            }

            m_planListId.clear();

            m_customViewId.clear();
            m_boardFilter = {}; /* Board-specific temporary narrowing never leaks into a different Board. */
            m_viewBoardId = board.id;
        }

        if (!board.isWeekBoard && (m_currentView == WorkspaceView::Today || m_currentView == WorkspaceView::Week)) {

            m_currentView = WorkspaceView::Plans;
        }

        SYSTEMTIME today{}; /* Current local calendar date used for scheduling or week titles */

        GetLocalTime(&today);
        m_displayedDate          = formatDate(today);
        const std::wstring title = m_currentView == WorkspaceView::Library ? L"Library"
                                 : m_currentView == WorkspaceView::MyDay   ? L"My day"
                                                                         : board.title; /* Actual surface, separate from Board switching. */

        WorkspaceTitle().Text(title);
        auto annotation = title.rfind(L" (WW"); /* Only a trailing numeric week annotation receives emphasis. */

        if (board.isWeekBoard && title == board.title && annotation != std::wstring::npos && title.back() == L')') {

            auto digits = title.substr(annotation + 4, title.size() - annotation - 5); /* Work-week number without punctuation. */

            if (!digits.empty() && digits.size() <= 2
                && std::all_of(digits.begin(), digits.end(),
                               [](wchar_t digit) {

                                   return digit >= L'0' && digit <= L'9';
                               })
                && std::stoi(digits) >= 1 && std::stoi(digits) <= 53) {

                Documents::Run dates; /* Upright date range, retaining the existing title styling. */

                dates.Text(title.substr(0, annotation + 1));
                Documents::Run week; /* Italic annotation, including its parentheses. */

                week.Text(title.substr(annotation + 1));
                week.FontStyle(Windows::UI::Text::FontStyle::Italic);
                WorkspaceTitle().Inlines().Clear();
                WorkspaceTitle().Inlines().Append(dates);
                WorkspaceTitle().Inlines().Append(week);
            }
        }

        ToolTipService::SetToolTip(BoardPickerButton(), box_value(title + L"\nSwitch board or create a new board"));
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(BoardPickerButton(), title + L". Switch board");
        updateNotifications();
        updateViewNavigation();
        updateHeaderActions();

        bool libraryOpen = m_currentView == WorkspaceView::Library; /* Whether Library navigation shortcuts apply to the current view */

        LibraryHost().Visibility(libraryOpen ? Visibility::Visible : Visibility::Collapsed);
        BoardScroll().Visibility(libraryOpen ? Visibility::Collapsed : Visibility::Visible);

        switch (m_currentView) {

        case WorkspaceView::MyDay:
            if (m_renderedDayBoardId != board.id || m_renderedDayDate != m_displayedDate) {

                m_currentView = board.isWeekBoard ? WorkspaceView::Today : WorkspaceView::PlanLists;
                showBoard();
                m_currentView = WorkspaceView::MyDay;
            }

            showMyDayView();
            break;
        case WorkspaceView::Today:
            if (!reuseDayBoard || m_renderedDayBoardId != board.id || m_renderedDayDate != m_displayedDate)
                showBoard();
            break;
        case WorkspaceView::Week:
            showBoard();
            break;
        case WorkspaceView::Plans:
        case WorkspaceView::PlanLists:
        case WorkspaceView::Custom:
            showBoard();
            break;
        case WorkspaceView::Activity:
            showActivityView();
            break;
        case WorkspaceView::Library:
            showLibraryView();
            break;
        }
    }


    /** @fn         bool MainWindow::hasModalEditor()
     *  @brief      Keeps global navigation shortcuts from interrupting modal editors
     */
    bool MainWindow::hasModalEditor()
    {
        /* Open XAML popups inspected before allowing global navigation */
        auto popups = VisualTreeHelper::GetOpenPopupsForXamlRoot(Root().XamlRoot());
        std::vector<DependencyObject> pending; /* Visual-tree nodes or retained mutations still awaiting inspection */

        for (auto const& popup : popups) { /* Current popup from popups; iteration preserves collection order */

            if (popup.Child()) {

                pending.push_back(popup.Child());
            }
        }

        while (!pending.empty()) {

            auto element = pending.back(); /* Current visual-tree node inspected for a modal editor */

            pending.pop_back();

            if (element.try_as<ContentDialog>()) {

                return true;
            }

            /* Traversal index child; loop continues while child < VisualTreeHelper::GetChildrenCount(element) */
            for (int child = 0; child < VisualTreeHelper::GetChildrenCount(element); ++child) {

                pending.push_back(VisualTreeHelper::GetChild(element, child));
            }
        }

        return false;
    }


    /**********************************************************************************************/
    /** @fn         bool MainWindow::tryOpenMyDayShortcut()
     *  @brief      Opens My day from an idle Day view without taking Space from interactive controls
     *  @return     True only when the idle-view shortcut opened the panel
     */
    /**********************************************************************************************/
    bool MainWindow::tryOpenMyDayShortcut()
    {
        if (m_workspace.boards.empty() || m_currentView != WorkspaceView::Today || !currentBoard().isWeekBoard
            || CardOverlay().Visibility() == Visibility::Visible
            || VisualTreeHelper::GetOpenPopupsForXamlRoot(Root().XamlRoot()).Size() != 0) {

            return false;
        }

        /* Current keyboard target; text editors, Cards, and other actionable controls retain Space. */
        auto focused = Input::FocusManager::GetFocusedElement(Root().XamlRoot());
        /* Day navigation may retain pointer focus after startup dismissal or mouse selection. */
        const bool idleDayTab           = focused == TodayView() && TodayView().FocusState() != FocusState::Keyboard;
        const bool idleTodayDestination = focused == TodayNavigation() && TodayNavigation().FocusState() != FocusState::Keyboard;

        if (focused && focused != Root() && focused != BoardScroll() && !idleDayTab && !idleTodayDestination) {

            return false;
        }

        m_currentView = WorkspaceView::MyDay;
        showCurrentView();

        return true;
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::animateBoardTitle(double offset, int durationMs)
     *  @brief      Eases the title and chevron without moving the Button's clickable bounds.
     *  @details    Continues from the current animated offset when interrupted. Windows reduced
     *              animation mode suppresses motion entirely while retaining color feedback.
     *  @param      offset      Vertical content offset in device-independent pixels.
     *  @param      durationMs  Transition duration; 150 ms for hover/return and 80 ms for press.
     */
    /**********************************************************************************************/
    void MainWindow::animateBoardTitle(double offset, int durationMs)
    {
        const auto from = BoardTitleTranslation().Y(); /* Current visible position before stopping the old clock. */

        if (m_boardTitleAnimation) {

            m_boardTitleAnimation.Stop();
        }

        if (!Windows::UI::ViewManagement::UISettings().AnimationsEnabled()) {

            BoardTitleTranslation().Y(0);

            return;
        }

        BoardTitleTranslation().Y(from);
        using namespace Microsoft::UI::Xaml::Media::Animation;
        m_boardTitleAnimation = Storyboard();
        DoubleAnimation motion; /* Render translation only; layout, font metrics, and hit testing stay stable. */

        motion.From(from);
        motion.To(offset);
        motion.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds{durationMs}));
        motion.EnableDependentAnimation(true);
        CubicEase ease; /* Quiet easing without bounce or overshoot. */

        ease.EasingMode(EasingMode::EaseOut);
        motion.EasingFunction(ease);
        Storyboard::SetTarget(motion, BoardTitleTranslation());
        Storyboard::SetTargetProperty(motion, L"Y");
        m_boardTitleAnimation.Children().Append(motion);
        m_boardTitleAnimation.Begin();
    }


    /** @fn         bool MainWindow::tryToggleNavigationShortcut()
     *  @brief      Toggles the sidebar for Ctrl+Space regardless of focused view control
     */
    bool MainWindow::tryToggleNavigationShortcut()
    {
        if (hasModalEditor() || CardOverlay().Visibility() == Visibility::Visible) {

            return false;
        }

        DesktopNavigation().IsPaneOpen(!DesktopNavigation().IsPaneOpen());

        return true;
    }


    /**********************************************************************************************/
    /** @fn         bool MainWindow::tryNavigateViewShortcut(int index)
     *  @brief      Routes navigation independently of focus while protecting modal editors
     *
     *  @param      index  Position in the currently displayed or serialized collection
     */
    /**********************************************************************************************/
    bool MainWindow::tryNavigateViewShortcut(int index)
    {
        if (m_workspace.boards.empty() || CardOverlay().Visibility() == Visibility::Visible) {

            return false;
        }

        /* Open XAML popups inspected before allowing global navigation */
        auto popups = VisualTreeHelper::GetOpenPopupsForXamlRoot(Root().XamlRoot());

        if (hasModalEditor()) {

            return false;
        }

        if (!navigateViewShortcut(index)) {

            return false;
        }

        // Navigation dismisses transient menus and notifications, preserving the new view's focus.
        for (auto const& popup : popups) { /* Current popup from popups; iteration preserves collection order */

            if (popup.IsOpen()) {

                popup.IsOpen(false);
            }
        }

        return true;
    }


    /**********************************************************************************************/
    /** @fn         bool MainWindow::navigateViewShortcut(int index)
     *  @brief      Opens the indexed visible Library or Planning destination for Ctrl+1 through Ctrl+9
     *  @return     True when a destination exists and the shortcut was handled
     *
     *  @param      index  Position in the currently displayed or serialized collection
     */
    /**********************************************************************************************/
    bool MainWindow::navigateViewShortcut(int index)
    {
        if (index < 0 || index >= 9) {

            return false;
        }

        // Match mouse-selection focus for chords; ordinary Tab navigation retains keyboard focus visuals.
        RoutedEventArgs args; /* Routed event arguments for programmatic navigation */

        if (DesktopNavigation().IsPaneOpen()) {

            // An open sidebar owns the numeric shortcuts; do not fall through to its content.
            if (index >= 4) {

                return false;
            }

            if (index == 0) {

                MyDay_Click(MyDayNavigation(), args);
                MyDayNavigation().Focus(FocusState::Pointer);
            } else if (index == 1) {

                openWeeklyPlanning(false);
                TodayNavigation().Focus(FocusState::Pointer);
            } else if (index == 2) {

                Plans_Click(PlansView(), args);
                PlanningNavigation().Focus(FocusState::Pointer);
            } else {

                openLibrary();
                LibraryNavigation().Focus(FocusState::Pointer);
            }

            return true;
        }

        if (m_currentView == WorkspaceView::Library) {

            /* Library categories in Ctrl+number navigation order */
            std::vector<Primitives::ToggleButton> tabs{LibraryContentTab(), LibraryTemplatesTab(), LibraryExamplesTab(), LibraryDataTab()};

            if (index >= static_cast<int>(tabs.size())) {

                return false;
            }

            LibrarySection_Click(tabs[index], args);
            tabs[index].Focus(FocusState::Pointer);

            return true;
        }

        const bool weekly = currentBoard().isWeekBoard; /* Whether the selected Board supports weekly planning tabs */

        if (weekly && index < 2) {

            if (index == 0) {

                Today_Click(TodayView(), args);
                TodayView().Focus(FocusState::Pointer);
            } else {

                Week_Click(WeekView(), args);
                WeekView().Focus(FocusState::Pointer);
            }

            return true;
        }

        const int boardIndex = index - (weekly ? 2 : 0); /* Visible Planning destination index after accounting for the weekday tabs */

        if (boardIndex == 0) {

            Plans_Click(PlansView(), args);
            PlansView().Focus(FocusState::Pointer);
        } else if (boardIndex == 1) {

            Activity_Click(ActivityView(), args);
            ActivityView().Focus(FocusState::Pointer);
        } else {

            const int customIndex = boardIndex - 2;       /* Index of the selected custom view after built-in Planning destinations */
            auto const& views     = currentBoard().views; /* Saved custom views belonging to the selected Board */

            if (customIndex >= static_cast<int>(views.size())) {

                return false;
            }

            m_customViewId = views[customIndex].id;
            m_currentView  = WorkspaceView::Custom;
            showCurrentView();
            CustomViewButtons().Children().GetAt(customIndex).as<Control>().Focus(FocusState::Pointer);
        }

        return true;
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::updateViewNavigation()
     *  @brief      Updates the desktop navigation and Planning context bar for the selected Board
     *  @details    Week Boards offer Day, Week, Boards, and Activity. Other Boards offer Boards,
     *              Activity, and custom views. My day and Library use their own navigation.
     */
    /**********************************************************************************************/
    void MainWindow::updateViewNavigation()
    {
        auto const& board  = currentBoard();                          /* Board record owning the current Lists */
        const bool home    = m_currentView == WorkspaceView::MyDay;   /* My day menu entry or active-view predicate */
        const bool library = m_currentView == WorkspaceView::Library; /* Library menu entry or active-view predicate */

        PlanningContext().Visibility(library ? Visibility::Collapsed : Visibility::Visible);
        DesktopNavigation().SelectedItem(home                                    ? MyDayNavigation()
                                         : library                               ? LibraryNavigation()
                                         : m_currentView == WorkspaceView::Today ? TodayNavigation()
                                                                                 : PlanningNavigation());
        TodayView().Visibility(board.isWeekBoard ? Visibility::Visible : Visibility::Collapsed);
        WeekView().Visibility(board.isWeekBoard ? Visibility::Visible : Visibility::Collapsed);
        AddViewButton().Visibility(board.isWeekBoard ? Visibility::Collapsed : Visibility::Visible);
        ViewNavigationContainer().HorizontalAlignment(HorizontalAlignment::Left);
        ViewNavigationContainer().Margin(Thickness{24, 0, 24, 0});

        ToolTipService::SetToolTip(TodayView(), box_value(L"Day (Ctrl+1)"));
        ToolTipService::SetToolTip(WeekView(), box_value(L"Week (Ctrl+2)"));
        ToolTipService::SetToolTip(PlansView(), box_value(board.isWeekBoard ? L"Boards (Ctrl+3)" : L"Boards (Ctrl+1)"));
        ToolTipService::SetToolTip(ActivityView(), box_value(board.isWeekBoard ? L"Activity (Ctrl+4)" : L"Activity (Ctrl+2)"));

        auto buttons = CustomViewButtons().Children(); /* Rendered custom-view tab controls */

        buttons.Clear();

        for (auto const& view : board.views) { /* Current view from board.views; iteration preserves collection order */

            Primitives::ToggleButton button; /* Action control returned to the caller */

            button.Content(box_value(view.title));
            /* One-based shortcut position after the built-in planning tabs */
            const auto shortcutNumber = buttons.Size() + (board.isWeekBoard ? 5 : 3);

            if (shortcutNumber <= 9) {

                ToolTipService::SetToolTip(button, box_value(view.title + L" (Ctrl+" + std::to_wstring(shortcutNumber) + L")"));
            }

            button.Background(color(255, 253, 249));
            button.BorderThickness(Thickness{0});
            button.Padding(Thickness{14, 7, 14, 7});
            button.IsChecked(m_currentView == WorkspaceView::Custom && m_customViewId == view.id);

            auto const id = view.id; /* Stable identity retained across callbacks and model updates */

            button.Click([this, id](auto const&, RoutedEventArgs const&) {

                m_customViewId = id;
                m_currentView  = WorkspaceView::Custom;
                showCurrentView();
            });

            buttons.Append(button);
        }

        TodayView().IsChecked(m_currentView == WorkspaceView::Today || m_currentView == WorkspaceView::MyDay);
        WeekView().IsChecked(m_currentView == WorkspaceView::Week);
        PlansView().IsChecked(m_currentView == WorkspaceView::Plans || m_currentView == WorkspaceView::PlanLists);
        ActivityView().IsChecked(m_currentView == WorkspaceView::Activity);
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::updateAddViewButton()
     *  @brief      Reveals the Add view caption while hovered, keyboard-focused, or in use
     */
    /**********************************************************************************************/
    void MainWindow::updateAddViewButton()
    {
        /* Whether hover, focus, or an open editor reveals Add view */
        bool expanded = m_addViewHovered || m_addViewDialogOpen || AddViewButton().FocusState() == FocusState::Keyboard;

        AddViewLabel().Measure(Windows::Foundation::Size{1000, 1000});
        /* Output image width or revealed label width, in the current layout units */
        double targetWidth    = expanded ? AddViewLabel().DesiredSize().Width : 0;
        double width          = AddViewLabelViewport().Width(); /* Source image width in pixels */
        double opacity        = AddViewLabel().Opacity();       /* Current label opacity used as the animation starting value */
        double surfaceOpacity = AddViewSurface().Opacity();     /* Current Add view surface opacity before the transition */
        double offset         = AddViewLabelTranslation().X();  /* Current panel translation retained when interrupting its animation */

        if (m_addViewAnimation) {

            m_addViewAnimation.Stop();
        }

        AddViewLabelViewport().Width(targetWidth);
        AddViewLabel().Opacity(expanded ? 1 : 0);
        AddViewSurface().Opacity(expanded ? 1 : 0);
        AddViewLabelTranslation().X(expanded ? 0 : -8);

        if (!Windows::UI::ViewManagement::UISettings().AnimationsEnabled()) {

            return;
        }

        using namespace Microsoft::UI::Xaml::Media::Animation;
        m_addViewAnimation = Storyboard();
        /* Constructs a property transition for the Add view control */
        auto animate = [this](DependencyObject const& target, hstring const& property, double from, double to) {

            DoubleAnimation animation; /* Property animation added to the current storyboard */

            animation.From(from);
            animation.To(to);
            animation.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds{180}));
            animation.EnableDependentAnimation(true);
            CubicEase ease; /* Easing curve applied to the current UI transition */

            ease.EasingMode(EasingMode::EaseOut);
            animation.EasingFunction(ease);
            Storyboard::SetTarget(animation, target);
            Storyboard::SetTargetProperty(animation, property);
            m_addViewAnimation.Children().Append(animation);
        };

        animate(AddViewLabelViewport(), L"Width", width, targetWidth);
        animate(AddViewLabel(), L"Opacity", opacity, expanded ? 1 : 0);
        animate(AddViewSurface(), L"Opacity", surfaceOpacity, expanded ? 1 : 0);
        animate(AddViewLabelTranslation(), L"X", offset, expanded ? 0 : -8);
        m_addViewAnimation.Begin();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::AddView_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Shows the Add-a-Board-view dialog and creates the validated view
     *  @details    Offers a checkbox per existing List in displayed List order; validation errors
     *              from demo::createBoardView keep the dialog open, and success navigates straight
     *              to the new custom view with an Activity entry recorded
     */
    /**********************************************************************************************/
    void MainWindow::AddView_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        auto const& board = currentBoard(); /* Board record owning the current Lists */

        if (board.isWeekBoard) {

            showError(L"Custom views are available on non-week Boards.");

            return;
        }

        if (board.lists.empty()) {

            showError(L"Add a List in Plans before creating a view.");

            return;
        }

        auto const boardId = board.id; /* Stable identity of the owning or destination Board */
        ContentDialog dialog;          /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Add a Board view"));
        dialog.PrimaryButtonText(L"Create");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Primary);

        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(12);

        TextBox name; /* Display name or retained field text used by this component */

        name.PlaceholderText(L"View name");
        name.MaxLength(120);
        content.Children().Append(name);
        content.Children().Append(label(L"Select Lists to show. Cards stay in their original Lists "
                                        L"and share updates with Plans.",
                                        13));

        StackPanel choices; /* Display surface grouping choices in Add View Click */

        choices.Spacing(4);
        std::vector<std::pair<std::wstring, CheckBox>> selectedLists; /* List identities paired with their editor selection checkboxes */

        for (auto const& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

            CheckBox choice; /* Current destination or archived-Card selection control */

            choice.Content(box_value(list.title));
            choices.Children().Append(choice);
            selectedLists.emplace_back(list.id, choice);
        }

        ScrollViewer scroll; /* Scrollable container for content that can exceed the viewport */

        scroll.MaxHeight(260);
        scroll.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
        scroll.Content(choices);
        content.Children().Append(scroll);

        auto errorText = label(L""); /* Inline failure message that leaves the editor draft available */

        errorText.Foreground(color(164, 52, 45));
        errorText.Visibility(Visibility::Collapsed);
        content.Children().Append(errorText);
        dialog.Content(content);
        dialog.PrimaryButtonClick(
            [this, boardId, name, selectedLists, errorText](ContentDialog const&, ContentDialogButtonClickEventArgs const& args) {

                try {

                    std::vector<std::wstring> listIds; /* Stable List identities used by the current view or decode operation */

                    /* Paired values [id, choice] from selectedLists; retained together while applying the selection */
                    for (auto const& [id, choice] : selectedLists) {

                        if (choice.IsChecked().Value()) {

                            listIds.push_back(id);
                        }
                    }

                    auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

                    auto& board = boardById(updated, boardId); /* Board record owning the current Lists */

                    /* Custom view definition or associated navigation control */
                    auto view = demo::createBoardView(board, trimmed(std::wstring(name.Text())), std::move(listIds));

                    auto const title = view.title; /* Display title supplied to the current UI or record */
                    auto const id    = view.id;    /* Stable identity retained across callbacks and model updates */

                    board.views.push_back(std::move(view));
                    commitWorkspace(std::move(updated), L"Created Board view: " + title);
                    m_customViewId = id;
                    m_currentView  = WorkspaceView::Custom;
                    showCurrentView();
                } catch (hresult_error const& error) {

                    errorText.Text(error.message());
                    errorText.Visibility(Visibility::Visible);
                    args.Cancel(true);
                } catch (std::exception const& error) {

                    errorText.Text(to_hstring(error.what()));
                    errorText.Visibility(Visibility::Visible);
                    args.Cancel(true);
                }

            });

        dialog.Opened([this](auto const&, auto const&) {

            m_addViewDialogOpen = true;
            updateAddViewButton();
        });

        dialog.Closed([this](auto const&, auto const&) {

            m_addViewDialogOpen = false;
            m_addViewHovered    = false;
            updateAddViewButton();
        });

        dialog.ShowAsync();
    }


    /**********************************************************************************************/
    /** @fn         Button directoryEntry(std::wstring const&, std::wstring const&)
     *  @brief      Builds a navigation row with a title and optional location or count
     *
     *  @param      title  Display title supplied to the current UI or record
     *  @param      subtitle  Owning Board and List names for the displayed activity
     */
    /**********************************************************************************************/
    static Button directoryEntry(std::wstring const& title, std::wstring const& subtitle = {})
    {
        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(3);
        content.Children().Append(heading(title, 15));

        if (!subtitle.empty()) {

            auto detail = label(subtitle, 12); /* Secondary text describing the selected record */

            detail.Foreground(color(103, 116, 108));
            content.Children().Append(detail);
        }

        Button entry; /* Record or display row currently being added to its ordered collection */

        entry.HorizontalAlignment(HorizontalAlignment::Stretch);
        entry.HorizontalContentAlignment(HorizontalAlignment::Left);
        entry.Padding(Thickness{14, 9, 14, 9});
        entry.Background(color(255, 253, 249));
        entry.BorderBrush(color(222, 227, 221));
        entry.BorderThickness(Thickness{1, 1, 1, 1});
        entry.CornerRadius(CornerRadius{8, 8, 8, 8});
        entry.Content(content);

        return entry;
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::updateNotifications()
     *  @brief      Refreshes workspace-wide local date reminders and the bell count
     *  @details    Each Card appears once, with overdue and due-today reminders taking priority.
     */
    /**********************************************************************************************/
    void MainWindow::updateNotifications()
    {
        SYSTEMTIME now{}; /* Local calendar fields used for now */

        GetLocalTime(&now);
        auto today   = formatDate(now);    /* Current local calendar date used for scheduling or week titles */
        auto horizon = dateOffset(now, 7); /* Last eligible date boundary for the upcoming-activity filter */


        /********************************************************************************************/
        /** @struct        Reminder
         *  @brief      Retains one prioritized, date-based Card notification
         */
        /********************************************************************************************/
        struct Reminder
        {
            int group;         /* Notification category used for grouping and ordering reminders */
            std::wstring date, /* Reminder calendar date */
                title,         /* Reminder Card title */
                context,       /* Owning Board and List display names */
                boardId,       /* Owning Board identity */
                listId,        /* Owning List identity */
                cardId;        /* Card identity */
        };


        std::vector<Reminder> reminders; /* Local date-based Card reminders collected for display */

        for (auto const& board : m_workspace.boards) { /* Current board from m_workspace.boards; iteration preserves collection order */

            for (auto const& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

                for (auto const& card : list.cards) { /* Current card from list.cards; iteration preserves collection order */

                    if (card.completed) {

                        continue;
                    }

                    auto due         = card.due.substr(0, 10);         /* Editor or retained value for the activity due date */
                    auto start       = card.start.substr(0, 10);       /* Editor or retained value for the activity start date */
                    const bool dated = demo::isValidCalendarDate(due); /* Whether the due value contains a usable calendar date */
                    int group        = -1;                             /* Notification category used for grouping and ordering reminders */
                    std::wstring date;                                 /* Calendar value or stored date document being inspected */

                    if (dated && due < today) {

                        group = 0;
                        date  = due;
                    } else if (dated && due == today) {

                        group = 1;
                        date  = due;
                    } else if (demo::isValidCalendarDate(start) && start == today) {

                        group = 2;
                        date  = start;
                    } else if (dated && due > today && due <= horizon) {

                        group = 3;
                        date  = due;
                    }

                    if (group >= 0) {

                        reminders.push_back({group, date, card.title, board.title + L" / " + list.title, board.id, list.id, card.id});
                    }
                }
            }
        }

        std::stable_sort(reminders.begin(), reminders.end(), [](auto const& a, auto const& b) {

            return a.group != b.group ? a.group < b.group : a.date < b.date;
        });

        auto entries = NotificationEntries().Children(); /* Ordered records or child controls to display in this section */

        entries.Clear();
        NotificationBadge().Visibility(reminders.empty() ? Visibility::Collapsed : Visibility::Visible);
        NotificationCount().Text(reminders.size() > 99 ? L"99+" : std::to_wstring(reminders.size()));
        /* Accessible notification count description */
        auto description = L"Notifications: " + std::to_wstring(reminders.size()) + L" local reminders";

        Automation::AutomationProperties::SetName(NotificationsButton(), description);
        ToolTipService::SetToolTip(NotificationsButton(), box_value(description));

        if (reminders.empty()) {

            entries.Append(label(L"You're all caught up on dated reminders.", 14));
            entries.Append(label(L"Set a Card's start or due date to see reminders here.", 14));

            return;
        }

        /* Display headings indexed by the selected metadata field */
        const std::wstring titles[]{L"Overdue", L"Due today", L"Starting today", L"Due in the next seven days"};
        int previous = -1; /* Previous identity or category retained to detect a change */

        for (auto const& reminder : reminders) { /* Current reminder from reminders; iteration preserves collection order */

            if (reminder.group != previous) {

                entries.Append(heading(titles[reminder.group], 15));
                previous = reminder.group;
            }

            /* Single displayed result, action, or activity entry */
            auto row = directoryEntry(reminder.title, reminder.date + L" · " + reminder.context);

            row.Click([this, boardId = reminder.boardId, listId = reminder.listId, cardId = reminder.cardId](auto const&,
                                                                                                             RoutedEventArgs const&) {

                NotificationsFlyout().Hide();
                showCard(boardId, listId, cardId);
            });

            entries.Append(row);
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::prepareDirectoryView()
     *  @brief      Switches the shared Board area to vertical browsing and clears column caches
     */
    /**********************************************************************************************/
    void MainWindow::prepareDirectoryView()
    {
        m_renderedDayBoardId.clear(); /* Activity replaces the column presentation. */
        BoardColumns().Children().Clear();
        m_cardLists.clear();
        m_cardItems.clear();
        m_emptyLabels.clear();
        m_cardCounts.clear();
        m_columns.clear();
        m_visibleColumnIndices.clear();
        BoardColumns().Orientation(Orientation::Vertical);
        BoardScroll().AllowDrop(false);
        BoardScroll().HorizontalScrollMode(ScrollMode::Disabled);
        BoardScroll().HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
        BoardScroll().VerticalScrollMode(ScrollMode::Enabled);
        BoardScroll().VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::showActivityView()
     *  @brief      Shows a scoped timeline of changes with retained Board context.
     */
    /**********************************************************************************************/
    void MainWindow::showActivityView()
    {
        prepareDirectoryView();
        StackPanel timeline; /* Readable newest-first change history for the chosen scope. */

        timeline.MaxWidth(960);
        timeline.Spacing(12);
        BoardColumns().Children().Append(timeline);
        timeline.Children().Append(heading(L"Activity", 24));
        timeline.Children().Append(label(L"Review what changed in your plans.", 14));
        ComboBox scope; /* Explicit distinction between the selected Board and workspace-wide history. */

        scope.Header(box_value(L"Scope"));
        scope.Items().Append(box_value(L"This board"));
        scope.Items().Append(box_value(L"All boards"));
        scope.SelectedIndex(m_activityAllBoards ? 1 : 0);
        timeline.Children().Append(scope);
        StackPanel results; /* Rebuilt when scope changes, without changing the selected Board. */

        results.Spacing(10);
        timeline.Children().Append(results);
        auto render = [this, weakResults = make_weak(results)] {

            auto panel = weakResults.get(); /* Avoid retaining a detached timeline through its event handler. */

            if (!panel) {

                return;
            }

            auto rows = panel.Children(); /* Ordered day headings and event rows. */

            rows.Clear();
            rows.Append(heading(m_activityAllBoards ? L"All boards" : L"Changes in " + currentBoard().title, 18));

            if (m_activityCategory)
                rows.Append(label(L"A change-type filter is active. Use Filter to adjust or clear it.", 13));
            const bool legacy = std::any_of(m_workspace.activity.begin(), m_workspace.activity.end(), [](auto const& entry) {

                return entry.boardIds.empty();
            }); /* Older records cannot be attributed to a Board reliably. */

            if (legacy && !m_activityAllBoards) {

                rows.Append(label(L"Earlier history without a recorded board is available in All boards.", 13));
            }

            std::wstring previousDay; /* Day separator for adjacent events in retained newest-first order. */
            std::size_t count = 0;    /* Number of changes visible in the requested scope. */

            for (auto const& entry : m_workspace.activity) {

                if (m_activityCategory && demo::ui::activityCategory(entry.description) != m_activityCategory)
                    continue;

                if (!m_activityAllBoards
                    && std::find(entry.boardIds.begin(), entry.boardIds.end(), m_workspace.selectedBoardId) == entry.boardIds.end()) {

                    continue;
                }

                const auto day = entry.timestamp.substr(0, 10); /* Existing local date, displayed without inventing a timezone. */

                if (day != previousDay) {

                    rows.Append(heading(day, 16));
                    previousDay = day;
                }

                StackPanel content; /* One change with its action, time, and historical Board context. */

                content.Spacing(4);
                content.Children().Append(heading(entry.description, 15));
                content.Children().Append(label(entry.timestamp, 12));
                content.Children().Append(label(entry.boardIds.empty()       ? L"Earlier activity · board not recorded"
                                                : entry.boardContext.empty() ? L"Recorded Board context unavailable"
                                                                             : entry.boardContext,
                                                12));
                Border row; /* Quiet timeline card rather than an unrelated Card-search result. */

                row.Background(color(255, 253, 249));
                row.CornerRadius(CornerRadius{8, 8, 8, 8});
                row.Padding(Thickness{16, 12, 16, 12});
                row.Child(content);
                rows.Append(row);
                ++count;
            }

            if (!count) {

                rows.Append(label(m_activityCategory ? L"No recorded changes match this filter."
                                  : m_activityAllBoards
                                      ? L"Your changes will appear here as you organize your plans."
                                      : L"No recorded changes for this board yet. Changes you make here will appear in this timeline.",
                                  14));
            }

        };

        scope.SelectionChanged([this, render](auto const& sender, SelectionChangedEventArgs const&) {

            m_activityAllBoards = sender.template as<ComboBox>().SelectedIndex() == 1;
            updateHeaderActions();
            render();
        });

        render();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::toggleBookmark(std::wstring const&, std::wstring const&, std::wstring const&)
     *  @brief      Saves a Card's bookmark through the normal workspace transaction
     *
     *  @param      boardId  Stable identity of the owning or destination Board
     *  @param      listId  Stable identity of the List containing the selected Card
     *  @param      cardId  Stable identity of the Card being viewed or changed
     */
    /**********************************************************************************************/
    void MainWindow::toggleBookmark(std::wstring const& boardId, std::wstring const& listId, std::wstring const& cardId)
    {
        try {

            auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */
            /* Card record being inspected or updated in this operation */
            auto& card = workspaceCard(updated, boardId, listId, cardId);

            card.bookmarked = !card.bookmarked;
            commitWorkspace(std::move(updated));
        } catch (hresult_error const& error) {

            showError(std::wstring(error.message()));
        } catch (std::exception const& error) {

            showError(std::wstring(to_hstring(error.what())));
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::createBoard()
     *  @brief      Prompts for a name and opens a new Board in its Kanban view
     *  @details    Creation works from Library and My day; failed saves restore the previous view.
     */
    /**********************************************************************************************/
    void MainWindow::createBoard()
    {
        showTextPrompt(L"Create a Board", L"Board name", L"", [this](std::wstring const& title) {

            auto updated = m_workspace;              /* Independent workspace draft; persisted before replacing live state */
            auto board   = demo::createBoard(title); /* Board record owning the current Lists */

            updated.selectedBoardId = board.id;
            updated.boards.push_back(std::move(board));
            const auto previousView = m_currentView; /* Restore navigation if saving the new Board fails. */

            m_currentView = WorkspaceView::Plans;

            try {

                commitWorkspace(std::move(updated), L"Created Board: " + title);
            } catch (...) {

                m_currentView = previousView;

                throw;
            }

        });

    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::renameBoard()
     *  @brief      Prompts to rename the selected Board
     *  @details    Renaming a week Board opts it out of automatic week titles while retaining its
     *              week-Board identity
     */
    /**********************************************************************************************/
    void MainWindow::renameBoard()
    {
        auto const id = m_workspace.selectedBoardId; /* Stable identity retained across callbacks and model updates */

        showTextPrompt(L"Rename Board", L"Board name", currentBoard().title, [this, id](std::wstring const& title) {

            auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */
            /* Matching found position in the current retained collection */
            auto found = std::find_if(updated.boards.begin(), updated.boards.end(), [&id](auto const& board) {

                return board.id == id;
            });

            if (found == updated.boards.end()) {

                throw std::logic_error("The Board could not be found.");
            }

            found->title              = title;
            found->followsCurrentWeek = false;
            commitWorkspace(std::move(updated), L"Renamed Board: " + title);
        });

    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::deleteBoard()
     *  @brief      Confirms and deletes the selected Board with its Lists, Cards, and Notes
     *  @details    Cancel is the default button; the last Board cannot be deleted, the deletion is
     *              recorded in Activity, and selection moves to the first surviving Board
     */
    /**********************************************************************************************/
    void MainWindow::deleteBoard()
    {
        if (m_workspace.boards.size() <= 1) {

            showError(L"Keep at least one Board in the workspace.");

            return;
        }

        auto const id = m_workspace.selectedBoardId; /* Stable identity retained across callbacks and model updates */
        ContentDialog dialog;                        /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Delete Board?"));
        dialog.PrimaryButtonText(L"Delete");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Close);

        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(12);
        content.Children().Append(
            label(L"Delete \"" + currentBoard().title + L"\" and all of its Lists, Cards, and Notes? This cannot be undone."));

        auto errorText = label(L""); /* Inline failure message that leaves the editor draft available */

        errorText.Foreground(color(164, 52, 45));
        errorText.Visibility(Visibility::Collapsed);
        content.Children().Append(errorText);
        dialog.Content(content);
        dialog.PrimaryButtonClick([this, id, errorText](ContentDialog const&, ContentDialogButtonClickEventArgs const& args) {

            try {

                auto updated = m_workspace;                    /* Independent workspace draft; persisted before replacing live state */
                auto title   = demo::deleteBoard(updated, id); /* Display title supplied to the current UI or record */

                commitWorkspace(std::move(updated), L"Deleted Board: " + title, {id});
            } catch (hresult_error const& error) {

                errorText.Text(error.message());
                errorText.Visibility(Visibility::Visible);
                args.Cancel(true);
            } catch (std::exception const& error) {

                errorText.Text(to_hstring(error.what()));
                errorText.Visibility(Visibility::Visible);
                args.Cancel(true);
            }

        });

        dialog.ShowAsync();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::createList()
     *  @brief      Prompts for a name and appends a new List to the selected Board
     */
    /**********************************************************************************************/
    void MainWindow::createList()
    {
        showTextPrompt(L"Add a List", L"List name", L"", [this](std::wstring const& title) {

            auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

            auto& board = selectedBoard(updated);  /* Board owning the new List and any active saved view. */
            auto list   = demo::createList(title); /* New List identity shared by the Board and its view selection. */

            if (m_currentView == WorkspaceView::Custom) {

                auto view = std::find_if(board.views.begin(), board.views.end(), [this](auto const& item) {

                    return item.id == m_customViewId;
                }); /* Active saved selection receives the new List at its end. */

                if (view == board.views.end()) {

                    throw std::runtime_error("The selected view is no longer available.");
                }

                view->listIds.push_back(list.id);
            }

            board.lists.push_back(std::move(list));
            commitWorkspace(std::move(updated), L"Added List: " + title);

            if (!m_columns.empty() && m_columns.back() && m_columns.back().Visibility() == Visibility::Visible) {

                m_columns.back().StartBringIntoView();
            }

        });

    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::renameList(std::wstring const& listId)
     *  @brief      Prompts to rename a List on the selected Board
     *
     *  @param    [in]  listId  stable ID of the List to rename
     */
    /**********************************************************************************************/
    void MainWindow::renameList(std::wstring const& listId)
    {
        auto const& lists = currentBoard().lists; /* List records or identities belonging to the current Board */

        /* Matching found position in the current retained collection */
        auto found = std::find_if(lists.begin(), lists.end(), [&listId](auto const& list) {

            return list.id == listId;
        });

        if (found == lists.end()) {

            showError(L"The List could not be found.");

            return;
        }

        showTextPrompt(L"Rename List", L"List name", found->title, [this, listId](std::wstring const& title) {

            auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

            auto& listsToUpdate = selectedBoard(updated).lists; /* Mutable List collection in the independent workspace draft */

            /* List record or identity used to locate the selected content */
            auto list = std::find_if(listsToUpdate.begin(), listsToUpdate.end(), [&listId](auto const& value) {

                return value.id == listId;
            });

            if (list == listsToUpdate.end()) {

                throw std::logic_error("The List could not be found.");
            }

            list->title = title;
            commitWorkspace(std::move(updated), L"Renamed List: " + title);
        });

    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::createCard(std::wstring const& listId)
     *  @brief      Prompts for a title and appends a new Card to a List
     *
     *  @param    [in]  listId  stable ID of the receiving List
     */
    /**********************************************************************************************/
    void MainWindow::createCard(std::wstring const& listId)
    {
        showTextPrompt(L"Add a Card", L"Card title", L"", [this, listId](std::wstring const& title) {

            auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

            auto& lists = selectedBoard(updated).lists; /* List records or identities belonging to the current Board */

            /* List record or identity used to locate the selected content */
            auto list = std::find_if(lists.begin(), lists.end(), [&listId](auto const& value) {

                return value.id == listId;
            });

            if (list == lists.end()) {

                throw std::logic_error("The List could not be found.");
            }

            list->cards.push_back(demo::createCard(title, L""));
            commitWorkspace(std::move(updated), L"Added Card: " + title);
        });

    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::editCard(std::wstring const& boardId, std::wstring const& listId,
     *                                        std::wstring const& cardId)
     *  @brief      Shows the Edit Card dialog for title, start/due dates, and Notes
     *  @details    Validates the title and YYYY-MM-DD dates inline; unchanged dates preserve any
     *              stored time portion, and a successful save records an Activity entry
     *
     *  @param    [in]  boardId  ID of the Board owning the Card
     *  @param    [in]  listId   ID of the List holding the Card
     *  @param    [in]  cardId   ID of the Card to edit
     */
    /**********************************************************************************************/
    void MainWindow::editCard(std::wstring const& boardId, std::wstring const& listId, std::wstring const& cardId)
    {
        auto const& lists = boardById(m_workspace, boardId).lists; /* List records or identities belonging to the current Board */

        /* List record or identity used to locate the selected content */
        auto list = std::find_if(lists.begin(), lists.end(), [&listId](auto const& value) {

            return value.id == listId;
        });

        if (list == lists.end()) {

            showError(L"The List could not be found.");

            return;
        }

        /* Card record being inspected or updated in this operation */
        auto card = std::find_if(list->cards.begin(), list->cards.end(), [&cardId](auto const& value) {

            return value.id == cardId;
        });

        if (card == list->cards.end()) {

            showError(L"The Card could not be found.");

            return;
        }

        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Edit Card"));
        dialog.PrimaryButtonText(L"Save");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Primary);

        TextBox titleInput; /* Draft title text; not committed until the editor is saved */

        titleInput.PlaceholderText(L"Card title");
        titleInput.Text(card->title);
        titleInput.MaxLength(120);

        TextBox startDateInput; /* Draft start Date text; not committed until the editor is saved */

        startDateInput.PlaceholderText(L"YYYY-MM-DD");
        startDateInput.Text(dateInputValue(card->start));
        startDateInput.MaxLength(10);

        TextBox dueDateInput; /* Draft due Date text; not committed until the editor is saved */

        dueDateInput.PlaceholderText(L"YYYY-MM-DD");
        dueDateInput.Text(dateInputValue(card->due));
        dueDateInput.MaxLength(10);

        TextBox notesInput; /* Draft notes text; not committed until the editor is saved */

        notesInput.PlaceholderText(L"Notes");
        notesInput.Text(card->description);
        notesInput.AcceptsReturn(true);
        notesInput.TextWrapping(TextWrapping::Wrap);
        notesInput.Height(150);
        notesInput.MaxLength(8000);

        TextBlock errorText; /* Inline failure message that leaves the editor draft available */

        errorText.Foreground(color(164, 52, 45));
        errorText.TextWrapping(TextWrapping::Wrap);
        errorText.Visibility(Visibility::Collapsed);

        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(8);
        content.Children().Append(heading(L"Title", 12));
        content.Children().Append(titleInput);
        content.Children().Append(heading(L"Start date", 12));
        content.Children().Append(startDateInput);
        content.Children().Append(heading(L"Due date", 12));
        content.Children().Append(dueDateInput);
        content.Children().Append(heading(L"Notes", 12));
        content.Children().Append(notesInput);
        content.Children().Append(errorText);
        dialog.Content(content);

        dialog.PrimaryButtonClick([this, boardId, listId, cardId, titleInput, startDateInput, dueDateInput, notesInput,
                                   errorText](ContentDialog const&, ContentDialogButtonClickEventArgs const& args) {

            auto title = trimmed(std::wstring(titleInput.Text())); /* Display title supplied to the current UI or record */

            if (title.empty()) {

                errorText.Text(L"Enter a title before saving.");
                errorText.Visibility(Visibility::Visible);
                args.Cancel(true);

                return;
            }

            auto startDate = trimmed(std::wstring(startDateInput.Text())); /* Trimmed start date entered in the Card editor */
            auto dueDate   = trimmed(std::wstring(dueDateInput.Text()));   /* Trimmed due date entered in the Card editor */

            if ((!startDate.empty() && !demo::isValidCalendarDate(startDate))
                || (!dueDate.empty() && !demo::isValidCalendarDate(dueDate))) {

                errorText.Text(L"Use a valid date in YYYY-MM-DD format.");
                errorText.Visibility(Visibility::Visible);
                args.Cancel(true);

                return;
            }

            try {

                auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

                auto& listsToUpdate = boardById(updated, boardId).lists; /* Mutable List collection in the independent workspace draft */

                /* Matching list To Update position in the current retained collection */
                auto listToUpdate = std::find_if(listsToUpdate.begin(), listsToUpdate.end(), [&listId](auto const& value) {

                    return value.id == listId;
                });

                if (listToUpdate == listsToUpdate.end()) {

                    throw std::logic_error("The List could not be found.");
                }

                /* Matching card To Update position in the current retained collection */
                auto cardToUpdate = std::find_if(listToUpdate->cards.begin(), listToUpdate->cards.end(), [&cardId](auto const& value) {

                    return value.id == cardId;
                });

                if (cardToUpdate == listToUpdate->cards.end()) {

                    throw std::logic_error("The Card could not be found.");
                }

                auto activity = L"Edited Card: " + title; /* Discussion and retained change-history controls */

                cardToUpdate->start       = updatedDateValue(cardToUpdate->start, startDate);
                cardToUpdate->due         = updatedDateValue(cardToUpdate->due, dueDate);
                cardToUpdate->title       = std::move(title);
                cardToUpdate->description = std::wstring(notesInput.Text());
                commitWorkspace(std::move(updated), std::move(activity), {boardId});
            } catch (hresult_error const& error) {

                errorText.Text(error.message());
                errorText.Visibility(Visibility::Visible);
                args.Cancel(true);
            } catch (std::exception const& error) {

                errorText.Text(to_hstring(error.what()));
                errorText.Visibility(Visibility::Visible);
                args.Cancel(true);
            }

        });

        dialog.ShowAsync();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::deleteCard(std::wstring const& boardId, std::wstring const& listId,
     *                                          std::wstring const& cardId)
     *  @brief      Confirms and deletes one Card with its Notes and checklist details
     *  @details    Cancel is the default button; deletion cannot be undone and is recorded in
     *              Activity
     *
     *  @param    [in]  boardId  ID of the Board owning the Card
     *  @param    [in]  listId   ID of the List holding the Card
     *  @param    [in]  cardId   ID of the Card to delete
     */
    /**********************************************************************************************/
    void MainWindow::deleteCard(std::wstring const& boardId, std::wstring const& listId, std::wstring const& cardId)
    {
        auto const& board = boardById(m_workspace, boardId); /* Board record owning the current Lists */

        /* List record or identity used to locate the selected content */
        auto list = std::find_if(board.lists.begin(), board.lists.end(), [&listId](auto const& value) {

            return value.id == listId;
        });

        if (list == board.lists.end()) {

            showError(L"The List could not be found.");

            return;
        }

        /* Card record being inspected or updated in this operation */
        auto card = std::find_if(list->cards.begin(), list->cards.end(), [&cardId](auto const& value) {

            return value.id == cardId;
        });

        if (card == list->cards.end()) {

            showError(L"The Card could not be found.");

            return;
        }

        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Delete Card?"));
        dialog.PrimaryButtonText(L"Delete");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Close);

        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(12);
        content.Children().Append(label(L"Delete \"" + card->title + L"\" and its Notes and checklist details? This cannot be undone."));

        auto errorText = label(L""); /* Inline failure message that leaves the editor draft available */

        errorText.Foreground(color(164, 52, 45));
        errorText.Visibility(Visibility::Collapsed);
        content.Children().Append(errorText);
        dialog.Content(content);
        dialog.PrimaryButtonClick(
            [this, boardId, listId, cardId, errorText](ContentDialog const&, ContentDialogButtonClickEventArgs const& args) {

                try {

                    auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */
                    /* Display title supplied to the current UI or record */
                    auto title = demo::deleteCard(boardById(updated, boardId), listId, cardId);

                    commitWorkspace(std::move(updated), L"Deleted Card: " + title, {boardId});
                } catch (hresult_error const& error) {

                    errorText.Text(error.message());
                    errorText.Visibility(Visibility::Visible);
                    args.Cancel(true);
                } catch (std::exception const& error) {

                    errorText.Text(to_hstring(error.what()));
                    errorText.Visibility(Visibility::Visible);
                    args.Cancel(true);
                }

            });

        dialog.ShowAsync();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::showBoard()
     *  @brief      Renders the selected Board's Lists as columns for the current view
     *  @details    Builds a stable render order (every List gets a column; visibility selects the
     *              view): custom views show their saved Lists, Today shows the current weekday with
     *              the permanent Today Lists and additional planning Lists; Week shows weekdays followed by other
     *              planning Lists, and Plans shows the remaining Lists. Wires List drag reordering
     *              (Plans), Card drag and
     *              drop, rename context menus, tooltips, and the + Add another list button, and notes
     *              any missing weekday Lists in Week
     */
    /**********************************************************************************************/
    void MainWindow::showBoard()
    {
        m_renderedDayBoardId.clear(); /* Never reuse partially rebuilt controls or another planning surface. */
        bool filtered = m_boardFilter.active()
                     && (m_currentView == WorkspaceView::Plans || m_currentView == WorkspaceView::PlanLists
                         || m_currentView == WorkspaceView::Custom); /* Only Kanban views have Card filters. */
        bool todayView = m_currentView == WorkspaceView::Today;      /* Whether the Day planning tab is active */
        bool weekView  = m_currentView == WorkspaceView::Week;       /* Whether the Week planning tab is active */
        bool plansView =
            m_currentView == WorkspaceView::Plans || m_currentView == WorkspaceView::PlanLists; /* Board Kanban or focused List. */
        bool allPlans   = plansView && m_planListId.empty();      /* Whether all planning Lists should be included */
        bool customView = m_currentView == WorkspaceView::Custom; /* Whether a saved custom List selection is active */

        auto const& board = currentBoard(); /* Board record owning the current Lists */

        /* Weekday titles ordered by the workspace week-start setting */
        auto weekdayTitles = demo::weekDayTitles(m_workspace.weekStartsOnSunday);
        auto todayTitles   = demo::todayListTitles(); /* Canonical permanent Day List titles */
        SYSTEMTIME today{};                           /* Current local calendar date used for scheduling or week titles */

        GetLocalTime(&today);
        todayTitles[0] = demo::currentDayTitle(today);

        std::vector<std::size_t> renderOrder; /* List indexes in the order required by the current view */

        std::vector<bool> appended(board.lists.size()); /* Tracks Lists already added to prevent duplicate columns */
        /* Retained append List snapshot used by show Board */
        auto appendList = [&renderOrder, &appended](std::size_t index) {

            if (!appended[index]) {

                renderOrder.push_back(index);
                appended[index] = true;
            }

        };

        /* List indexes selected by the active custom view */
        auto customIndices = customView ? demo::viewListIndices(board, m_customViewId) : std::vector<std::size_t>{};

        if (customView) {

            for (auto index : customIndices) { /* Current index from customIndices; iteration preserves collection order */

                appendList(index);
            }

        } else if (todayView) {

            for (auto const& title : todayTitles) { /* Current title from todayTitles; iteration preserves collection order */

                /* Traversal index index; loop continues while index < board.lists.size() */
                for (std::size_t index = 0; index < board.lists.size(); ++index) {

                    if (board.lists[index].title == title) {

                        appendList(index);
                    }
                }
            }

        } else if (weekView) {

            for (auto const& weekday : weekdayTitles) { /* Current weekday from weekdayTitles; iteration preserves collection order */

                /* Traversal index index; loop continues while index < board.lists.size() */
                for (std::size_t index = 0; index < board.lists.size(); ++index) {

                    if (board.lists[index].title == weekday) {

                        appendList(index);
                    }
                }
            }

        } else {

            /* Traversal index index; loop continues while index < board.lists.size() */
            for (std::size_t index = 0; index < board.lists.size(); ++index) {

                auto const& title = board.lists[index].title; /* Display title supplied to the current UI or record */

                /* Matching is Weekday position in the current retained collection */
                bool isWeekday = std::find(weekdayTitles.begin(), weekdayTitles.end(), title) != weekdayTitles.end();

                if (!board.isWeekBoard || (std::find(todayTitles.begin(), todayTitles.end(), title) == todayTitles.end() && !isWeekday)) {

                    appendList(index);
                }
            }
        }

        /* Traversal index index; loop continues while index < board.lists.size() */
        for (std::size_t index = 0; index < board.lists.size(); ++index) {

            appendList(index);
        }

        auto columns = BoardColumns().Children(); /* Layout that separates working content from discussion */

        columns.Clear();
        m_cardLists.clear();
        m_cardItems.clear();
        m_emptyLabels.clear();
        m_cardCounts.clear();
        m_columns.clear();
        m_visibleColumnIndices.clear();
        m_cardLists.resize(board.lists.size());
        m_cardItems.resize(board.lists.size());
        m_emptyLabels.resize(board.lists.size());
        m_cardCounts.resize(board.lists.size());
        m_columns.resize(board.lists.size());
        BoardColumns().Orientation(Orientation::Horizontal);
        BoardScroll().AllowDrop(allPlans && !m_boardFilter.active());
        BoardScroll().HorizontalScrollMode(ScrollMode::Enabled);
        BoardScroll().HorizontalScrollBarVisibility(ScrollBarVisibility::Visible);
        BoardScroll().VerticalScrollMode(ScrollMode::Disabled);
        BoardScroll().VerticalScrollBarVisibility(ScrollBarVisibility::Disabled);

        /* Calendar offset from the configured beginning of the week */
        auto daysFromWeekStart =
            m_workspace.weekStartsOnSunday ? static_cast<int>(today.wDayOfWeek) : static_cast<int>((today.wDayOfWeek + 6) % 7);

        if (plansView && !m_planListId.empty()) {

            Button back; /* User control for back in show Board */

            back.Content(box_value(L"Back to Board"));
            back.VerticalAlignment(VerticalAlignment::Top);
            back.Click([this](auto const&, RoutedEventArgs const&) {

                m_planListId.clear();
                m_currentView = WorkspaceView::Plans;
                showCurrentView();
                BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
            });

            columns.Append(back);
        }

        std::vector<bool> foundWeekdays(weekdayTitles.size()); /* Tracks canonical weekday Lists found while ordering columns */

        for (auto listIndex : renderOrder) { /* Current listIndex from renderOrder; iteration preserves collection order */

            auto const& list = board.lists[listIndex]; /* List record or identity used to locate the selected content */

            /* Retained is Today List snapshot used by show Board */
            bool isTodayList = std::find(todayTitles.begin(), todayTitles.end(), list.title) != todayTitles.end();

            /* Retained is Default Today List snapshot used by show Board */
            bool isDefaultTodayList = board.isWeekBoard && isTodayList && list.title != todayTitles[0];
            /* Matching weekday position in the current retained collection */
            auto weekday       = std::find(weekdayTitles.begin(), weekdayTitles.end(), list.title);
            bool isWeekdayList = weekday != weekdayTitles.end(); /* Retained is Weekday List snapshot used by show Board */
            /* Matching is Visible position in the current retained collection */
            bool isVisible = customView            ? std::find(customIndices.begin(), customIndices.end(), listIndex) != customIndices.end()
                           : todayView             ? (isTodayList || !isWeekdayList)
                           : weekView              ? (isWeekdayList || !isTodayList)
                           : !m_planListId.empty() ? list.id == m_planListId
                                                   : !board.isWeekBoard || (!isTodayList && !isWeekdayList);

            if (isWeekdayList) {

                foundWeekdays[static_cast<std::size_t>(weekday - weekdayTitles.begin())] = true;
            }

            auto listId = list.id; /* Stable identity of the List containing the selected Card */
            Border column;         /* List container being resized or positioned within the Board */

            column.Visibility(isVisible ? Visibility::Visible : Visibility::Collapsed);
            column.Width(260);
            column.MaxHeight((std::max)(160.0, BoardScroll().ActualHeight() - 24));
            column.VerticalAlignment(VerticalAlignment::Top);
            column.Background(color(242, 244, 241));
            column.BorderBrush(color(242, 244, 241));
            column.BorderThickness(Thickness{1, 1, 1, 1});
            column.CornerRadius(CornerRadius{12, 12, 12, 12});
            column.Padding(Thickness{10, 10, 10, 10});
            column.AllowDrop(!filtered);

            Grid layout;             /* Display surface grouping layout in show Board */
            RowDefinition headerRow; /* Layout definition controlling space for header Row */

            headerRow.Height(GridLengthHelper::Auto());
            layout.RowDefinitions().Append(headerRow);

            RowDefinition cardsRow; /* Layout definition controlling space for cards Row */

            cardsRow.Height(GridLength{1, GridUnitType::Star});
            layout.RowDefinitions().Append(cardsRow);

            Grid listHeader; /* Display surface grouping list Header in show Board */

            listHeader.Padding(Thickness{6, 3, 6, 12});
            listHeader.Background(color(242, 244, 241));
            listHeader.CanDrag(allPlans);
            ToolTipService::SetToolTip(listHeader, box_value(allPlans             ? L"Right-click to rename; drag to reorder this List"
                                                             : weekView           ? L"Cards for this weekday"
                                                             : isDefaultTodayList ? L"A permanent Today List"
                                                                                  : L"Right-click to rename this List"));

            if (!weekView && !isDefaultTodayList && !(board.isWeekBoard && isWeekdayList)) {

                MenuFlyout listMenu;           /* Commands associated with the current List column */
                MenuFlyoutItem renameListItem; /* Command opening the List title editor */

                renameListItem.Text(L"Rename List...");
                renameListItem.Click([this, listId](auto const&, RoutedEventArgs const&) {

                    renameList(listId);
                });

                listMenu.Items().Append(renameListItem);
                listHeader.ContextFlyout(listMenu);
            }

            listHeader.DragStarting([this, listId](auto const&, DragStartingEventArgs const& args) {

                auto index = this->listIndex(listId); /* Position in the currently displayed or serialized collection */

                m_dragList = index;
                m_pendingListPosition.reset();
                args.Data().SetText(currentBoard().lists[index].title);
                args.Data().RequestedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
            });

            listHeader.DropCompleted([this](auto const&, DropCompletedEventArgs const&) {

                finishListDrag();
            });

            ColumnDefinition titleColumn; /* Layout definition controlling space for title Column */

            titleColumn.Width(GridLength{1, GridUnitType::Star});
            listHeader.ColumnDefinitions().Append(titleColumn);

            ColumnDefinition countColumn; /* Layout definition controlling space for count Column */

            countColumn.Width(GridLengthHelper::Auto());
            listHeader.ColumnDefinitions().Append(countColumn);

            StackPanel titleContent; /* Display surface grouping title Content in show Board */

            titleContent.Spacing(2);
            titleContent.Children().Append(heading(list.title, 15));

            if ((weekView || todayView) && isWeekdayList) {

                /* Collection position or size used for day Index */
                auto dayIndex = static_cast<std::size_t>(weekday - weekdayTitles.begin());
                /* Calendar date corresponding to this weekday column */
                auto dayDate   = dateOffset(today, -daysFromWeekStart + static_cast<int>(dayIndex));
                auto dateLabel = label(dayDate, 11); /* Readable date Label displayed in the current view */

                dateLabel.Foreground(color(103, 116, 108));
                titleContent.Children().Append(dateLabel);
            }

            Grid::SetColumn(titleContent, 0);
            listHeader.Children().Append(titleContent);

            auto count = label(std::to_wstring(list.cards.size()), 12); /* Number of matching entries accumulated for the current result */

            count.HorizontalAlignment(HorizontalAlignment::Right);
            count.Foreground(color(103, 116, 108));
            Grid::SetColumn(count, 1);
            listHeader.Children().Append(count);
            layout.Children().Append(listHeader);

            ScrollViewer scroll; /* Scrollable container for content that can exceed the viewport */

            scroll.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
            scroll.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
            Grid::SetRow(scroll, 1);

            StackPanel cardArea; /* Display surface grouping card Area in show Board */
            ListView cards;      /* Card records or locations matching the current view */

            cards.CanDragItems(!filtered);
            cards.IsItemClickEnabled(true);
            cards.SelectionMode(ListViewSelectionMode::None);
            ScrollViewer::SetVerticalScrollMode(cards, ScrollMode::Disabled);
            ScrollViewer::SetVerticalScrollBarVisibility(cards, ScrollBarVisibility::Disabled);

            auto emptyLabel = label(L"", 13); /* Readable empty Label displayed in the current view */

            cardArea.Children().Append(cards);
            cardArea.Children().Append(emptyLabel);

            Button addCard; /* Retained add Card snapshot used by show Board */

            addCard.HorizontalAlignment(HorizontalAlignment::Stretch);
            addCard.Content(label(L"+ Add a Card", 13));
            SolidColorBrush transparent(Windows::UI::Color{0, 0, 0, 0}); /* Preserve the hit area without painting a button surface. */
            addCard.Background(transparent);
            addCard.BorderThickness(Thickness{0, 0, 0, 0});
            addCard.Resources().Insert(box_value(L"ButtonBackgroundPointerOver"), SolidColorBrush(Windows::UI::Color{24, 35, 63, 54}));
            addCard.Resources().Insert(box_value(L"ButtonBackgroundPressed"), SolidColorBrush(Windows::UI::Color{40, 35, 63, 54}));
            addCard.Resources().Insert(box_value(L"ButtonBackgroundDisabled"), transparent);
            addCard.CornerRadius(CornerRadius{8, 8, 8, 8});
            addCard.Click([this, listId](auto const&, RoutedEventArgs const&) {

                createCard(listId);
            });

            cardArea.Children().Append(addCard);
            m_cardLists[listIndex]   = cards;
            m_emptyLabels[listIndex] = emptyLabel;
            m_cardCounts[listIndex]  = count;
            m_columns[listIndex]     = column;

            if (isVisible) {

                m_visibleColumnIndices.push_back(listIndex);
            }

            showCards(listIndex);

            auto boardId = currentBoard().id; /* Stable identity of the owning or destination Board */

            cards.ItemClick([this, boardId, listId](auto const&, ItemClickEventArgs const& args) {

                /* Checklist action or menu entry currently being inspected or rendered */
                auto item         = args.ClickedItem().as<StackPanel>();
                auto listPosition = this->listIndex(listId);           /* Collection position or size used for list Position */
                auto cardPosition = unbox_value<uint32_t>(item.Tag()); /* Collection position or size used for card Position */

                /* Card record being inspected or updated in this operation */
                auto const& card = currentBoard().lists.at(listPosition).cards.at(cardPosition);

                showCard(boardId, listId, card.id);
            });

            cards.DragItemsStarting([this, listId](auto const&, DragItemsStartingEventArgs const& args) {

                /* Checklist action or menu entry currently being inspected or rendered */
                auto item      = args.Items().GetAt(0).as<StackPanel>();
                auto cardIndex = unbox_value<uint32_t>(item.Tag()); /* Collection position or size used for card Index */
                auto listIndex = this->listIndex(listId);           /* Collection position or size used for list Index */

                m_dragSource = DragSource{listIndex, cardIndex};
                m_pendingMove.reset();
                args.Data().SetText(currentBoard().lists.at(listIndex).cards.at(cardIndex).id);
                args.Data().RequestedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
            });

            cards.DragItemsCompleted([this](auto const&, DragItemsCompletedEventArgs const&) {

                m_dragSource.reset();

                /* Traversal index index; loop continues while index < m_columns.size() */
                for (std::size_t index = 0; index < m_columns.size(); ++index) {

                    showDropPosition(index, std::nullopt);
                }

                if (m_pendingMove) {

                    auto move = *m_pendingMove; /* Deferred Card move captured before committing the workspace draft */

                    m_pendingMove.reset();

                    try {

                        auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

                        const auto title =
                            selectedBoard(updated).lists.at(move.source.list).cards.at(move.source.card).title; /* Before move. */
                        const auto destination = selectedBoard(updated).lists.at(move.targetList).title;        /* Recorded target List. */

                        if (demo::moveCard(selectedBoard(updated), move.source.list, move.source.card, move.targetList, move.position)) {

                            commitWorkspace(std::move(updated), L"Moved Card: " + title + L" → " + destination);
                        }

                    } catch (hresult_error const& error) {

                        showBoard();
                        showError(std::wstring(error.message()));
                    } catch (std::exception const& error) {

                        showBoard();
                        showError(std::wstring(to_hstring(error.what())));
                    }
                }

            });

            scroll.Content(cardArea);
            layout.Children().Append(scroll);
            column.Child(layout);
            column.DragOver([this, listId](auto const&, DragEventArgs const& args) {

                if (!m_dragSource) {

                    return;
                }

                auto listIndex = this->listIndex(listId);    /* Collection position or size used for list Index */
                auto position  = dropIndex(listIndex, args); /* Insertion or lookup position within the ordered collection */

                showDropPosition(listIndex, position);
                args.AcceptedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
                args.DragUIOverride().Caption(L"Move to " + currentBoard().lists[listIndex].title);
                args.Handled(true);
            });

            column.DragLeave([this, listId](auto const&, DragEventArgs const&) {

                if (m_dragSource) {

                    showDropPosition(this->listIndex(listId), std::nullopt);
                }

            });

            column.Drop([this, listId](auto const&, DragEventArgs const& args) {

                if (!m_dragSource) {

                    return;
                }

                auto listIndex = this->listIndex(listId); /* Collection position or size used for list Index */

                m_pendingMove = PendingMove{*m_dragSource, listIndex, dropIndex(listIndex, args)};
                showDropPosition(listIndex, std::nullopt);
                args.AcceptedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
                args.Handled(true);
            });

            columns.Append(column);
        }

        if (weekView && std::find(foundWeekdays.begin(), foundWeekdays.end(), false) != foundWeekdays.end()) {

            /* Message listing canonical weekday Lists that are absent */
            std::wstring missing = L"Add the missing weekday Lists using + Add another list: ";
            bool first           = true; /* Beginning of the retained non-whitespace range */

            /* Traversal index index; loop continues while index < weekdayTitles.size() */
            for (std::size_t index = 0; index < weekdayTitles.size(); ++index) {

                if (foundWeekdays[index]) {

                    continue;
                }

                if (!first) {

                    missing += L", ";
                }

                missing += weekdayTitles[index];
                first = false;
            }

            columns.Append(label(missing, 14));
        }

        Button addList; /* Trailing list-creation entry for Day, Week, Boards, and saved custom views. */

        addList.Width(260);
        addList.MinHeight(52);
        addList.HorizontalAlignment(HorizontalAlignment::Left);
        addList.VerticalAlignment(VerticalAlignment::Top);
        addList.Content(label(L"+ Add another list", 14));
        addList.Background(color(255, 253, 249));
        addList.BorderBrush(color(222, 227, 221));
        addList.BorderThickness(Thickness{1, 1, 1, 1});
        addList.CornerRadius(CornerRadius{10, 10, 10, 10});
        addList.Click([this](auto const&, RoutedEventArgs const&) {

            createList();
        });

        addList.Visibility((todayView || weekView || allPlans || customView) ? Visibility::Visible : Visibility::Collapsed);
        columns.Append(addList);

        if (todayView) {

            m_renderedDayBoardId = board.id;
            m_renderedDayDate    = formatDate(today);
        }
    }


    /**********************************************************************************************/
    /** @fn         std::size_t MainWindow::listIndex(std::wstring const& id) const
     *  @brief      Resolves a List's stable ID to its current index on the selected Board
     *
     *  @param    [in]  id  stable List ID
     *
     *  @return   (std::size_t) index into the Board's Lists
     *
     *  @post   throws std::logic_error when the List is missing
     */
    /**********************************************************************************************/
    std::size_t MainWindow::listIndex(std::wstring const& id) const
    {
        auto const& lists = currentBoard().lists; /* List records or identities belonging to the current Board */

        /* Matching found position in the current retained collection */
        auto found = std::find_if(lists.begin(), lists.end(), [&id](auto const& list) {

            return list.id == id;
        });

        if (found == lists.end()) {

            throw std::logic_error("List not found in the demo Board.");
        }

        return static_cast<std::size_t>(found - lists.begin());
    }


    /**********************************************************************************************/
    /** @fn         std::size_t MainWindow::listDropIndex(DragEventArgs const& args)
     *  @brief      Computes the List insertion index for the pointer position during a List drag
     *  @details    Compares the pointer's X position with the horizontal midpoint of each visible
     *              column
     *
     *  @param    [in]  args    drag event carrying the pointer position
     *
     *  @return   (std::size_t) insertion index among the Board's Lists
     */
    /**********************************************************************************************/
    std::size_t MainWindow::listDropIndex(DragEventArgs const& args)
    {
        auto panel = BoardColumns();            /* Daily planning surface or reusable section container */
        auto x     = args.GetPosition(panel).X; /* Horizontal pointer position relative to the current List panel */

        for (auto index : m_visibleColumnIndices) { /* Current index from m_visibleColumnIndices; iteration preserves collection order */

            auto const& column = m_columns.at(index); /* List container being resized or positioned within the Board */

            auto left = column.TransformToVisual(panel).TransformPoint({0, 0}).X; /* Left edge of the target column in panel coordinates */

            if (x < left + column.ActualWidth() / 2) {

                return index;
            }
        }

        return m_visibleColumnIndices.empty() ? 0 : m_visibleColumnIndices.back() + 1;
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::showListDropPosition(std::optional<std::size_t> position)
     *  @brief      Highlights the pending List drop position with a column edge accent
     *
     *  @param    [in]  position    insertion index to highlight, or nullopt to clear
     */
    /**********************************************************************************************/
    void MainWindow::showListDropPosition(std::optional<std::size_t> position)
    {
        /* Traversal index index; loop continues while index < m_columns.size() */
        for (std::size_t index = 0; index < m_columns.size(); ++index) {

            bool before = position && *position == index; /* Retained state used to compare the result of the current mutation */
            /* Whether the insertion marker belongs after the final visible item */
            bool after = position && !m_visibleColumnIndices.empty() && *position == m_visibleColumnIndices.back() + 1
                      && index == m_visibleColumnIndices.back();
            m_columns[index].BorderBrush(before || after ? color(49, 95, 84) : color(242, 244, 241));
            m_columns[index].BorderThickness(Thickness{before ? 4.0 : 1.0, 1, after ? 4.0 : 1.0, 1});
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::finishListDrag()
     *  @brief      Completes a List drag by applying the pending reorder
     *  @details    Clears the drop highlight, commits the move through demo::moveList when a drop
     *              position was recorded, and resets the drag state; failures re-render and report
     */
    /**********************************************************************************************/
    void MainWindow::finishListDrag()
    {
        showListDropPosition(std::nullopt);

        if (m_dragList && m_pendingListPosition) {

            auto source   = *m_dragList;            /* Original record or file retained while preparing the new result */
            auto position = *m_pendingListPosition; /* Insertion or lookup position within the ordered collection */

            try {

                auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

                if (demo::moveList(selectedBoard(updated), source, position)) {

                    commitWorkspace(std::move(updated), L"Reordered Lists");
                }

            } catch (hresult_error const& error) {

                showBoard();
                showError(std::wstring(error.message()));
            } catch (std::exception const& error) {

                showBoard();
                showError(std::wstring(to_hstring(error.what())));
            }
        }

        m_dragList.reset();
        m_pendingListPosition.reset();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::showCards(std::size_t listIndex)
     *  @brief      Fills one List column with its Card items
     *  @details    Each Card shows its title and summary line, opens its details on click, and
     *              offers a context menu with confirmed deletion and Move-to-List commands; the
     *              empty label and Card count stay in sync
     *
     *  @param    [in]  listIndex   index of the List to render
     */
    /**********************************************************************************************/
    void MainWindow::showCards(std::size_t listIndex)
    {
        auto const& list = currentBoard().lists.at(listIndex); /* List record or identity used to locate the selected content */

        auto items = m_cardLists.at(listIndex).Items(); /* Ordered checklist actions or UI rows owned by the current collection */

        items.Clear();
        auto& cardItems = m_cardItems.at(listIndex); /* Rendered Card controls belonging to the current List */

        cardItems.clear();
        m_cardCounts.at(listIndex).Text(std::to_wstring(list.cards.size()));
        demo::ui::CardFilter emptyFilter; /* Daily calendar views remain unfiltered. */
        auto const& visibleFilter =
            (m_currentView == WorkspaceView::Plans || m_currentView == WorkspaceView::PlanLists || m_currentView == WorkspaceView::Custom)
                ? m_boardFilter
                : emptyFilter;
        SYSTEMTIME filterNow{}; /* Current local date for transient date criteria. */

        GetLocalTime(&filterNow);
        auto filterToday   = formatDate(filterNow);    /* Inclusive day boundary. */
        auto filterHorizon = dateOffset(filterNow, 7); /* Exclusive seven-day boundary. */
        auto visibleCount  = std::count_if(list.cards.begin(), list.cards.end(), [&](auto const& card) {

            return demo::ui::matchesCard(card, visibleFilter, filterToday, filterHorizon);
        }); /* Filtered count without mutating or reindexing the model. */

        m_cardCounts.at(listIndex).Text(visibleFilter.active() ? std::to_wstring(visibleCount) + L" / " + std::to_wstring(list.cards.size())
                                                               : std::to_wstring(list.cards.size()));
        m_emptyLabels.at(listIndex).Text(visibleFilter.active() ? L"No Cards match these filters." : L"");
        m_emptyLabels.at(listIndex).Visibility(visibleFilter.active() && visibleCount == 0 ? Visibility::Visible : Visibility::Collapsed);

        /* Traversal index cardIndex; loop continues while cardIndex < list.cards.size() */
        for (std::size_t cardIndex = 0; cardIndex < list.cards.size(); ++cardIndex) {

            auto const& card = list.cards[cardIndex]; /* Card record being inspected or updated in this operation */

            ListViewItem button; /* Action control returned to the caller */

            button.Visibility(demo::ui::matchesCard(card, visibleFilter, filterToday, filterHorizon) ? Visibility::Visible
                                                                                                     : Visibility::Collapsed);

            button.HorizontalAlignment(HorizontalAlignment::Stretch);
            button.HorizontalContentAlignment(HorizontalAlignment::Stretch);
            button.Padding(Thickness{12, 11, 12, 11});
            button.Margin(Thickness{0, 0, 0, 7});
            button.CornerRadius(CornerRadius{8, 8, 8, 8});
            button.Background(color(255, 255, 253));
            button.BorderBrush(color(222, 227, 221));
            button.BorderThickness(Thickness{1, 1, 1, 1});
            Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(button, card.title);

            StackPanel cardContent; /* Display surface grouping card Content in show Cards */

            cardContent.Tag(box_value(static_cast<uint32_t>(cardIndex)));
            cardContent.Spacing(6);

            auto cardTitle = label(card.title, 14); /* Primary title control for this Card */

            cardTitle.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
            cardContent.Children().Append(cardTitle);

            auto summary = cardSummary(card); /* Compact Card status and metadata summary */

            if (!summary.empty()) {

                auto metadata = label(summary, 12); /* Secondary Card summary control */

                metadata.Foreground(color(101, 115, 106));
                cardContent.Children().Append(metadata);
            }

            button.Content(cardContent);

            MenuFlyout moveMenu;                   /* Available Card move destinations */
            auto boardId      = currentBoard().id; /* Stable identity of the owning or destination Board */
            auto sourceListId = list.id;           /* Stable identity retained for source List lookup and callbacks */
            auto cardId       = card.id;           /* Stable identity of the Card being viewed or changed */
            MenuFlyoutItem deleteItem;             /* Command removing the selected Card */

            deleteItem.Text(L"Delete Card...");
            deleteItem.Click([this, boardId, sourceListId, cardId](auto const&, RoutedEventArgs const&) {

                deleteCard(boardId, sourceListId, cardId);
            });

            moveMenu.Items().Append(deleteItem);
            moveMenu.Items().Append(MenuFlyoutSeparator());

            /* Current targetList from currentBoard().lists; iteration preserves collection order */
            for (auto const& targetList : currentBoard().lists) {

                if (targetList.id == sourceListId) {

                    continue;
                }

                MenuFlyoutItem moveItem; /* Command moving the Card to this destination List */

                moveItem.Text(L"Move to " + targetList.title);

                auto targetListId = targetList.id; /* Stable identity retained for target List lookup and callbacks */

                moveItem.Click([this, boardId, sourceListId, targetListId, cardId](auto const&, RoutedEventArgs const&) {

                    try {

                        auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

                        auto& board = boardById(updated, boardId); /* Board record owning the current Lists */

                        /* Collection position or size used for find List Index */
                        auto findListIndex = [&board](std::wstring const& id) {

                            /* Matching found position in the current retained collection */
                            auto found = std::find_if(board.lists.begin(), board.lists.end(), [&id](auto const& value) {

                                return value.id == id;
                            });

                            if (found == board.lists.end()) {

                                throw std::logic_error("The List could not be found.");
                            }

                            return static_cast<std::size_t>(found - board.lists.begin());
                        };

                        auto sourceIndex = findListIndex(sourceListId); /* Collection position or size used for source Index */
                        auto targetIndex = findListIndex(targetListId); /* Collection position or size used for target Index */

                        auto& sourceCards = board.lists.at(sourceIndex).cards; /* Mutable Card collection at the drag source */

                        /* Retained found Card snapshot used by show Cards */
                        auto foundCard = std::find_if(sourceCards.begin(), sourceCards.end(), [&cardId](auto const& value) {

                            return value.id == cardId;
                        });

                        if (foundCard == sourceCards.end()) {

                            throw std::logic_error("The Card could not be found.");
                        }

                        /* Collection position or size used for card Index */
                        const auto title      = foundCard->title; /* Retain the action target before the source collection changes. */
                        auto cardIndex        = static_cast<std::size_t>(foundCard - sourceCards.begin());
                        auto destinationTitle = board.lists.at(targetIndex).title; /* Target List title recorded with the Card move */

                        if (demo::moveCard(board, sourceIndex, cardIndex, targetIndex, board.lists.at(targetIndex).cards.size())) {

                            commitWorkspace(std::move(updated), L"Moved Card: " + title + L" → " + destinationTitle);
                        }

                    } catch (hresult_error const& error) {

                        showError(std::wstring(error.message()));
                    } catch (std::exception const& error) {

                        showError(std::wstring(to_hstring(error.what())));
                    }

                });

                moveMenu.Items().Append(moveItem);
            }

            if (moveMenu.Items().Size() > 0) {

                button.ContextFlyout(moveMenu);
            }

            items.Append(button);
            cardItems.push_back(button);
        }
    }


    /**********************************************************************************************/
    /** @fn         std::size_t MainWindow::dropIndex(std::size_t listIndex, DragEventArgs const& args)
     *  @brief      Computes the Card insertion index for the pointer position during a Card drag
     *  @details    Compares the pointer's Y position with the vertical midpoint of each Card item
     *
     *  @param    [in]  listIndex   index of the target List
     *  @param    [in]  args        drag event carrying the pointer position
     *
     *  @return   (std::size_t) insertion index among the List's Cards
     */
    /**********************************************************************************************/
    std::size_t MainWindow::dropIndex(std::size_t listIndex, DragEventArgs const& args)
    {
        auto panel = m_cardLists.at(listIndex); /* Daily planning surface or reusable section container */
        auto y     = args.GetPosition(panel).Y; /* Vertical pointer position relative to the current Card panel */
        /* Number of matching entries accumulated for the current result */
        auto const count = currentBoard().lists.at(listIndex).cards.size();

        for (std::size_t index = 0; index < count; ++index) { /* Traversal index index; loop continues while index < count */

            auto button = m_cardItems.at(listIndex).at(index); /* Action control returned to the caller */
            /* Upper layout row or vertical coordinate of the current insertion target */
            auto top = button.TransformToVisual(panel).TransformPoint({0, 0}).Y;

            if (y < top + button.ActualHeight() / 2) {

                return index;
            }
        }

        return count;
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::showDropPosition(std::size_t listIndex,
     *                                                std::optional<std::size_t> position)
     *  @brief      Highlights the pending Card drop position within a List column
     *
     *  @param    [in]  listIndex   index of the List being targeted
     *  @param    [in]  position    insertion index to highlight, or nullopt to clear
     */
    /**********************************************************************************************/
    void MainWindow::showDropPosition(std::size_t listIndex, std::optional<std::size_t> position)
    {
        auto count = currentBoard().lists.at(listIndex).cards.size(); /* Number of matching entries accumulated for the current result */

        m_columns.at(listIndex).BorderBrush(position ? color(49, 95, 84) : color(242, 244, 241));

        for (std::size_t index = 0; index < count; ++index) { /* Traversal index index; loop continues while index < count */

            auto button = m_cardItems.at(listIndex).at(index); /* Action control returned to the caller */
            bool before = position && *position == index;      /* Retained state used to compare the result of the current mutation */
            /* Whether the insertion marker belongs after the final visible item */
            bool after = position && *position == count && index + 1 == count;

            button.BorderBrush(before || after ? color(49, 95, 84) : color(222, 227, 221));
            button.BorderThickness(Thickness{1, before ? 3.0 : 1.0, 1, after ? 3.0 : 1.0});
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::Board_SizeChanged(IInspectable const&, SizeChangedEventArgs const& args)
     *  @brief      Keeps List columns sized to the Board area as the window resizes
     *  @details    Applies only to the column-based views; Activity manages its own layout
     *
     *  @param    [in]  args    size-changed event carrying the new Board area height
     */
    /**********************************************************************************************/
    void MainWindow::Board_SizeChanged(Windows::Foundation::IInspectable const&, SizeChangedEventArgs const& args)
    {
        if (!m_loaded
            || (m_currentView != WorkspaceView::MyDay && m_currentView != WorkspaceView::Plans && m_currentView != WorkspaceView::PlanLists
                && m_currentView != WorkspaceView::Today && m_currentView != WorkspaceView::Week
                && m_currentView != WorkspaceView::Custom)) {

            return;
        }

        auto height = (std::max)(160.0, static_cast<double>(args.NewSize().Height) - 24); /* Source image height in pixels */

        /* Current child from BoardColumns().Children(); iteration preserves collection order */
        for (auto const& child : BoardColumns().Children()) {

            if (auto column = child.try_as<Border>()) {

                column.MaxHeight(height);
            }
        }
    }


    /********************************************************************************************/
    /** @fn         void MainWindow::showCard(std::wstring const& boardId, std::wstring const& listId, std::wstring const& cardId)
     *  @brief      Opens the desktop Card workspace over the current navigation.
     *
     *  @param      boardId  Stable identity of the owning or destination Board
     *  @param      listId  Stable identity of the List containing the selected Card
     *  @param      cardId  Stable identity of the Card being viewed or changed
     */
    /********************************************************************************************/


    void MainWindow::showCard(std::wstring const& boardId, std::wstring const& listId, std::wstring const& cardId)
    {
        if (CardOverlay().Visibility() != Visibility::Visible) {

            if (auto focused = Input::FocusManager::GetFocusedElement(Root().XamlRoot()).try_as<Control>()) {

                m_cardReturnFocus = focused;
            }
        }

        m_cardError.clear();
        m_cardPreview.reset();
        m_cardBoardId = boardId;
        m_cardListId  = listId;
        m_cardId      = cardId;
        renderCardWorkspace();
    }
}
