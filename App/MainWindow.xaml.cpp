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
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>

//Standard Library Includes
#include <algorithm>
#include <chrono>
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

namespace
{
    /**********************************************************************************************/
    /** @fcn        SolidColorBrush color(uint8_t red, uint8_t green, uint8_t blue)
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
    /** @fcn        TextBlock label(std::wstring const& value, double size = 14)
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
        TextBlock result;

        result.Text(value);
        result.FontSize(size);
        result.Foreground(color(43, 58, 52));
        result.TextWrapping(TextWrapping::Wrap);

        return result;
    }

    /**********************************************************************************************/
    /** @fcn        TextBlock heading(std::wstring const& value, double size = 14)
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
        auto result = label(value, size);

        result.FontWeight(Windows::UI::Text::FontWeights::SemiBold());

        return result;
    }

    /**********************************************************************************************/
    /** @fcn        void addDetail(StackPanel const& content, std::wstring const& title,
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
        StackPanel detail;

        detail.Spacing(4);

        auto detailTitle = heading(title, 12);

        detailTitle.Foreground(color(103, 116, 108));
        detail.Children().Append(detailTitle);
        detail.Children().Append(label(value, 13));
        content.Children().Append(detail);
    }

    /**********************************************************************************************/
    /** @fcn        Grid sectionHeading(std::wstring const& symbol, std::wstring const& title)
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
        Grid row;
        ColumnDefinition iconColumn;

        iconColumn.Width(GridLength{28, GridUnitType::Pixel});
        row.ColumnDefinitions().Append(iconColumn);

        ColumnDefinition textColumn;

        textColumn.Width(GridLength{1, GridUnitType::Star});
        row.ColumnDefinitions().Append(textColumn);

        auto icon = label(symbol, 18);

        icon.FontFamily(FontFamily(L"Segoe UI Symbol"));
        icon.Foreground(color(67, 78, 73));
        row.Children().Append(icon);

        auto text = heading(title, 15);

        text.VerticalAlignment(VerticalAlignment::Center);
        Grid::SetColumn(text, 1);
        row.Children().Append(text);

        return row;
    }

    /**********************************************************************************************/
    /** @fcn        std::wstring fixturePath()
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
        std::wstring path(32768, L'\0');
        DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));

        if (length == 0 || length == path.size()) {
            throw std::runtime_error("Could not locate the running application.");
        }

        path.resize(length);

        return (std::filesystem::path(path).parent_path() / L"demo-data" / L"complete-workspace.json").wstring();
    }

    /**********************************************************************************************/
    /** @fcn        std::wstring workspacePath()
     *  @brief      Returns the live workspace location under %LOCALAPPDATA%\Plenact
     *
     *  @return   (std::wstring) absolute path of workspace.json
     *
     *  @post   throws std::runtime_error when LOCALAPPDATA cannot be read
     */
    /**********************************************************************************************/
    std::wstring workspacePath()
    {
        DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);

        if (length == 0) {
            throw std::runtime_error("Could not locate the local application data directory.");
        }

        std::wstring localAppData(length, L'\0');
        DWORD written = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData.data(), length);

        if (written == 0 || written >= length) {
            throw std::runtime_error("Could not read the local application data directory.");
        }

        localAppData.resize(written);

        return (std::filesystem::path(localAppData) / L"Plenact" / L"workspace.json").wstring();
    }

    /**********************************************************************************************/
    /** @fcn        std::wstring trimmed(std::wstring value)
     *  @brief      Removes leading and trailing whitespace
     *
     *  @param    [in]  value   text to trim
     *
     *  @return   (std::wstring) trimmed text, possibly empty
     */
    /**********************************************************************************************/
    std::wstring trimmed(std::wstring value)
    {
        auto first = std::find_if_not(value.begin(), value.end(), [](wchar_t character) { return std::iswspace(character); });

        auto last = std::find_if_not(value.rbegin(), value.rend(), [](wchar_t character) { return std::iswspace(character); }).base();

        return first < last ? std::wstring(first, last) : std::wstring{};
    }

    /**********************************************************************************************/
    /** @fcn        std::wstring dateInputValue(std::wstring const& value)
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
    /** @fcn        std::wstring updatedDateValue(std::wstring const& original, std::wstring const& input)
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
        auto date = trimmed(input);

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
    /** @fcn        template<typename Workspace> auto& boardById(Workspace& workspace,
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
        auto found = std::find_if(workspace.boards.begin(), workspace.boards.end(), [&id](auto const& board) { return board.id == id; });

        if (found == workspace.boards.end()) {
            throw std::logic_error("The Board is missing from the workspace.");
        }

        return *found;
    }

    /**********************************************************************************************/
    /** @fcn        template<typename Workspace> auto& selectedBoard(Workspace& workspace)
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
    auto& selectedBoard(Workspace& workspace)
    {
        return boardById(workspace, workspace.selectedBoardId);
    }

    /**********************************************************************************************/
    /** @fcn        demo::Card& workspaceCard(demo::Workspace&, std::wstring const&, std::wstring const&, std::wstring const&)
     *  @brief      Resolves a mutable Card through its owning Board and List
     */
    /**********************************************************************************************/
    demo::Card& workspaceCard(demo::Workspace& workspace, std::wstring const& boardId, std::wstring const& listId,
                              std::wstring const& cardId)
    {
        auto& lists = boardById(workspace, boardId).lists;
        auto list = std::find_if(lists.begin(), lists.end(), [&listId](auto const& item) { return item.id == listId; });
        if (list != lists.end()) {
            auto card = std::find_if(list->cards.begin(), list->cards.end(), [&cardId](auto const& item) { return item.id == cardId; });
            if (card != list->cards.end()) {
                return *card;
            }
        }
        throw std::logic_error("The Card could not be found.");
    }

    /**********************************************************************************************/
    /** @fcn        std::wstring formatDate(SYSTEMTIME const& date)
     *  @brief      Formats a date as zero-padded YYYY-MM-DD
     *
     *  @param    [in]  date    date to format
     *
     *  @return   (std::wstring) formatted date text
     */
    /**********************************************************************************************/
    std::wstring formatDate(SYSTEMTIME const& date)
    {
        std::wostringstream value;

        value << std::setfill(L'0') << std::setw(4) << date.wYear << L'-' << std::setw(2) << date.wMonth << L'-' << std::setw(2)
              << date.wDay;

        return value.str();
    }

    /**********************************************************************************************/
    /** @fcn        std::wstring dateOffset(SYSTEMTIME date, int days)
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
    /** @fcn        std::wstring localTimestamp()
     *  @brief      Formats the current local time for Activity entries
     *
     *  @return   (std::wstring) timestamp as YYYY-MM-DD HH:MM:SS
     */
    /**********************************************************************************************/
    std::wstring localTimestamp()
    {
        SYSTEMTIME time{};

        GetLocalTime(&time);

        std::wostringstream value;

        value << formatDate(time) << L' ' << std::setfill(L'0') << std::setw(2) << time.wHour << L':' << std::setw(2) << time.wMinute
              << L':' << std::setw(2) << time.wSecond;

        return value.str();
    }

    /**********************************************************************************************/
    /** @fcn        std::wstring cardSummary(demo::Card const& card)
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
        std::wstring summary;

        if (!card.description.empty()) {
            summary = L"Notes";
        }

        std::size_t completed = 0;
        std::size_t total     = 0;

        for (auto const& checklist : card.checklists) {
            for (auto const& item : checklist.items) {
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

namespace winrt::Plenact::implementation
{
    /**********************************************************************************************/
    /** @fcn        void MainWindow::Root_Loaded(IInspectable const&, RoutedEventArgs const&)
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
            CloseMyDayButton().Click([this](auto const&, auto const&) { dismissMyDay(); });
            MyDayBackdrop().PointerPressed([this](auto const&, Input::PointerRoutedEventArgs const& args) {
                dismissMyDay();
                args.Handled(true);
            });
            MyDayOverlay().SizeChanged([this](auto const&, SizeChangedEventArgs const&) {
                updateMyDayHeight();
            });
            NotificationsFlyout().Opening([this](auto const&, auto const&) { updateNotifications(); });
            for (int index = 0; index < 9; ++index) {
                Input::KeyboardAccelerator shortcut;
                shortcut.Key(static_cast<Windows::System::VirtualKey>(static_cast<int>(Windows::System::VirtualKey::Number1) + index));
                shortcut.Modifiers(Windows::System::VirtualKeyModifiers::Control);
                shortcut.Invoked([this, index](auto const&, Input::KeyboardAcceleratorInvokedEventArgs const& args) {
                    args.Handled(tryNavigateViewShortcut(index));
                });
                Root().KeyboardAccelerators().Append(shortcut);
            }

            Input::KeyboardAccelerator sidebarShortcut;
            sidebarShortcut.Key(Windows::System::VirtualKey::Space);
            sidebarShortcut.Modifiers(Windows::System::VirtualKeyModifiers::Control);
            sidebarShortcut.Invoked([this](auto const&, Input::KeyboardAcceleratorInvokedEventArgs const& args) {
                args.Handled(tryToggleNavigationShortcut());
            });
            Root().KeyboardAccelerators().Append(sidebarShortcut);

            // Preview runs before focused text boxes and other controls consume the chord.
            Root().PreviewKeyDown([this](auto const&, Input::KeyRoutedEventArgs const& args) {
                using Windows::System::VirtualKey;
                if (args.Key() == VirtualKey::Escape && m_currentView == WorkspaceView::MyDay
                    && VisualTreeHelper::GetOpenPopupsForXamlRoot(Root().XamlRoot()).Size() == 0) {
                    dismissMyDay();
                    args.Handled(true);
                    return;
                }
                auto down = [](VirtualKey key) {
                    return (Microsoft::UI::Input::InputKeyboardSource::GetKeyStateForCurrentThread(key)
                            & Windows::UI::Core::CoreVirtualKeyStates::Down) != Windows::UI::Core::CoreVirtualKeyStates::None;
                };
                if (!down(VirtualKey::Control) || down(VirtualKey::Shift) || down(VirtualKey::Menu)
                    || down(VirtualKey::LeftWindows) || down(VirtualKey::RightWindows)) {
                    return;
                }
                if (args.Key() == VirtualKey::Space) {
                    args.Handled(tryToggleNavigationShortcut());
                    return;
                }
                const int index = static_cast<int>(args.Key()) - static_cast<int>(VirtualKey::Number1);
                if (index >= 0 && index < 9 && tryNavigateViewShortcut(index)) {
                    args.Handled(true);
                }
            });

            AddViewButton().PointerEntered([this](auto const&, auto const&) {
                m_addViewHovered = true;
                updateAddViewButton();
            });
            AddViewButton().PointerExited([this](auto const&, auto const&) {
                m_addViewHovered = false;
                updateAddViewButton();
            });
            AddViewButton().GotFocus([this](auto const&, auto const&) { updateAddViewButton(); });
            AddViewButton().LostFocus([this](auto const&, auto const&) { updateAddViewButton(); });

            DesktopNavigation().PaneOpening([this](auto const&, auto const&) { updateProfileLayout(true); });
            DesktopNavigation().PaneClosed([this](auto const&, auto const&) { updateProfileLayout(false); });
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

            auto const dispatcher = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
            m_sloganTimer         = dispatcher.CreateTimer();
            m_sloganTimer.Interval(std::chrono::minutes{1});
            m_sloganTimer.IsRepeating(true);
            m_sloganTimer.Tick([this](auto const&, auto const&) {
                updateSlogan();
                updateWeekTitle();
            });

            m_workspacePath = workspacePath();

            auto seed              = demo::makeDemoBoard(demo::loadWorkspace(fixturePath()));
            auto const demoBoardId = seed.id;

            m_workspace = demo::loadOrCreateWorkspace(m_workspacePath, std::move(seed));

            auto updated   = m_workspace;
            auto demoBoard = std::find_if(updated.boards.begin(), updated.boards.end(),
                                          [&demoBoardId](auto const& board) { return board.id == demoBoardId; });

            bool changed = false;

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

            SYSTEMTIME today{};

            GetLocalTime(&today);
            changed = demo::ensureDemoBoards(updated) || changed;

            for (auto& board : updated.boards) {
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
            showCurrentView();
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
    /** @fcn        void MainWindow::Exit_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Exits Plenact from the System menu
     */
    /**********************************************************************************************/
    void MainWindow::Exit_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        Application::Current().Exit();
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::ShowSystemStatus_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Shows the local-only storage status dialog
     *  @details    States that nothing is sent to a service or synchronized
     */
    /**********************************************************************************************/
    void MainWindow::ShowSystemStatus_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        ContentDialog dialog;

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"System status"));
        dialog.Content(label(L"Plenact stores your Boards, Lists, Cards, and Notes locally on this "
                             L"PC. Nothing is sent to a service or synchronized."));
        dialog.CloseButtonText(L"Close");
        dialog.ShowAsync();
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::ShowAbout_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Shows the About dialog with the Plenact logo and version
     */
    /**********************************************************************************************/
    void MainWindow::ShowAbout_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        try {
            StackPanel content;

            content.HorizontalAlignment(HorizontalAlignment::Center);
            content.Spacing(8);

            Image logo;

            logo.Width(88);
            logo.Height(88);
            logo.Stretch(Stretch::Uniform);
            logo.HorizontalAlignment(HorizontalAlignment::Center);

            Microsoft::UI::Xaml::Media::Imaging::BitmapImage logoSource;

            logoSource.UriSource(Windows::Foundation::Uri(L"ms-appx:///Assets/Plenact.png"));
            logo.Source(logoSource);
            content.Children().Append(logo);

            auto name = heading(L"Plenact", 20);

            name.HorizontalAlignment(HorizontalAlignment::Center);
            content.Children().Append(name);

            auto version = label(L"Version 1.0.0.0", 13);

            version.HorizontalAlignment(HorizontalAlignment::Center);
            content.Children().Append(version);
            content.Children().Append(label(L"Plenact for Windows desktop.", 13));

            ContentDialog dialog;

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
    /** @fcn        void MainWindow::WeekStartsMonday_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Applies the Monday week-start preference from Settings
     */
    /**********************************************************************************************/
    void MainWindow::WeekStartsMonday_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        setWeekStart(false);
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::WeekStartsSunday_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Applies the Sunday week-start preference from Settings
     */
    /**********************************************************************************************/
    void MainWindow::WeekStartsSunday_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        setWeekStart(true);
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::BoardPickerButton_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Opens the Board picker flyout from the header button
     */
    /**********************************************************************************************/
    void MainWindow::BoardPickerButton_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        showBoardPicker();
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::Search_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Finds Card titles and Notes across local Boards and opens existing Card details
     */
    /**********************************************************************************************/
    void MainWindow::Search_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        if (!m_loaded) {
            return;
        }

        struct CardMatch
        {
            std::wstring boardId; /* Board owning the result */
            std::wstring listId;  /* List owning the result */
            std::wstring cardId;  /* Card to open */
        };

        ContentDialog dialog;
        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Search workspace"));
        dialog.CloseButtonText(L"Close");

        TextBox query;
        query.PlaceholderText(L"Search Card titles and Notes");
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(query, L"Search Card titles and Notes");

        TextBlock status;
        status.Text(L"Search across all local Boards.");
        status.TextWrapping(TextWrapping::Wrap);

        StackPanel results;
        results.Spacing(4);

        ScrollViewer scroller;
        scroller.MaxHeight(320);
        scroller.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
        scroller.Content(results);

        StackPanel content;
        content.Spacing(8);
        content.Children().Append(query);
        content.Children().Append(status);
        content.Children().Append(scroller);
        dialog.Content(content);

        auto selected = std::make_shared<std::optional<CardMatch>>();
        auto weakDialog = make_weak(dialog);
        query.TextChanged([this, weakDialog, results, status, selected](IInspectable const& sender, TextChangedEventArgs const&) {
            const auto text = std::wstring(sender.as<TextBox>().Text());
            const auto start = text.find_first_not_of(L" \t\r\n");

            results.Children().Clear();
            if (start == std::wstring::npos) {
                status.Text(L"Search across all local Boards.");
                return;
            }

            const auto term = text.substr(start, text.find_last_not_of(L" \t\r\n") - start + 1);
            auto contains = [&term](std::wstring const& value) {
                return !value.empty() && FindNLSStringEx(LOCALE_NAME_USER_DEFAULT, FIND_FROMSTART | NORM_IGNORECASE,
                                                       value.c_str(), -1, term.c_str(), -1,
                                                       nullptr, nullptr, nullptr, 0) >= 0;
            };

            for (auto const& board : m_workspace.boards) {
                for (auto const& list : board.lists) {
                    for (auto const& card : list.cards) {
                        if (!contains(card.title) && !contains(card.description)) {
                            continue;
                        }

                        Button result;
                        result.HorizontalAlignment(HorizontalAlignment::Stretch);

                        TextBlock label;
                        label.Text(card.title + L"\n" + board.title + L" / " + list.title);
                        label.TextWrapping(TextWrapping::Wrap);
                        result.Content(label);

                        result.Click([weakDialog, selected, match = CardMatch{board.id, list.id, card.id}]
                                     (IInspectable const&, RoutedEventArgs const&) {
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

        auto operation = dialog.ShowAsync();
        operation.Completed([weak = get_weak(), selected](auto const&, Windows::Foundation::AsyncStatus completion) {
            if (auto self = weak.get(); self && completion == Windows::Foundation::AsyncStatus::Completed && *selected) {
                const auto& match = **selected;
                self->showCard(match.boardId, match.listId, match.cardId);
            }
        });
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::setWeekStart(bool sunday)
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
            auto updated = m_workspace;

            updated.weekStartsOnSunday = sunday;
            commitWorkspace(std::move(updated));
        } catch (hresult_error const& error) {
            showError(std::wstring(error.message()));
        } catch (std::exception const& error) {
            showError(std::wstring(to_hstring(error.what())));
        }
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::ShowDemoHelp_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Shows the How-to-use-this-demo dialog
     *  @details    Summarizes navigation, views, editing, drag & drop, and local persistence
     */
    /**********************************************************************************************/
    void MainWindow::ShowDemoHelp_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        ContentDialog dialog;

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
    /** @fcn        void MainWindow::Logo_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Returns to the desktop My day home from any Board
     */
    /**********************************************************************************************/
    void MainWindow::Logo_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        if (!m_workspace.boards.empty()) {
            m_currentView = WorkspaceView::MyDay;
            showCurrentView();
        }
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::Today_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Switches to the Today view
     */
    /**********************************************************************************************/
    void MainWindow::Today_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_currentView = WorkspaceView::Today;
        showCurrentView();
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::Week_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Switches to the Week view
     */
    /**********************************************************************************************/
    void MainWindow::Week_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_currentView = WorkspaceView::Week;
        showCurrentView();
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::Plans_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Switches to the Plans view
     */
    /**********************************************************************************************/
    void MainWindow::Plans_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_planListId.clear();
        m_currentView = WorkspaceView::Plans;
        showCurrentView();
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::Activity_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Switches to the Activity view
     */
    /**********************************************************************************************/
    void MainWindow::Activity_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_currentView = WorkspaceView::Activity;
        showCurrentView();
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::updateSlogan()
     *  @brief      Refreshes the header slogan when the daily rotation changes
     */
    /**********************************************************************************************/
    void MainWindow::updateSlogan()
    {
        auto const slogan = demo::ui::todaySlogan();

        if (slogan == m_displayedSlogan) {
            return;
        }

        m_displayedSlogan = slogan;
        FocusSlogan().Text(slogan.data());
    }

    /**********************************************************************************************/
    /** @fcn        demo::Board& MainWindow::currentBoard()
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
    /** @fcn        demo::Board const& MainWindow::currentBoard() const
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
    /** @fcn        void MainWindow::updateWeekTitle()
     *  @brief      Minute-timer refresh of week titles and the current day
     *  @details    Commits when a week-Board title changed or the local date rolled over, which
     *              also re-renders Today for the new weekday; errors stop the timer and report
     */
    /**********************************************************************************************/
    void MainWindow::updateWeekTitle()
    {
        try {
            SYSTEMTIME today{};

            GetLocalTime(&today);

            auto updated = m_workspace;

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
    /** @fcn        void MainWindow::commitWorkspace(demo::Workspace workspace, std::wstring activity)
     *  @brief      Persists a modified workspace copy and refreshes the whole UI
     *  @details    Reapplies the week-Board invariants (Today Lists, current weekday, titles),
     *              prepends an optional Activity entry capped at 100, saves atomically, swaps the
     *              in-memory workspace, and rebuilds the menus and current view
     *
     *  @param    [in]  workspace   modified copy to persist
     *  @param    [in]  activity    optional Activity description for this change
     *
     *  @post   the saved store and UI both reflect the new workspace; throws on save failure
     */
    /**********************************************************************************************/
    void MainWindow::commitWorkspace(demo::Workspace workspace, std::wstring activity)
    {
        SYSTEMTIME today{};

        GetLocalTime(&today);

        for (auto& board : workspace.boards) {
            if (board.isWeekBoard) {
                demo::ensureTodayLists(board);
                demo::ensureCurrentDayList(board, today);
            }
        }

        demo::updateWeekBoardTitles(workspace, today);

        if (!activity.empty()) {
            workspace.activity.insert(workspace.activity.begin(),
                                      demo::ActivityEntry{demo::createId(), localTimestamp(), std::move(activity)});

            if (workspace.activity.size() > 100) {
                workspace.activity.resize(100);
            }
        }

        demo::saveWorkspaceStore(m_workspacePath, workspace);
        m_workspace = std::move(workspace);
        updateBoardsMenu();
        updateWeekStartMenu();
        showCurrentView();
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::updateBoardsMenu()
     *  @brief      Rebuilds the Boards menu and the header Board picker flyout
     *  @details    Lists every Board with its selection state plus the Choose, New, Rename, and
     *              Delete commands; Delete is disabled when only one Board remains
     */
    /**********************************************************************************************/
    void MainWindow::updateBoardsMenu()
    {
        auto items = BoardsMenu().Items();

        items.Clear();

        if (!m_boardPickerFlyout) {
            m_boardPickerFlyout = MenuFlyout();
            m_boardPickerFlyout.Placement(Primitives::FlyoutPlacementMode::BottomEdgeAlignedRight);
        }

        m_boardPickerFlyout.XamlRoot(Root().XamlRoot());

        auto pickerItems = m_boardPickerFlyout.Items();

        pickerItems.Clear();

        // Section labels are informational; destination entries remain keyboard accessible.
        auto heading = [&pickerItems](hstring const& title) {
            MenuFlyoutItem label;
            label.Text(title);
            label.IsEnabled(false);
            pickerItems.Append(label);
        };
        heading(L"Your workspace");
        RadioMenuFlyoutItem home;
        home.Text(L"My day");
        home.GroupName(L"BoardPicker");
        home.IsChecked(m_currentView == WorkspaceView::MyDay);
        home.Click([this](auto const& sender, RoutedEventArgs const& args) { Logo_Click(sender, args); });
        pickerItems.Append(home);

        RadioMenuFlyoutItem library;
        library.Text(L"Library");
        library.GroupName(L"BoardPicker");
        library.IsChecked(m_currentView == WorkspaceView::Library);
        library.Click([this](auto const&, RoutedEventArgs const&) { openLibrary(); });
        pickerItems.Append(library);

        MenuFlyoutItem chooseBoard;

        chooseBoard.Text(L"Choose Board...");
        chooseBoard.Click([this](auto const&, RoutedEventArgs const&) { showBoardPicker(); });
        items.Append(chooseBoard);

        for (auto const& board : m_workspace.boards) {
            RadioMenuFlyoutItem item;

            item.Text(board.title);
            item.GroupName(L"BoardsMenu");
            item.IsChecked(board.id == m_workspace.selectedBoardId);

            auto id = board.id;

            item.Click([this, id](auto const&, RoutedEventArgs const&) { selectBoard(id); });
            items.Append(item);

        }

        const bool boardOpen = m_currentView != WorkspaceView::MyDay && m_currentView != WorkspaceView::Library;
        for (bool weekly : {true, false}) {
            const bool hasBoards = std::any_of(m_workspace.boards.begin(), m_workspace.boards.end(),
                                              [weekly](auto const& board) { return board.isWeekBoard == weekly; });
            if (!hasBoards) {
                continue;
            }
            pickerItems.Append(MenuFlyoutSeparator());
            heading(weekly ? L"Weekly planning" : L"Your Boards");
            for (auto const& board : m_workspace.boards) {
                if (board.isWeekBoard != weekly) {
                    continue;
                }
                RadioMenuFlyoutItem pickerItem;
                pickerItem.Text(board.isWeekBoard && board.followsCurrentWeek
                                    ? L"Current week · " + board.title : board.title);
                pickerItem.GroupName(L"BoardPicker");
                pickerItem.IsChecked(boardOpen && board.id == m_workspace.selectedBoardId);
                auto id = board.id;
                pickerItem.Click([this, id](auto const& sender, RoutedEventArgs const& args) {
                    selectBoard(id);
                    if ((m_currentView == WorkspaceView::Library || m_currentView == WorkspaceView::MyDay)
                        && m_workspace.selectedBoardId == id) {
                        Plans_Click(sender, args);
                    }
                });
                pickerItems.Append(pickerItem);
            }
        }

        MenuFlyoutItem newBoard;

        newBoard.Text(L"New board...");
        newBoard.Click([this](auto const&, RoutedEventArgs const&) { createBoard(); });
        items.Append(newBoard);

        MenuFlyoutItem renameCurrent;

        renameCurrent.Text(L"Rename current board...");
        renameCurrent.Click([this](auto const&, RoutedEventArgs const&) { renameBoard(); });
        items.Append(renameCurrent);
        items.Append(MenuFlyoutSeparator());

        MenuFlyoutItem deleteCurrent;

        deleteCurrent.Text(L"Delete current board...");
        deleteCurrent.IsEnabled(m_workspace.boards.size() > 1);
        deleteCurrent.Click([this](auto const&, RoutedEventArgs const&) { deleteBoard(); });
        items.Append(deleteCurrent);
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::showBoardPicker()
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
    /** @fcn        void MainWindow::selectBoard(std::wstring const& id)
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
            auto updated = m_workspace;

            updated.selectedBoardId = id;
            commitWorkspace(std::move(updated));
        } catch (hresult_error const& error) {
            showError(std::wstring(error.message()));
        } catch (std::exception const& error) {
            showError(std::wstring(to_hstring(error.what())));
        }
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::updateWeekStartMenu()
     *  @brief      Synchronizes the Settings week-start radio items with the saved preference
     */
    /**********************************************************************************************/
    void MainWindow::updateWeekStartMenu()
    {
        WeekStartsMonday().IsChecked(!m_workspace.weekStartsOnSunday);
        WeekStartsSunday().IsChecked(m_workspace.weekStartsOnSunday);
        AccountWeekStartsMonday().IsChecked(!m_workspace.weekStartsOnSunday);
        AccountWeekStartsSunday().IsChecked(m_workspace.weekStartsOnSunday);
        auto const& name = m_workspace.profileDisplayName;
        bool hasName = !name.empty();
        std::size_t length = hasName && name[0] >= 0xD800 && name[0] <= 0xDBFF && name.size() > 1 ? 2 : 1;
        UserAvatarIcon().FontFamily(Microsoft::UI::Xaml::Media::FontFamily(hasName ? L"Segoe UI" : L"Segoe MDL2 Assets"));
        UserAvatarIcon().Glyph(hasName ? name.substr(0, length) : L"\uE77B");
        ProfileMenuName().Text(m_workspace.profileDisplayName.empty() ? L"Local profile" : m_workspace.profileDisplayName);
        updateProfilePortrait();
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::showTextPrompt(std::wstring title, std::wstring placeholder,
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
        ContentDialog dialog;

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(title));
        dialog.PrimaryButtonText(L"Save");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Primary);

        TextBox input;

        input.PlaceholderText(placeholder);
        input.Text(initialValue);
        input.MaxLength(120);

        TextBlock errorText;

        errorText.Foreground(color(164, 52, 45));
        errorText.TextWrapping(TextWrapping::Wrap);
        errorText.Visibility(Visibility::Collapsed);

        StackPanel content;

        content.Spacing(8);
        content.Children().Append(input);
        content.Children().Append(errorText);
        dialog.Content(content);

        auto saveOperation = save;

        dialog.PrimaryButtonClick([input, errorText, saveOperation](ContentDialog const&, ContentDialogButtonClickEventArgs const& args) {
            auto value = trimmed(std::wstring(input.Text()));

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
    /** @fcn        void MainWindow::showError(std::wstring const& message)
     *  @brief      Shows a Could-not-save-changes error dialog
     *
     *  @param    [in]  message     error text to display
     */
    /**********************************************************************************************/
    void MainWindow::showError(std::wstring const& message)
    {
        ContentDialog dialog;

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Could not save changes"));
        dialog.Content(label(message));
        dialog.CloseButtonText(L"Close");
        dialog.ShowAsync();
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::showCurrentView()
     *  @brief      Renders the current navigation view for the selected Board
     *  @details    Switching Boards clears any custom view selection and returns to Plans; Today
     *              and Week fall back to Plans on non-week Boards; the displayed date is recorded
     *              so the minute timer can detect day changes
     */
    /**********************************************************************************************/
    void MainWindow::showCurrentView()
    {
        // My day always layers over today's current weekly Board, including on startup.
        if (m_currentView == WorkspaceView::MyDay && !currentBoard().followsCurrentWeek) {
            auto weekly = std::find_if(m_workspace.boards.begin(), m_workspace.boards.end(),
                                      [](auto const& candidate) { return candidate.isWeekBoard && candidate.followsCurrentWeek; });
            if (weekly == m_workspace.boards.end()) {
                weekly = std::find_if(m_workspace.boards.begin(), m_workspace.boards.end(),
                                     [](auto const& candidate) { return candidate.isWeekBoard; });
            }
            if (weekly != m_workspace.boards.end() && weekly->id != m_workspace.selectedBoardId) {
                auto updated = m_workspace;
                updated.selectedBoardId = weekly->id;
                commitWorkspace(std::move(updated));
                return;
            }
        }
        if (m_currentView != WorkspaceView::MyDay) {
            hideMyDaySheet();
        }
        auto const& board = currentBoard();

        if (m_viewBoardId != board.id) {
            if (m_currentView == WorkspaceView::Custom || m_currentView == WorkspaceView::PlanLists) {
                m_currentView = WorkspaceView::Plans;
            }

            m_planListId.clear();

            m_customViewId.clear();
            m_viewBoardId = board.id;
        }

        if (!board.isWeekBoard && (m_currentView == WorkspaceView::Today || m_currentView == WorkspaceView::Week)) {
            m_currentView = WorkspaceView::Plans;
        }

        SYSTEMTIME today{};

        GetLocalTime(&today);
        m_displayedDate = formatDate(today);
        updateNotifications();
        updateViewNavigation();

        bool libraryOpen = m_currentView == WorkspaceView::Library;
        LibraryHost().Visibility(libraryOpen ? Visibility::Visible : Visibility::Collapsed);
        BoardScroll().Visibility(libraryOpen ? Visibility::Collapsed : Visibility::Visible);

        switch (m_currentView) {
        case WorkspaceView::MyDay:
            m_currentView = board.isWeekBoard ? WorkspaceView::Today : WorkspaceView::PlanLists;
            showBoard();
            m_currentView = WorkspaceView::MyDay;
            showMyDayView();
            break;
        case WorkspaceView::Today:
            showBoard();
            break;
        case WorkspaceView::Week:
            showBoard();
            break;
        case WorkspaceView::Plans:
            showPlansView();
            break;
        case WorkspaceView::PlanLists:
        case WorkspaceView::Custom:
            showBoard();
            break;
        case WorkspaceView::Activity:
            showActivityView();
            break;
        case WorkspaceView::Library:
            BoardName().Text(L"Library");
            showLibraryView();
            break;
        }
    }

    /** @fcn        bool MainWindow::hasModalEditor()
     *  @brief      Keeps global navigation shortcuts from interrupting modal editors
     */
    bool MainWindow::hasModalEditor()
    {
        auto popups = VisualTreeHelper::GetOpenPopupsForXamlRoot(Root().XamlRoot());
        std::vector<DependencyObject> pending;
        for (auto const& popup : popups) {
            if (popup.Child()) {
                pending.push_back(popup.Child());
            }
        }
        while (!pending.empty()) {
            auto element = pending.back();
            pending.pop_back();
            if (element.try_as<ContentDialog>()) {
                return true;
            }
            for (int child = 0; child < VisualTreeHelper::GetChildrenCount(element); ++child) {
                pending.push_back(VisualTreeHelper::GetChild(element, child));
            }
        }
        return false;
    }

    /** @fcn        bool MainWindow::tryToggleNavigationShortcut()
     *  @brief      Toggles the sidebar for Ctrl+Space regardless of focused view control
     */
    bool MainWindow::tryToggleNavigationShortcut()
    {
        if (hasModalEditor()) {
            return false;
        }
        DesktopNavigation().IsPaneOpen(!DesktopNavigation().IsPaneOpen());
        return true;
    }

    /**********************************************************************************************/
    /** @fcn        bool MainWindow::tryNavigateViewShortcut(int index)
     *  @brief      Routes navigation independently of focus while protecting modal editors
     */
    /**********************************************************************************************/
    bool MainWindow::tryNavigateViewShortcut(int index)
    {
        if (m_workspace.boards.empty()) {
            return false;
        }
        auto popups = VisualTreeHelper::GetOpenPopupsForXamlRoot(Root().XamlRoot());
        if (hasModalEditor()) {
            return false;
        }
        if (!navigateViewShortcut(index)) {
            return false;
        }
        // Navigation dismisses transient menus and notifications, preserving the new view's focus.
        for (auto const& popup : popups) {
            if (popup.IsOpen()) {
                popup.IsOpen(false);
            }
        }
        return true;
    }

    /**********************************************************************************************/
    /** @fcn        bool MainWindow::navigateViewShortcut(int index)
     *  @brief      Opens the indexed visible Library or Planning destination for Ctrl+1 through Ctrl+9
     *  @return     True when a destination exists and the shortcut was handled
     */
    /**********************************************************************************************/
    bool MainWindow::navigateViewShortcut(int index)
    {
        if (index < 0 || index >= 9) {
            return false;
        }
        RoutedEventArgs args;
        if (DesktopNavigation().IsPaneOpen()) {
            // An open sidebar owns the numeric shortcuts; do not fall through to its content.
            if (index >= 4) {
                return false;
            }
            if (index == 0) {
                Logo_Click(MyDayNavigation(), args);
                MyDayNavigation().Focus(FocusState::Keyboard);
            } else if (index == 1) {
                openWeeklyPlanning(false);
                TodayNavigation().Focus(FocusState::Keyboard);
            } else if (index == 2) {
                Plans_Click(PlansView(), args);
                PlanningNavigation().Focus(FocusState::Keyboard);
            } else {
                openLibrary();
                LibraryNavigation().Focus(FocusState::Keyboard);
            }
            return true;
        }
        if (m_currentView == WorkspaceView::Library) {
            std::vector<Primitives::ToggleButton> tabs{
                LibraryContentTab(), LibraryTemplatesTab(), LibraryExamplesTab(), LibraryDataTab()};
            if (index >= static_cast<int>(tabs.size())) {
                return false;
            }
            LibrarySection_Click(tabs[index], args);
            tabs[index].Focus(FocusState::Keyboard);
            return true;
        }

        const bool weekly = currentBoard().isWeekBoard;
        if (weekly && index < 2) {
            if (index == 0) {
                Today_Click(TodayView(), args);
                TodayView().Focus(FocusState::Keyboard);
            } else {
                Week_Click(WeekView(), args);
                WeekView().Focus(FocusState::Keyboard);
            }
            return true;
        }
        const int boardIndex = index - (weekly ? 2 : 0);
        if (boardIndex == 0) {
            Plans_Click(PlansView(), args);
            PlansView().Focus(FocusState::Keyboard);
        } else if (boardIndex == 1) {
            Activity_Click(ActivityView(), args);
            ActivityView().Focus(FocusState::Keyboard);
        } else {
            const int customIndex = boardIndex - 2;
            auto const& views = currentBoard().views;
            if (customIndex >= static_cast<int>(views.size())) {
                return false;
            }
            m_customViewId = views[customIndex].id;
            m_currentView = WorkspaceView::Custom;
            showCurrentView();
            CustomViewButtons().Children().GetAt(customIndex).as<Control>().Focus(FocusState::Keyboard);
        }
        return true;
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::updateViewNavigation()
     *  @brief      Updates the desktop navigation and Planning context bar for the selected Board
     *  @details    Week Boards offer Day, Week, Boards, and Activity. Other Boards offer Boards,
     *              Activity, and custom views. My day and Library use their own navigation.
     */
    /**********************************************************************************************/
    void MainWindow::updateViewNavigation()
    {
        auto const& board = currentBoard();
        const bool home = m_currentView == WorkspaceView::MyDay;
        const bool library = m_currentView == WorkspaceView::Library;
        PlanningContext().Visibility(library ? Visibility::Collapsed : Visibility::Visible);
        DesktopNavigation().SelectedItem(home ? MyDayNavigation() : library ? LibraryNavigation()
            : m_currentView == WorkspaceView::Today ? TodayNavigation() : PlanningNavigation());
        TodayView().Visibility(board.isWeekBoard ? Visibility::Visible : Visibility::Collapsed);
        WeekView().Visibility(board.isWeekBoard ? Visibility::Visible : Visibility::Collapsed);
        AddViewButton().Visibility(board.isWeekBoard ? Visibility::Collapsed : Visibility::Visible);
        ViewNavigationContainer().HorizontalAlignment(HorizontalAlignment::Left);
        ViewNavigationContainer().Margin(Thickness{24, 0, 24, 0});

        ToolTipService::SetToolTip(TodayView(), box_value(L"Day (Ctrl+1)"));
        ToolTipService::SetToolTip(WeekView(), box_value(L"Week (Ctrl+2)"));
        ToolTipService::SetToolTip(PlansView(), box_value(board.isWeekBoard ? L"Boards (Ctrl+3)" : L"Boards (Ctrl+1)"));
        ToolTipService::SetToolTip(ActivityView(), box_value(board.isWeekBoard ? L"Activity (Ctrl+4)" : L"Activity (Ctrl+2)"));

        auto buttons = CustomViewButtons().Children();

        buttons.Clear();

        for (auto const& view : board.views) {
            Primitives::ToggleButton button;

            button.Content(box_value(view.title));
            const auto shortcutNumber = buttons.Size() + (board.isWeekBoard ? 5 : 3);
            if (shortcutNumber <= 9) {
                ToolTipService::SetToolTip(button, box_value(view.title + L" (Ctrl+" + std::to_wstring(shortcutNumber) + L")"));
            }
            button.Background(color(255, 253, 249));
            button.BorderThickness(Thickness{0});
            button.Padding(Thickness{14, 7, 14, 7});
            button.IsChecked(m_currentView == WorkspaceView::Custom && m_customViewId == view.id);

            auto const id = view.id;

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
    /** @fcn        void MainWindow::updateAddViewButton()
     *  @brief      Reveals the Add view caption while hovered, keyboard-focused, or in use
     */
    /**********************************************************************************************/
    void MainWindow::updateAddViewButton()
    {
        bool expanded = m_addViewHovered || m_addViewDialogOpen || AddViewButton().FocusState() == FocusState::Keyboard;
        AddViewLabel().Measure(Windows::Foundation::Size{1000, 1000});
        double targetWidth = expanded ? AddViewLabel().DesiredSize().Width : 0;
        double width = AddViewLabelViewport().Width();
        double opacity = AddViewLabel().Opacity();
        double surfaceOpacity = AddViewSurface().Opacity();
        double offset = AddViewLabelTranslation().X();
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
        auto animate = [this](DependencyObject const& target, hstring const& property, double from, double to) {
            DoubleAnimation animation;
            animation.From(from);
            animation.To(to);
            animation.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds{180}));
            animation.EnableDependentAnimation(true);
            CubicEase ease;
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
    /** @fcn        void MainWindow::AddView_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Shows the Add-a-Board-view dialog and creates the validated view
     *  @details    Offers a checkbox per existing List in displayed List order; validation errors
     *              from demo::createBoardView keep the dialog open, and success navigates straight
     *              to the new custom view with an Activity entry recorded
     */
    /**********************************************************************************************/
    void MainWindow::AddView_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        auto const& board = currentBoard();

        if (board.isWeekBoard) {
            showError(L"Custom views are available on non-week Boards.");

            return;
        }

        if (board.lists.empty()) {
            showError(L"Add a List in Plans before creating a view.");

            return;
        }

        auto const boardId = board.id;
        ContentDialog dialog;

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Add a Board view"));
        dialog.PrimaryButtonText(L"Create");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Primary);

        StackPanel content;

        content.Spacing(12);

        TextBox name;

        name.PlaceholderText(L"View name");
        name.MaxLength(120);
        content.Children().Append(name);
        content.Children().Append(label(L"Select Lists to show. Cards stay in their original Lists "
                                        L"and share updates with Plans.",
                                        13));

        StackPanel choices;

        choices.Spacing(4);
        std::vector<std::pair<std::wstring, CheckBox>> selectedLists;

        for (auto const& list : board.lists) {
            CheckBox choice;

            choice.Content(box_value(list.title));
            choices.Children().Append(choice);
            selectedLists.emplace_back(list.id, choice);
        }

        ScrollViewer scroll;

        scroll.MaxHeight(260);
        scroll.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
        scroll.Content(choices);
        content.Children().Append(scroll);

        auto errorText = label(L"");

        errorText.Foreground(color(164, 52, 45));
        errorText.Visibility(Visibility::Collapsed);
        content.Children().Append(errorText);
        dialog.Content(content);
        dialog.PrimaryButtonClick(
            [this, boardId, name, selectedLists, errorText](ContentDialog const&, ContentDialogButtonClickEventArgs const& args) {
                try {
                    std::vector<std::wstring> listIds;

                    for (auto const& [id, choice] : selectedLists) {
                        if (choice.IsChecked().Value()) {
                            listIds.push_back(id);
                        }
                    }

                    auto updated = m_workspace;

                    auto& board = boardById(updated, boardId);

                    auto view = demo::createBoardView(board, trimmed(std::wstring(name.Text())), std::move(listIds));

                    auto const title = view.title;
                    auto const id    = view.id;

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
            m_addViewHovered = false;
            updateAddViewButton();
        });
        dialog.ShowAsync();
    }

    /**********************************************************************************************/
    /** @fcn        Button directoryEntry(std::wstring const&, std::wstring const&)
     *  @brief      Builds a navigation row with a title and optional location or count
     */
    /**********************************************************************************************/
    static Button directoryEntry(std::wstring const& title, std::wstring const& subtitle = {})
    {
        StackPanel content;
        content.Spacing(3);
        content.Children().Append(heading(title, 15));
        if (!subtitle.empty()) {
            auto detail = label(subtitle, 12);
            detail.Foreground(color(103, 116, 108));
            content.Children().Append(detail);
        }

        Button entry;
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
    /** @fcn        void MainWindow::updateNotifications()
     *  @brief      Refreshes workspace-wide local date reminders and the bell count
     *  @details    Each Card appears once, with overdue and due-today reminders taking priority.
     */
    /**********************************************************************************************/
    void MainWindow::updateNotifications()
    {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        auto today = formatDate(now);
        auto horizon = dateOffset(now, 7);
        struct Reminder {
            int group;
            std::wstring date, title, context, boardId, listId, cardId;
        };
        std::vector<Reminder> reminders;
        for (auto const& board : m_workspace.boards) {
            for (auto const& list : board.lists) {
                for (auto const& card : list.cards) {
                    auto due = card.due.substr(0, 10);
                    auto start = card.start.substr(0, 10);
                    const bool dated = demo::isValidCalendarDate(due);
                    int group = -1;
                    std::wstring date;
                    if (dated && due < today) {
                        group = 0;
                        date = due;
                    } else if (dated && due == today) {
                        group = 1;
                        date = due;
                    } else if (demo::isValidCalendarDate(start) && start == today) {
                        group = 2;
                        date = start;
                    } else if (dated && due > today && due <= horizon) {
                        group = 3;
                        date = due;
                    }
                    if (group >= 0) {
                        reminders.push_back({group, date, card.title, board.title + L" / " + list.title,
                                             board.id, list.id, card.id});
                    }
                }
            }
        }
        std::stable_sort(reminders.begin(), reminders.end(), [](auto const& a, auto const& b) {
            return a.group != b.group ? a.group < b.group : a.date < b.date;
        });
        auto entries = NotificationEntries().Children();
        entries.Clear();
        NotificationBadge().Visibility(reminders.empty() ? Visibility::Collapsed : Visibility::Visible);
        NotificationCount().Text(reminders.size() > 99 ? L"99+" : std::to_wstring(reminders.size()));
        auto description = L"Notifications: " + std::to_wstring(reminders.size()) + L" local reminders";
        Automation::AutomationProperties::SetName(NotificationsButton(), description);
        ToolTipService::SetToolTip(NotificationsButton(), box_value(description));
        if (reminders.empty()) {
            entries.Append(label(L"You're all caught up on dated reminders.", 14));
            entries.Append(label(L"Set a Card's start or due date to see reminders here.", 14));
            return;
        }
        const std::wstring titles[]{L"Overdue", L"Due today", L"Starting today", L"Due in the next seven days"};
        int previous = -1;
        for (auto const& reminder : reminders) {
            if (reminder.group != previous) {
                entries.Append(heading(titles[reminder.group], 15));
                previous = reminder.group;
            }
            auto row = directoryEntry(reminder.title, reminder.date + L" · " + reminder.context);
            row.Click([this, boardId = reminder.boardId, listId = reminder.listId, cardId = reminder.cardId]
                      (auto const&, RoutedEventArgs const&) {
                NotificationsFlyout().Hide();
                showCard(boardId, listId, cardId);
            });
            entries.Append(row);
        }
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::prepareDirectoryView()
     *  @brief      Switches the shared Board area to vertical browsing and clears column caches
     */
    /**********************************************************************************************/
    void MainWindow::prepareDirectoryView()
    {
        BoardColumns().Children().Clear();
        m_cardLists.clear();
        m_cardItems.clear();
        m_emptyLabels.clear();
        m_cardCounts.clear();
        m_columns.clear();
        m_visibleColumnIndices.clear();
        BoardName().Text(currentBoard().title);
        BoardColumns().Orientation(Orientation::Vertical);
        BoardScroll().AllowDrop(false);
        BoardScroll().HorizontalScrollMode(ScrollMode::Disabled);
        BoardScroll().HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
        BoardScroll().VerticalScrollMode(ScrollMode::Enabled);
        BoardScroll().VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::showPlansView()
     *  @brief      Browses planning Lists and Boards using their existing workspace identities
     */
    /**********************************************************************************************/
    void MainWindow::showPlansView()
    {
        prepareDirectoryView();

        StackPanel directory;
        directory.MaxWidth(720);
        directory.Spacing(8);
        BoardColumns().Children().Append(directory);
        auto rows = directory.Children();
        rows.Append(heading(L"Plans", 24));

        auto const& board = currentBoard();
        rows.Append(heading(L"Lists in " + board.title, 16));

        StackPanel actions;
        actions.Orientation(Orientation::Horizontal);
        actions.Spacing(8);
        Button openBoard;
        openBoard.Content(box_value(L"Open Board"));
        openBoard.Click([this](auto const&, RoutedEventArgs const&) {
            m_planListId.clear();
            m_currentView = WorkspaceView::PlanLists;
            showCurrentView();
            BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
        });
        actions.Children().Append(openBoard);
        Button addList;
        addList.Content(box_value(L"+ Add a List"));
        addList.Click([this](auto const&, RoutedEventArgs const&) { createList(); });
        actions.Children().Append(addList);
        rows.Append(actions);

        auto const weekdays = demo::weekDayTitles(m_workspace.weekStartsOnSunday);
        auto const todayLists = demo::todayListTitles();
        bool hasPlanningLists = false;
        for (auto const& list : board.lists) {
            if (board.isWeekBoard && (std::find(weekdays.begin(), weekdays.end(), list.title) != weekdays.end()
                                     || std::find(todayLists.begin() + 1, todayLists.end(), list.title) != todayLists.end())) {
                continue;
            }

            hasPlanningLists = true;
            auto count = std::to_wstring(list.cards.size()) + (list.cards.size() == 1 ? L" Card" : L" Cards");
            auto entry = directoryEntry(list.title, count);
            entry.Click([this, id = list.id](auto const&, RoutedEventArgs const&) {
                m_planListId = id;
                m_currentView = WorkspaceView::PlanLists;
                showCurrentView();
                BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
            });
            rows.Append(entry);
        }

        if (!hasPlanningLists) {
            rows.Append(label(L"Add a List to start planning.", 14));
        }

        rows.Append(heading(L"Boards", 16));
        for (auto const& available : m_workspace.boards) {
            auto const selected = available.id == board.id;
            auto entry = directoryEntry(available.title, selected ? L"Current Board" : L"");
            entry.IsEnabled(!selected);
            entry.Click([this, id = available.id](auto const&, RoutedEventArgs const&) {
                selectBoard(id);
                BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
            });
            rows.Append(entry);
        }
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::showActivityView()
     *  @brief      Browses recently viewed and bookmarked Cards, due dates, labels, and changes
     */
    /**********************************************************************************************/
    void MainWindow::showActivityView()
    {
        prepareDirectoryView();

        StackPanel directory;
        directory.MaxWidth(720);
        directory.Spacing(8);
        BoardColumns().Children().Append(directory);
        auto rows = directory.Children();
        rows.Append(heading(L"Activity", 24));

        ComboBox filter;
        filter.Header(box_value(L"Show"));
        filter.Items().Append(box_value(L"Saved"));
        filter.Items().Append(box_value(L"Due soon"));
        filter.Items().Append(box_value(L"By label"));
        filter.Items().Append(box_value(L"Recent changes"));
        filter.SelectedIndex(static_cast<int32_t>(m_activityFilter));
        rows.Append(filter);

        StackPanel results;
        results.Spacing(8);
        rows.Append(results);

        auto render = [this, resultPanel = make_weak(results)] {
            auto panel = resultPanel.get();
            if (!panel) {
                return;
            }
            auto entries = panel.Children();
            entries.Clear();

            if (m_activityFilter == ActivityFilter::Changes) {
                if (m_workspace.activity.empty()) {
                    entries.Append(label(L"Your local changes will appear here.", 14));
                }

                for (auto const& change : m_workspace.activity) {
                    StackPanel content;
                    content.Spacing(4);
                    content.Children().Append(heading(change.description, 14));
                    content.Children().Append(label(change.timestamp, 12));
                    Border row;
                    row.Background(color(255, 253, 249));
                    row.CornerRadius(CornerRadius{8, 8, 8, 8});
                    row.Padding(Thickness{14, 9, 14, 9});
                    row.Child(content);
                    entries.Append(row);
                }
                return;
            }

            struct CardLocation
            {
                demo::Board const* board;
                demo::List const* list;
                demo::Card const* card;
            };

            std::vector<CardLocation> cards;
            for (auto const& board : m_workspace.boards) {
                for (auto const& list : board.lists) {
                    for (auto const& card : list.cards) {
                        cards.push_back({&board, &list, &card});
                    }
                }
            }

            auto appendCard = [this, entries](CardLocation const& location, std::wstring const& context = {}) {
                auto subtitle = location.board->title + L" / " + location.list->title;
                if (!context.empty()) {
                    subtitle += L" · " + context;
                }
                auto entry = directoryEntry(location.card->title, subtitle);
                entry.Click([this, boardId = location.board->id, listId = location.list->id, cardId = location.card->id]
                            (auto const&, RoutedEventArgs const&) { showCard(boardId, listId, cardId); });
                entries.Append(entry);
            };

            if (m_activityFilter == ActivityFilter::Labels) {
                std::map<std::wstring, std::vector<CardLocation>> byLabel;
                for (auto const& location : cards) {
                    for (auto const& name : location.card->labels) {
                        byLabel[name].push_back(location);
                    }
                }

                if (byLabel.empty()) {
                    entries.Append(label(L"No labeled Cards.", 14));
                }

                for (auto const& [name, matches] : byLabel) {
                    entries.Append(heading(name, 16));
                    for (auto const& match : matches) {
                        appendCard(match);
                    }
                }
                return;
            }

            if (m_activityFilter == ActivityFilter::DueSoon) {
                SYSTEMTIME today{};
                GetLocalTime(&today);
                auto const day = formatDate(today);
                auto const horizon = dateOffset(today, 7);
                auto firstExcluded = std::remove_if(cards.begin(), cards.end(), [&horizon](CardLocation const& location) {
                    auto due = location.card->due.substr(0, 10);
                    return !demo::isValidCalendarDate(due) || due >= horizon;
                });
                cards.erase(firstExcluded, cards.end());
                std::stable_sort(cards.begin(), cards.end(), [](CardLocation const& first, CardLocation const& second) {
                    return first.card->due < second.card->due;
                });

                if (cards.empty()) {
                    entries.Append(label(L"No Cards due in the next seven days or overdue.", 14));
                }

                for (auto const& match : cards) {
                    auto const due = match.card->due.substr(0, 10);
                    appendCard(match, (due < day ? L"Overdue " : due == day ? L"Due today · " : L"Due ") + due);
                }
                return;
            }

            entries.Append(heading(L"Recently viewed", 16));
            std::stable_sort(cards.begin(), cards.end(), [](CardLocation const& first, CardLocation const& second) {
                return first.card->lastViewed > second.card->lastViewed;
            });
            std::size_t recentCount = 0;
            for (auto const& match : cards) {
                if (match.card->lastViewed.empty() || recentCount == 20) {
                    break;
                }
                appendCard(match);
                ++recentCount;
            }
            if (recentCount == 0) {
                entries.Append(label(L"Open a Card to see it here.", 14));
            }

            entries.Append(heading(L"Bookmarked", 16));
            bool hasBookmarks = false;
            for (auto const& match : cards) {
                if (match.card->bookmarked) {
                    appendCard(match);
                    hasBookmarks = true;
                }
            }
            if (!hasBookmarks) {
                entries.Append(label(L"Bookmark a Card from its details to find it here.", 14));
            }
        };

        filter.SelectionChanged([this, render](auto const& sender, SelectionChangedEventArgs const&) {
            auto index = sender.template as<ComboBox>().SelectedIndex();
            if (index >= 0) {
                m_activityFilter = static_cast<ActivityFilter>(index);
                render();
            }
        });

        render();
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::toggleBookmark(std::wstring const&, std::wstring const&, std::wstring const&)
     *  @brief      Saves a Card's bookmark through the normal workspace transaction
     */
    /**********************************************************************************************/
    void MainWindow::toggleBookmark(std::wstring const& boardId, std::wstring const& listId, std::wstring const& cardId)
    {
        try {
            auto updated = m_workspace;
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
    /** @fcn        void MainWindow::createBoard()
     *  @brief      Prompts for a name and creates a new selected Board
     */
    /**********************************************************************************************/
    void MainWindow::createBoard()
    {
        showTextPrompt(L"Create a Board", L"Board name", L"", [this](std::wstring const& title) {
            auto updated = m_workspace;
            auto board   = demo::createBoard(title);

            updated.selectedBoardId = board.id;
            updated.boards.push_back(std::move(board));
            commitWorkspace(std::move(updated), L"Created Board: " + title);
        });
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::renameBoard()
     *  @brief      Prompts to rename the selected Board
     *  @details    Renaming a week Board opts it out of automatic week titles while retaining its
     *              week-Board identity
     */
    /**********************************************************************************************/
    void MainWindow::renameBoard()
    {
        auto const id = m_workspace.selectedBoardId;

        showTextPrompt(L"Rename Board", L"Board name", currentBoard().title, [this, id](std::wstring const& title) {
            auto updated = m_workspace;
            auto found   = std::find_if(updated.boards.begin(), updated.boards.end(), [&id](auto const& board) { return board.id == id; });

            if (found == updated.boards.end()) {
                throw std::logic_error("The Board could not be found.");
            }

            found->title              = title;
            found->followsCurrentWeek = false;
            commitWorkspace(std::move(updated), L"Renamed Board: " + title);
        });
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::deleteBoard()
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

        auto const id = m_workspace.selectedBoardId;
        ContentDialog dialog;

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Delete Board?"));
        dialog.PrimaryButtonText(L"Delete");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Close);

        StackPanel content;

        content.Spacing(12);
        content.Children().Append(
            label(L"Delete \"" + currentBoard().title + L"\" and all of its Lists, Cards, and Notes? This cannot be undone."));

        auto errorText = label(L"");

        errorText.Foreground(color(164, 52, 45));
        errorText.Visibility(Visibility::Collapsed);
        content.Children().Append(errorText);
        dialog.Content(content);
        dialog.PrimaryButtonClick([this, id, errorText](ContentDialog const&, ContentDialogButtonClickEventArgs const& args) {
            try {
                auto updated = m_workspace;
                auto title   = demo::deleteBoard(updated, id);

                commitWorkspace(std::move(updated), L"Deleted Board: " + title);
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
    /** @fcn        void MainWindow::createList()
     *  @brief      Prompts for a name and appends a new List to the selected Board
     */
    /**********************************************************************************************/
    void MainWindow::createList()
    {
        showTextPrompt(L"Add a List", L"List name", L"", [this](std::wstring const& title) {
            auto updated = m_workspace;

            selectedBoard(updated).lists.push_back(demo::createList(title));
            commitWorkspace(std::move(updated), L"Added List: " + title);
        });
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::renameList(std::wstring const& listId)
     *  @brief      Prompts to rename a List on the selected Board
     *
     *  @param    [in]  listId  stable ID of the List to rename
     */
    /**********************************************************************************************/
    void MainWindow::renameList(std::wstring const& listId)
    {
        auto const& lists = currentBoard().lists;

        auto found = std::find_if(lists.begin(), lists.end(), [&listId](auto const& list) { return list.id == listId; });

        if (found == lists.end()) {
            showError(L"The List could not be found.");

            return;
        }

        showTextPrompt(L"Rename List", L"List name", found->title, [this, listId](std::wstring const& title) {
            auto updated = m_workspace;

            auto& listsToUpdate = selectedBoard(updated).lists;

            auto list =
                std::find_if(listsToUpdate.begin(), listsToUpdate.end(), [&listId](auto const& value) { return value.id == listId; });

            if (list == listsToUpdate.end()) {
                throw std::logic_error("The List could not be found.");
            }

            list->title = title;
            commitWorkspace(std::move(updated), L"Renamed List: " + title);
        });
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::createCard(std::wstring const& listId)
     *  @brief      Prompts for a title and appends a new Card to a List
     *
     *  @param    [in]  listId  stable ID of the receiving List
     */
    /**********************************************************************************************/
    void MainWindow::createCard(std::wstring const& listId)
    {
        showTextPrompt(L"Add a Card", L"Card title", L"", [this, listId](std::wstring const& title) {
            auto updated = m_workspace;

            auto& lists = selectedBoard(updated).lists;

            auto list = std::find_if(lists.begin(), lists.end(), [&listId](auto const& value) { return value.id == listId; });

            if (list == lists.end()) {
                throw std::logic_error("The List could not be found.");
            }

            list->cards.push_back(demo::createCard(title, L""));
            commitWorkspace(std::move(updated), L"Added Card: " + title);
        });
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::editCard(std::wstring const& boardId, std::wstring const& listId,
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
        auto const& lists = boardById(m_workspace, boardId).lists;

        auto list = std::find_if(lists.begin(), lists.end(), [&listId](auto const& value) { return value.id == listId; });

        if (list == lists.end()) {
            showError(L"The List could not be found.");

            return;
        }

        auto card = std::find_if(list->cards.begin(), list->cards.end(), [&cardId](auto const& value) { return value.id == cardId; });

        if (card == list->cards.end()) {
            showError(L"The Card could not be found.");

            return;
        }

        ContentDialog dialog;

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Edit Card"));
        dialog.PrimaryButtonText(L"Save");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Primary);

        TextBox titleInput;

        titleInput.PlaceholderText(L"Card title");
        titleInput.Text(card->title);
        titleInput.MaxLength(120);

        TextBox startDateInput;

        startDateInput.PlaceholderText(L"YYYY-MM-DD");
        startDateInput.Text(dateInputValue(card->start));
        startDateInput.MaxLength(10);

        TextBox dueDateInput;

        dueDateInput.PlaceholderText(L"YYYY-MM-DD");
        dueDateInput.Text(dateInputValue(card->due));
        dueDateInput.MaxLength(10);

        TextBox notesInput;

        notesInput.PlaceholderText(L"Notes");
        notesInput.Text(card->description);
        notesInput.AcceptsReturn(true);
        notesInput.TextWrapping(TextWrapping::Wrap);
        notesInput.Height(150);
        notesInput.MaxLength(8000);

        TextBlock errorText;

        errorText.Foreground(color(164, 52, 45));
        errorText.TextWrapping(TextWrapping::Wrap);
        errorText.Visibility(Visibility::Collapsed);

        StackPanel content;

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
            auto title = trimmed(std::wstring(titleInput.Text()));

            if (title.empty()) {
                errorText.Text(L"Enter a title before saving.");
                errorText.Visibility(Visibility::Visible);
                args.Cancel(true);

                return;
            }

            auto startDate = trimmed(std::wstring(startDateInput.Text()));
            auto dueDate   = trimmed(std::wstring(dueDateInput.Text()));

            if ((!startDate.empty() && !demo::isValidCalendarDate(startDate))
                || (!dueDate.empty() && !demo::isValidCalendarDate(dueDate))) {
                errorText.Text(L"Use a valid date in YYYY-MM-DD format.");
                errorText.Visibility(Visibility::Visible);
                args.Cancel(true);

                return;
            }

            try {
                auto updated = m_workspace;

                auto& listsToUpdate = boardById(updated, boardId).lists;

                auto listToUpdate =
                    std::find_if(listsToUpdate.begin(), listsToUpdate.end(), [&listId](auto const& value) { return value.id == listId; });

                if (listToUpdate == listsToUpdate.end()) {
                    throw std::logic_error("The List could not be found.");
                }

                auto cardToUpdate = std::find_if(listToUpdate->cards.begin(), listToUpdate->cards.end(),
                                                 [&cardId](auto const& value) { return value.id == cardId; });

                if (cardToUpdate == listToUpdate->cards.end()) {
                    throw std::logic_error("The Card could not be found.");
                }

                auto activity = L"Edited Card: " + title;

                cardToUpdate->start       = updatedDateValue(cardToUpdate->start, startDate);
                cardToUpdate->due         = updatedDateValue(cardToUpdate->due, dueDate);
                cardToUpdate->title       = std::move(title);
                cardToUpdate->description = std::wstring(notesInput.Text());
                commitWorkspace(std::move(updated), std::move(activity));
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
    /** @fcn        void MainWindow::deleteCard(std::wstring const& boardId, std::wstring const& listId,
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
        auto const& board = boardById(m_workspace, boardId);

        auto list = std::find_if(board.lists.begin(), board.lists.end(), [&listId](auto const& value) { return value.id == listId; });

        if (list == board.lists.end()) {
            showError(L"The List could not be found.");

            return;
        }

        auto card = std::find_if(list->cards.begin(), list->cards.end(), [&cardId](auto const& value) { return value.id == cardId; });

        if (card == list->cards.end()) {
            showError(L"The Card could not be found.");

            return;
        }

        ContentDialog dialog;

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Delete Card?"));
        dialog.PrimaryButtonText(L"Delete");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Close);

        StackPanel content;

        content.Spacing(12);
        content.Children().Append(label(L"Delete \"" + card->title + L"\" and its Notes and checklist details? This cannot be undone."));

        auto errorText = label(L"");

        errorText.Foreground(color(164, 52, 45));
        errorText.Visibility(Visibility::Collapsed);
        content.Children().Append(errorText);
        dialog.Content(content);
        dialog.PrimaryButtonClick(
            [this, boardId, listId, cardId, errorText](ContentDialog const&, ContentDialogButtonClickEventArgs const& args) {
                try {
                    auto updated = m_workspace;
                    auto title   = demo::deleteCard(boardById(updated, boardId), listId, cardId);

                    commitWorkspace(std::move(updated), L"Deleted Card: " + title);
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
    /** @fcn        void MainWindow::showBoard()
     *  @brief      Renders the selected Board's Lists as columns for the current view
     *  @details    Builds a stable render order (every List gets a column; visibility selects the
     *              view): custom views show their saved Lists, Today shows the current weekday with
     *              the permanent Today Lists, Week shows the seven weekdays with dates, and Plans
     *              shows the remaining Lists. Wires List drag reordering (Plans), Card drag and
     *              drop, rename context menus, tooltips, and the + Add a List button, and notes
     *              any missing weekday Lists in Week
     */
    /**********************************************************************************************/
    void MainWindow::showBoard()
    {
        bool todayView  = m_currentView == WorkspaceView::Today;
        bool weekView   = m_currentView == WorkspaceView::Week;
        bool plansView  = m_currentView == WorkspaceView::PlanLists;
        bool allPlans   = plansView && m_planListId.empty();
        bool customView = m_currentView == WorkspaceView::Custom;

        auto const& board = currentBoard();

        auto weekdayTitles = demo::weekDayTitles(m_workspace.weekStartsOnSunday);
        auto todayTitles   = demo::todayListTitles();
        SYSTEMTIME today{};

        GetLocalTime(&today);
        todayTitles[0] = demo::currentDayTitle(today);

        std::vector<std::size_t> renderOrder;
        std::vector<bool> appended(board.lists.size());
        auto appendList = [&renderOrder, &appended](std::size_t index) {
            if (!appended[index]) {
                renderOrder.push_back(index);
                appended[index] = true;
            }
        };

        auto customIndices = customView ? demo::viewListIndices(board, m_customViewId) : std::vector<std::size_t>{};

        if (customView) {
            for (auto index : customIndices) {
                appendList(index);
            }
        } else if (todayView) {
            for (auto const& title : todayTitles) {
                for (std::size_t index = 0; index < board.lists.size(); ++index) {
                    if (board.lists[index].title == title) {
                        appendList(index);
                    }
                }
            }
        } else if (weekView) {
            for (auto const& weekday : weekdayTitles) {
                for (std::size_t index = 0; index < board.lists.size(); ++index) {
                    if (board.lists[index].title == weekday) {
                        appendList(index);
                    }
                }
            }
        } else {
            for (std::size_t index = 0; index < board.lists.size(); ++index) {
                auto const& title = board.lists[index].title;

                bool isWeekday = std::find(weekdayTitles.begin(), weekdayTitles.end(), title) != weekdayTitles.end();

                if (!board.isWeekBoard || (std::find(todayTitles.begin(), todayTitles.end(), title) == todayTitles.end() && !isWeekday)) {
                    appendList(index);
                }
            }
        }

        for (std::size_t index = 0; index < board.lists.size(); ++index) {
            appendList(index);
        }

        auto columns = BoardColumns().Children();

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
        BoardName().Text(board.title);
        BoardColumns().Orientation(Orientation::Horizontal);
        BoardScroll().AllowDrop(allPlans);
        BoardScroll().HorizontalScrollMode(ScrollMode::Enabled);
        BoardScroll().HorizontalScrollBarVisibility(ScrollBarVisibility::Visible);
        BoardScroll().VerticalScrollMode(ScrollMode::Disabled);
        BoardScroll().VerticalScrollBarVisibility(ScrollBarVisibility::Disabled);

        auto daysFromWeekStart =
            m_workspace.weekStartsOnSunday ? static_cast<int>(today.wDayOfWeek) : static_cast<int>((today.wDayOfWeek + 6) % 7);

        if (plansView) {
            Button back;
            back.Content(box_value(L"Back to Plans"));
            back.VerticalAlignment(VerticalAlignment::Top);
            back.Click([this](auto const&, RoutedEventArgs const&) {
                m_planListId.clear();
                m_currentView = WorkspaceView::Plans;
                showCurrentView();
                BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
            });
            columns.Append(back);
        }

        std::vector<bool> foundWeekdays(weekdayTitles.size());

        for (auto listIndex : renderOrder) {
            auto const& list = board.lists[listIndex];

            bool isTodayList = std::find(todayTitles.begin(), todayTitles.end(), list.title) != todayTitles.end();

            bool isDefaultTodayList = board.isWeekBoard && isTodayList && list.title != todayTitles[0];
            auto weekday            = std::find(weekdayTitles.begin(), weekdayTitles.end(), list.title);
            bool isWeekdayList      = weekday != weekdayTitles.end();
            bool isVisible          = customView ? std::find(customIndices.begin(), customIndices.end(), listIndex) != customIndices.end()
                                    : todayView  ? isTodayList
                                    : weekView   ? isWeekdayList
                                    : !m_planListId.empty() ? list.id == m_planListId
                                                            : !board.isWeekBoard || (!isTodayList && !isWeekdayList);

            if (isWeekdayList) {
                foundWeekdays[static_cast<std::size_t>(weekday - weekdayTitles.begin())] = true;
            }

            auto listId = list.id;
            Border column;

            column.Visibility(isVisible ? Visibility::Visible : Visibility::Collapsed);
            column.Width(260);
            column.MaxHeight((std::max)(160.0, BoardScroll().ActualHeight() - 24));
            column.VerticalAlignment(VerticalAlignment::Top);
            column.Background(color(242, 244, 241));
            column.BorderBrush(color(242, 244, 241));
            column.BorderThickness(Thickness{1, 1, 1, 1});
            column.CornerRadius(CornerRadius{12, 12, 12, 12});
            column.Padding(Thickness{10, 10, 10, 10});
            column.AllowDrop(true);

            Grid layout;
            RowDefinition headerRow;

            headerRow.Height(GridLengthHelper::Auto());
            layout.RowDefinitions().Append(headerRow);

            RowDefinition cardsRow;

            cardsRow.Height(GridLength{1, GridUnitType::Star});
            layout.RowDefinitions().Append(cardsRow);

            Grid listHeader;

            listHeader.Padding(Thickness{6, 3, 6, 12});
            listHeader.Background(color(242, 244, 241));
            listHeader.CanDrag(allPlans);
            ToolTipService::SetToolTip(listHeader, box_value(allPlans             ? L"Right-click to rename; drag to reorder this List"
                                                             : weekView           ? L"Cards for this weekday"
                                                             : isDefaultTodayList ? L"A permanent Today List"
                                                                                  : L"Right-click to rename this List"));

            if (!weekView && !isDefaultTodayList && !(board.isWeekBoard && isWeekdayList)) {
                MenuFlyout listMenu;
                MenuFlyoutItem renameListItem;

                renameListItem.Text(L"Rename List...");
                renameListItem.Click([this, listId](auto const&, RoutedEventArgs const&) { renameList(listId); });

                listMenu.Items().Append(renameListItem);
                listHeader.ContextFlyout(listMenu);
            }

            listHeader.DragStarting([this, listId](auto const&, DragStartingEventArgs const& args) {
                auto index = this->listIndex(listId);

                m_dragList = index;
                m_pendingListPosition.reset();
                args.Data().SetText(currentBoard().lists[index].title);
                args.Data().RequestedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
            });

            listHeader.DropCompleted([this](auto const&, DropCompletedEventArgs const&) { finishListDrag(); });

            ColumnDefinition titleColumn;

            titleColumn.Width(GridLength{1, GridUnitType::Star});
            listHeader.ColumnDefinitions().Append(titleColumn);

            ColumnDefinition countColumn;

            countColumn.Width(GridLengthHelper::Auto());
            listHeader.ColumnDefinitions().Append(countColumn);

            StackPanel titleContent;

            titleContent.Spacing(2);
            titleContent.Children().Append(heading(list.title, 15));

            if ((weekView || todayView) && isWeekdayList) {
                auto dayIndex  = static_cast<std::size_t>(weekday - weekdayTitles.begin());
                auto dayDate   = dateOffset(today, -daysFromWeekStart + static_cast<int>(dayIndex));
                auto dateLabel = label(dayDate, 11);

                dateLabel.Foreground(color(103, 116, 108));
                titleContent.Children().Append(dateLabel);
            }

            Grid::SetColumn(titleContent, 0);
            listHeader.Children().Append(titleContent);

            auto count = label(std::to_wstring(list.cards.size()), 12);

            count.HorizontalAlignment(HorizontalAlignment::Right);
            count.Foreground(color(103, 116, 108));
            Grid::SetColumn(count, 1);
            listHeader.Children().Append(count);
            layout.Children().Append(listHeader);

            ScrollViewer scroll;

            scroll.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
            scroll.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
            Grid::SetRow(scroll, 1);

            StackPanel cardArea;
            ListView cards;

            cards.CanDragItems(true);
            cards.IsItemClickEnabled(true);
            cards.SelectionMode(ListViewSelectionMode::None);
            ScrollViewer::SetVerticalScrollMode(cards, ScrollMode::Disabled);
            ScrollViewer::SetVerticalScrollBarVisibility(cards, ScrollBarVisibility::Disabled);

            auto emptyLabel = label(L"No cards in this List yet.", 13);

            cardArea.Children().Append(cards);
            cardArea.Children().Append(emptyLabel);

            Button addCard;

            addCard.HorizontalAlignment(HorizontalAlignment::Stretch);
            addCard.Content(label(L"+ Add a Card", 13));
            addCard.Background(color(255, 253, 249));
            addCard.BorderBrush(color(222, 227, 221));
            addCard.BorderThickness(Thickness{1, 1, 1, 1});
            addCard.CornerRadius(CornerRadius{8, 8, 8, 8});
            addCard.Click([this, listId](auto const&, RoutedEventArgs const&) { createCard(listId); });

            cardArea.Children().Append(addCard);
            m_cardLists[listIndex]   = cards;
            m_emptyLabels[listIndex] = emptyLabel;
            m_cardCounts[listIndex]  = count;
            m_columns[listIndex]     = column;

            if (isVisible) {
                m_visibleColumnIndices.push_back(listIndex);
            }

            showCards(listIndex);

            auto boardId = currentBoard().id;

            cards.ItemClick([this, boardId, listId](auto const&, ItemClickEventArgs const& args) {
                auto item         = args.ClickedItem().as<StackPanel>();
                auto listPosition = this->listIndex(listId);
                auto cardPosition = unbox_value<uint32_t>(item.Tag());

                auto const& card = currentBoard().lists.at(listPosition).cards.at(cardPosition);
                showCard(boardId, listId, card.id);
            });

            cards.DragItemsStarting([this, listId](auto const&, DragItemsStartingEventArgs const& args) {
                auto item      = args.Items().GetAt(0).as<StackPanel>();
                auto cardIndex = unbox_value<uint32_t>(item.Tag());
                auto listIndex = this->listIndex(listId);

                m_dragSource = DragSource{listIndex, cardIndex};
                m_pendingMove.reset();
                args.Data().SetText(currentBoard().lists.at(listIndex).cards.at(cardIndex).id);
                args.Data().RequestedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
            });

            cards.DragItemsCompleted([this](auto const&, DragItemsCompletedEventArgs const&) {
                m_dragSource.reset();

                for (std::size_t index = 0; index < m_columns.size(); ++index) {
                    showDropPosition(index, std::nullopt);
                }

                if (m_pendingMove) {
                    auto move = *m_pendingMove;

                    m_pendingMove.reset();

                    try {
                        auto updated = m_workspace;

                        if (demo::moveCard(selectedBoard(updated), move.source.list, move.source.card, move.targetList, move.position)) {
                            commitWorkspace(std::move(updated), L"Moved a Card");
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

                auto listIndex = this->listIndex(listId);
                auto position  = dropIndex(listIndex, args);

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

                auto listIndex = this->listIndex(listId);

                m_pendingMove = PendingMove{*m_dragSource, listIndex, dropIndex(listIndex, args)};
                showDropPosition(listIndex, std::nullopt);
                args.AcceptedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
                args.Handled(true);
            });

            columns.Append(column);
        }

        if (weekView && std::find(foundWeekdays.begin(), foundWeekdays.end(), false) != foundWeekdays.end()) {
            std::wstring missing = L"Add the missing weekday Lists from Plans: ";
            bool first           = true;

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

        Button addList;

        addList.Width(260);
        addList.MinHeight(52);
        addList.HorizontalAlignment(HorizontalAlignment::Left);
        addList.VerticalAlignment(VerticalAlignment::Top);
        addList.Content(label(L"+ Add a List", 14));
        addList.Background(color(255, 253, 249));
        addList.BorderBrush(color(222, 227, 221));
        addList.BorderThickness(Thickness{1, 1, 1, 1});
        addList.CornerRadius(CornerRadius{10, 10, 10, 10});
        addList.Click([this](auto const&, RoutedEventArgs const&) { createList(); });
        addList.Visibility(allPlans ? Visibility::Visible : Visibility::Collapsed);
        columns.Append(addList);
    }

    /**********************************************************************************************/
    /** @fcn        std::size_t MainWindow::listIndex(std::wstring const& id) const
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
        auto const& lists = currentBoard().lists;

        auto found = std::find_if(lists.begin(), lists.end(), [&id](auto const& list) { return list.id == id; });

        if (found == lists.end()) {
            throw std::logic_error("List not found in the demo Board.");
        }

        return static_cast<std::size_t>(found - lists.begin());
    }

    /**********************************************************************************************/
    /** @fcn        std::size_t MainWindow::listDropIndex(DragEventArgs const& args)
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
        auto panel = BoardColumns();
        auto x     = args.GetPosition(panel).X;

        for (auto index : m_visibleColumnIndices) {
            auto const& column = m_columns.at(index);

            auto left = column.TransformToVisual(panel).TransformPoint({0, 0}).X;

            if (x < left + column.ActualWidth() / 2) {
                return index;
            }
        }

        return m_visibleColumnIndices.empty() ? 0 : m_visibleColumnIndices.back() + 1;
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::showListDropPosition(std::optional<std::size_t> position)
     *  @brief      Highlights the pending List drop position with a column edge accent
     *
     *  @param    [in]  position    insertion index to highlight, or nullopt to clear
     */
    /**********************************************************************************************/
    void MainWindow::showListDropPosition(std::optional<std::size_t> position)
    {
        for (std::size_t index = 0; index < m_columns.size(); ++index) {
            bool before = position && *position == index;
            bool after  = position && !m_visibleColumnIndices.empty() && *position == m_visibleColumnIndices.back() + 1
                       && index == m_visibleColumnIndices.back();
            m_columns[index].BorderBrush(before || after ? color(49, 95, 84) : color(242, 244, 241));
            m_columns[index].BorderThickness(Thickness{before ? 4.0 : 1.0, 1, after ? 4.0 : 1.0, 1});
        }
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::finishListDrag()
     *  @brief      Completes a List drag by applying the pending reorder
     *  @details    Clears the drop highlight, commits the move through demo::moveList when a drop
     *              position was recorded, and resets the drag state; failures re-render and report
     */
    /**********************************************************************************************/
    void MainWindow::finishListDrag()
    {
        showListDropPosition(std::nullopt);

        if (m_dragList && m_pendingListPosition) {
            auto source   = *m_dragList;
            auto position = *m_pendingListPosition;

            try {
                auto updated = m_workspace;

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
    /** @fcn        void MainWindow::showCards(std::size_t listIndex)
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
        auto const& list = currentBoard().lists.at(listIndex);

        auto items = m_cardLists.at(listIndex).Items();

        items.Clear();
        auto& cardItems = m_cardItems.at(listIndex);
        cardItems.clear();
        m_cardCounts.at(listIndex).Text(std::to_wstring(list.cards.size()));
        m_emptyLabels.at(listIndex).Visibility(list.cards.empty() ? Visibility::Visible : Visibility::Collapsed);

        for (std::size_t cardIndex = 0; cardIndex < list.cards.size(); ++cardIndex) {
            auto const& card = list.cards[cardIndex];

            ListViewItem button;

            button.HorizontalAlignment(HorizontalAlignment::Stretch);
            button.HorizontalContentAlignment(HorizontalAlignment::Stretch);
            button.Padding(Thickness{12, 11, 12, 11});
            button.Margin(Thickness{0, 0, 0, 7});
            button.CornerRadius(CornerRadius{8, 8, 8, 8});
            button.Background(color(255, 255, 253));
            button.BorderBrush(color(222, 227, 221));
            button.BorderThickness(Thickness{1, 1, 1, 1});
            Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(button, card.title);

            StackPanel cardContent;

            cardContent.Tag(box_value(static_cast<uint32_t>(cardIndex)));
            cardContent.Spacing(6);

            auto cardTitle = label(card.title, 14);

            cardTitle.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
            cardContent.Children().Append(cardTitle);

            auto summary = cardSummary(card);

            if (!summary.empty()) {
                auto metadata = label(summary, 12);

                metadata.Foreground(color(101, 115, 106));
                cardContent.Children().Append(metadata);
            }

            button.Content(cardContent);

            MenuFlyout moveMenu;
            auto boardId      = currentBoard().id;
            auto sourceListId = list.id;
            auto cardId       = card.id;
            MenuFlyoutItem deleteItem;

            deleteItem.Text(L"Delete Card...");
            deleteItem.Click(
                [this, boardId, sourceListId, cardId](auto const&, RoutedEventArgs const&) { deleteCard(boardId, sourceListId, cardId); });

            moveMenu.Items().Append(deleteItem);
            moveMenu.Items().Append(MenuFlyoutSeparator());

            for (auto const& targetList : currentBoard().lists) {
                if (targetList.id == sourceListId) {
                    continue;
                }

                MenuFlyoutItem moveItem;

                moveItem.Text(L"Move to " + targetList.title);

                auto targetListId = targetList.id;

                moveItem.Click([this, boardId, sourceListId, targetListId, cardId](auto const&, RoutedEventArgs const&) {
                    try {
                        auto updated = m_workspace;

                        auto& board = boardById(updated, boardId);

                        auto findListIndex = [&board](std::wstring const& id) {
                            auto found =
                                std::find_if(board.lists.begin(), board.lists.end(), [&id](auto const& value) { return value.id == id; });

                            if (found == board.lists.end()) {
                                throw std::logic_error("The List could not be found.");
                            }

                            return static_cast<std::size_t>(found - board.lists.begin());
                        };

                        auto sourceIndex = findListIndex(sourceListId);
                        auto targetIndex = findListIndex(targetListId);

                        auto& sourceCards = board.lists.at(sourceIndex).cards;

                        auto foundCard = std::find_if(sourceCards.begin(), sourceCards.end(),
                                                      [&cardId](auto const& value) { return value.id == cardId; });

                        if (foundCard == sourceCards.end()) {
                            throw std::logic_error("The Card could not be found.");
                        }

                        auto cardIndex        = static_cast<std::size_t>(foundCard - sourceCards.begin());
                        auto destinationTitle = board.lists.at(targetIndex).title;

                        if (demo::moveCard(board, sourceIndex, cardIndex, targetIndex, board.lists.at(targetIndex).cards.size())) {
                            commitWorkspace(std::move(updated), L"Moved Card to " + destinationTitle);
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
    /** @fcn        std::size_t MainWindow::dropIndex(std::size_t listIndex, DragEventArgs const& args)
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
        auto panel       = m_cardLists.at(listIndex);
        auto y           = args.GetPosition(panel).Y;
        auto const count = currentBoard().lists.at(listIndex).cards.size();

        for (std::size_t index = 0; index < count; ++index) {
            auto button = m_cardItems.at(listIndex).at(index);
            auto top    = button.TransformToVisual(panel).TransformPoint({0, 0}).Y;

            if (y < top + button.ActualHeight() / 2) {
                return index;
            }
        }

        return count;
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::showDropPosition(std::size_t listIndex,
     *                                                std::optional<std::size_t> position)
     *  @brief      Highlights the pending Card drop position within a List column
     *
     *  @param    [in]  listIndex   index of the List being targeted
     *  @param    [in]  position    insertion index to highlight, or nullopt to clear
     */
    /**********************************************************************************************/
    void MainWindow::showDropPosition(std::size_t listIndex, std::optional<std::size_t> position)
    {
        auto count = currentBoard().lists.at(listIndex).cards.size();

        m_columns.at(listIndex).BorderBrush(position ? color(49, 95, 84) : color(242, 244, 241));

        for (std::size_t index = 0; index < count; ++index) {
            auto button = m_cardItems.at(listIndex).at(index);
            bool before = position && *position == index;
            bool after  = position && *position == count && index + 1 == count;

            button.BorderBrush(before || after ? color(49, 95, 84) : color(222, 227, 221));
            button.BorderThickness(Thickness{1, before ? 3.0 : 1.0, 1, after ? 3.0 : 1.0});
        }
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::Board_SizeChanged(IInspectable const&, SizeChangedEventArgs const& args)
     *  @brief      Keeps List columns sized to the Board area as the window resizes
     *  @details    Applies only to the column-based views; Activity manages its own layout
     *
     *  @param    [in]  args    size-changed event carrying the new Board area height
     */
    /**********************************************************************************************/
    void MainWindow::Board_SizeChanged(Windows::Foundation::IInspectable const&, SizeChangedEventArgs const& args)
    {
        if (!m_loaded
            || (m_currentView != WorkspaceView::MyDay && m_currentView != WorkspaceView::PlanLists && m_currentView != WorkspaceView::Today && m_currentView != WorkspaceView::Week
                && m_currentView != WorkspaceView::Custom)) {
            return;
        }

        auto height = (std::max)(160.0, static_cast<double>(args.NewSize().Height) - 24);

        for (auto const& child : BoardColumns().Children()) {
            if (auto column = child.try_as<Border>()) {
                column.MaxHeight(height);
            }
        }
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::showCard(std::wstring const& boardId, std::wstring const& listId,
     *                                        std::wstring const& cardId)
     *  @brief      Shows the read-only Card details dialog
     *  @details    Displays the owning List badge, Notes, read-only checklists with progress bars,
     *              the Comments placeholder, start/due dates, location, and labels; the layout
     *              adapts to narrow windows, and the Edit button opens editCard() on close
     *
     *  @param    [in]  boardId  ID of the Board owning the Card
     *  @param    [in]  listId   ID of the List holding the Card
     *  @param    [in]  cardId   ID of the Card to show
     */
    /**********************************************************************************************/
    void MainWindow::showCard(std::wstring const& boardId, std::wstring const& listId, std::wstring const& cardId)
    {
        auto const& board = boardById(m_workspace, boardId);

        auto listPosition =
            std::find_if(board.lists.begin(), board.lists.end(), [&listId](auto const& value) { return value.id == listId; });

        if (listPosition == board.lists.end()) {
            showError(L"The List could not be found.");

            return;
        }

        auto cardPosition = std::find_if(listPosition->cards.begin(), listPosition->cards.end(),
                                         [&cardId](auto const& value) { return value.id == cardId; });

        if (cardPosition == listPosition->cards.end()) {
            showError(L"The Card could not be found.");

            return;
        }

        auto const& list = *listPosition;
        auto const& card = *cardPosition;

        ContentDialog dialog;

        dialog.XamlRoot(Root().XamlRoot());
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(dialog, card.title);
        dialog.PrimaryButtonText(L"Edit");
        dialog.SecondaryButtonText(card.bookmarked ? L"Remove bookmark" : L"Bookmark");
        dialog.CloseButtonText(L"Close");

        auto dialogWidth = (std::min)(960.0, (std::max)(320.0, Root().ActualWidth() - 48));

        dialog.Resources().Insert(box_value(L"ContentDialogMaxWidth"), box_value(dialogWidth));

        StackPanel titleArea;

        titleArea.Spacing(14);

        Border listBadge;

        listBadge.Background(color(234, 239, 234));
        listBadge.CornerRadius(CornerRadius{5, 5, 5, 5});
        listBadge.Padding(Thickness{9, 5, 9, 5});
        listBadge.HorizontalAlignment(HorizontalAlignment::Left);

        auto listName = label(L"In " + list.title, 12);

        listName.Foreground(color(66, 87, 76));
        listBadge.Child(listName);
        titleArea.Children().Append(listBadge);
        titleArea.Children().Append(heading(card.title, 23));
        dialog.Title(titleArea);

        Grid details;

        details.ColumnSpacing(20);
        details.RowSpacing(20);

        bool compact = dialogWidth < 640;

        if (compact) {
            RowDefinition mainRow;

            mainRow.Height(GridLengthHelper::Auto());
            details.RowDefinitions().Append(mainRow);

            RowDefinition sideRow;

            sideRow.Height(GridLengthHelper::Auto());
            details.RowDefinitions().Append(sideRow);
        } else {
            ColumnDefinition mainColumn;

            mainColumn.Width(GridLength{2, GridUnitType::Star});
            details.ColumnDefinitions().Append(mainColumn);

            ColumnDefinition sideColumn;

            sideColumn.Width(GridLength{1.4, GridUnitType::Star});
            details.ColumnDefinitions().Append(sideColumn);
        }

        StackPanel main;

        main.Spacing(24);

        StackPanel description;

        description.Spacing(10);
        description.Children().Append(sectionHeading(L"≡", L"Notes"));

        auto descriptionText = label(card.description.empty() ? L"No notes yet." : card.description, 14);
        descriptionText.Margin(Thickness{28, 0, 0, 0});
        description.Children().Append(descriptionText);
        main.Children().Append(description);

        for (auto const& checklist : card.checklists) {
            StackPanel section;

            section.Spacing(9);
            section.Children().Append(sectionHeading(L"☑", checklist.title));

            std::size_t completed = 0;

            for (auto const& item : checklist.items) {
                if (item.completed) {
                    ++completed;
                }
            }

            auto percent = checklist.items.empty() ? 0.0 : 100.0 * static_cast<double>(completed) / checklist.items.size();

            Grid progressRow;
            ColumnDefinition percentColumn;

            percentColumn.Width(GridLength{38, GridUnitType::Pixel});
            progressRow.ColumnDefinitions().Append(percentColumn);

            ColumnDefinition barColumn;

            barColumn.Width(GridLength{1, GridUnitType::Star});
            progressRow.ColumnDefinitions().Append(barColumn);

            auto percentText = label(std::to_wstring(static_cast<int>(percent)) + L"%", 12);

            percentText.Foreground(color(103, 116, 108));
            progressRow.Children().Append(percentText);

            Border track;

            track.Background(color(224, 229, 224));
            track.CornerRadius(CornerRadius{3, 3, 3, 3});
            track.Height(6);
            track.VerticalAlignment(VerticalAlignment::Center);
            Grid::SetColumn(track, 1);
            progressRow.Children().Append(track);

            ProgressBar progress;

            progress.Minimum(0);
            progress.Maximum(100);
            progress.Value(percent);
            progress.Height(6);
            progress.VerticalAlignment(VerticalAlignment::Center);
            progress.Foreground(color(69, 137, 103));
            Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(progress, checklist.title + L" progress");
            Grid::SetColumn(progress, 1);
            progressRow.Children().Append(progress);
            section.Children().Append(progressRow);

            for (auto const& item : checklist.items) {
                CheckBox check;

                check.IsChecked(box_value(item.completed).as<Windows::Foundation::IReference<bool>>());
                check.IsEnabled(false);
                check.Margin(Thickness{22, 0, 0, 0});

                StackPanel itemContent;

                itemContent.Spacing(2);
                itemContent.Children().Append(label(item.title, 14));

                if (item.kind != L"Action") {
                    auto kind = label(item.kind, 11);

                    kind.Foreground(color(103, 116, 108));
                    itemContent.Children().Append(kind);
                }

                check.Content(itemContent);
                Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(check, item.title + L" (" + item.kind + L")");
                section.Children().Append(check);
            }

            main.Children().Append(section);
        }

        if (compact) {
            details.Children().Append(main);
        } else {
            ScrollViewer mainScroll;

            mainScroll.VerticalScrollMode(ScrollMode::Enabled);
            mainScroll.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
            mainScroll.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
            mainScroll.IsTabStop(true);
            mainScroll.MaxHeight((std::min)(500.0, (std::max)(120.0, Root().ActualHeight() - 280)));
            mainScroll.Content(main);
            details.Children().Append(mainScroll);
        }

        Border sidebar;

        sidebar.Background(color(240, 242, 240));
        sidebar.CornerRadius(CornerRadius{8, 8, 8, 8});
        sidebar.Padding(Thickness{18, 18, 18, 18});

        if (compact) {
            Grid::SetRow(sidebar, 1);
        } else {
            Grid::SetColumn(sidebar, 1);
        }

        StackPanel info;

        info.Spacing(18);

        StackPanel activity;

        activity.Spacing(10);
        activity.Children().Append(sectionHeading(L"▤", L"Comments"));

        auto activityText = label(L"Comments are not available. Recent local changes are shown "
                                  L"in the Activity view.",
                                  13);
        activityText.Foreground(color(103, 116, 108));
        activityText.Margin(Thickness{28, 0, 0, 0});
        activity.Children().Append(activityText);
        info.Children().Append(activity);

        StackPanel metadata;

        metadata.Spacing(12);
        metadata.Children().Append(heading(L"Card details", 15));
        addDetail(metadata, L"Start", card.start.empty() ? L"Not scheduled" : card.start);
        addDetail(metadata, L"Due", card.due.empty() ? L"No due date" : card.due);

        if (!card.location.empty()) {
            addDetail(metadata, L"Place", card.location);
        }

        if (!card.labels.empty()) {
            metadata.Children().Append(heading(L"Labels", 12));

            for (auto const& name : card.labels) {
                Border badge;

                badge.Background(color(218, 234, 221));
                badge.CornerRadius(CornerRadius{5, 5, 5, 5});
                badge.Padding(Thickness{9, 5, 9, 5});
                badge.HorizontalAlignment(HorizontalAlignment::Left);
                badge.Child(heading(name, 12));
                metadata.Children().Append(badge);
            }
        }

        info.Children().Append(metadata);
        info.Children().Append(label(L"Saved locally on this PC", 12));
        sidebar.Child(info);
        details.Children().Append(sidebar);

        ScrollViewer scroll;

        scroll.VerticalScrollMode(ScrollMode::Enabled);
        scroll.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
        scroll.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
        scroll.IsTabStop(true);
        scroll.MaxHeight((std::min)(550.0, (std::max)(160.0, Root().ActualHeight() - 240)));
        scroll.Width(dialogWidth - 96);
        scroll.Content(details);
        dialog.Content(scroll);

        auto const viewedAt = localTimestamp();
        if (card.lastViewed != viewedAt) {
            try {
                auto updated = m_workspace;
                auto& liveCard = workspaceCard(m_workspace, boardId, listId, cardId);
                auto& savedCard = workspaceCard(updated, boardId, listId, cardId);
                savedCard.lastViewed = viewedAt;
                demo::saveWorkspaceStore(m_workspacePath, updated);
                liveCard.lastViewed.swap(savedCard.lastViewed);
            } catch (hresult_error const&) {
                info.Children().Append(label(L"This visit could not be saved to Activity.", 12));
            } catch (std::exception const&) {
                info.Children().Append(label(L"This visit could not be saved to Activity.", 12));
            }
        }

        auto operation = dialog.ShowAsync();

        operation.Completed([weak = get_weak(), boardId, listId, cardId](auto const& result, Windows::Foundation::AsyncStatus status) {
            auto self = weak.get();
            if (!self || status != Windows::Foundation::AsyncStatus::Completed) {
                return;
            }
            auto action = result.GetResults();
            if (action == ContentDialogResult::Secondary) {
                self->toggleBookmark(boardId, listId, cardId);
                return;
            }
            if (self->m_currentView == WorkspaceView::Activity && self->m_activityFilter == ActivityFilter::Saved) {
                self->showActivityView();
            }
            if (action == ContentDialogResult::Primary) {
                self->editCard(boardId, listId, cardId);
            }
        });
    }
}
