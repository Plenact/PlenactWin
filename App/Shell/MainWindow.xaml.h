/**************************************************************************************************/
/** @file       MainWindow.xaml.h
 *  @brief      MainWindow.xaml.cpp interface API
 *  @details    Main Plenact window declaration over the generated MainWindowT projection base:
 *              event handlers for the XAML markup, workspace state, and rendering helpers
 */
/**************************************************************************************************/
#pragma once
#include <map>

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

//Project Includes
#include "MainWindow.g.h"
#include "DemoWorkspace.h"
#include "../Presentation/ViewFilters.h"

//Library Includes
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Xaml.Media.Animation.h>

//Standard Library Includes
#include <atomic>
#include <memory>
#include <functional>
#include <optional>
#include <string_view>


//************************************************************************************************//
//                                       CLASS DECLARATIONS                                       //
//************************************************************************************************//

/**************************************************************************************************/
/** @namespace  winrt::Plenact::implementation
 *  @brief      Desktop window declarations and shared state
 *  @details    Declares MainWindow handlers, model state, and collaborators used across the Shell and feature implementations.
 */
/**************************************************************************************************/

namespace winrt::Plenact::implementation
{
    /********************************************************************************************/
    /** @struct        MainWindow
     *  @brief      Owns desktop navigation, editors, rendering, and the local workspace
     */
    /********************************************************************************************/
    struct MainWindow : MainWindowT<MainWindow>
    {
        //Event Handlers
        void Root_Loaded(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void Board_SizeChanged(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::SizeChangedEventArgs const&);

        void Exit_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void ShowSystemStatus_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void AccountSettings_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void ProfilePortrait_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void updateProfileLayout(bool expanded);
        void updateProfilePortrait();

        void ShowDemoHelp_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void ShowAbout_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void BoardPickerButton_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void HeaderCreate_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void HeaderSecondary_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void HeaderLatest_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void updateHeaderActions();
        void showHeaderFilters();
        void showHeaderCardDialog();
        void showLibraryExamplePicker();
        void goToTodayColumn();
        demo::ui::CardFilter m_boardFilter;   /* Session-only planning criteria, reset on Board changes. */
        demo::ui::CardFilter m_libraryFilter; /* Independent session-only Library Card criteria. */
        std::wstring m_catalogQuery;          /* Template and example title search. */
        int m_activityCategory = 0;           /* Zero includes all change kinds; other values select a recorded verb group. */

        void Search_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void LibrarySection_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void LibrarySearch_Changed(winrt::Windows::Foundation::IInspectable const&,
                                   winrt::Microsoft::UI::Xaml::Controls::TextChangedEventArgs const&);

        void LibraryKind_Changed(winrt::Windows::Foundation::IInspectable const&,
                                 winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);

        void WeekStartsMonday_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void WeekStartsSunday_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void MyDay_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void ToggleNavigation_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void Today_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void DesktopNavigation_ItemInvoked(winrt::Microsoft::UI::Xaml::Controls::NavigationView const&,
                                           winrt::Microsoft::UI::Xaml::Controls::NavigationViewItemInvokedEventArgs const&);

        void Week_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void Plans_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void Activity_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        void AddView_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:


        //Private Types
        /********************************************************************************************/
        /** @enum        WorkspaceView
         *  @brief      Identifies the current desktop navigation surface
         */
        /********************************************************************************************/
        enum class WorkspaceView
        {
            MyDay,
            Today,
            Week,
            Plans,
            PlanLists,
            Activity,
            Library,
            Custom
        };


        /********************************************************************************************/
        /** @enum        LibrarySection
         *  @brief      Identifies the selected workspace-wide Library category
         */
        /********************************************************************************************/
        enum class LibrarySection
        {
            Content,
            Templates,
            Examples,
            Data
        };


        LibrarySection m_librarySection = LibrarySection::Content; /* Retained library Section state owned by the desktop window */


        //Workspace State
        demo::Workspace m_workspace;                        /* live workspace model mirrored to disk */
        std::wstring m_workspacePath;                       /* save location under %LOCALAPPDATA%\Plenact */
        WorkspaceView m_currentView = WorkspaceView::MyDay; /* navigation view currently shown */
        bool m_loaded               = false;                /* guards one-time Root_Loaded initialization */
        std::wstring m_displayedDate;                       /* date last rendered, for day-change detection */
        std::wstring m_planListId;                          /* focused Plans List, empty for all Lists */
        bool m_activityAllBoards = false;                   /* Timeline scope defaults to the currently selected Board. */
        std::wstring m_customViewId;                        /* ID of the active custom view, when any */
        std::wstring m_viewBoardId;                         /* Board the navigation state belongs to */

        winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_sloganTimer{nullptr}; /* minute timer for slogans and week titles */

        bool m_boardTitleHovered = false; /* Pointer hover state; the Button hit area never moves. */
        bool m_boardTitlePressed = false; /* Physical pointer or keyboard activation currently held. */

        winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_boardTitleAnimation{nullptr}; /* Interruptible content-only motion. */

        bool m_addViewHovered    = false; /* Retained add View Hovered state owned by the desktop window */
        bool m_addViewDialogOpen = false; /* Retained add View Dialog Open state owned by the desktop window */

        winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_addViewAnimation{nullptr};

        //Header Refresh
        void updateSlogan();
        void applyAppearance(demo::DailyAppearance const& settings, int previewIndex = -1);
        bool m_appearancePreview = false; /* Keep an explicit settings preview until the dialog closes. */
        std::wstring m_appearanceKey;     /* Last applied palette and wording, avoiding redundant animations. */

        winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_moodAnimation{nullptr}; /* Current background transition. */
        void updateNotifications();
        void updateWeekTitle();


        //Drag & Drop State
        /********************************************************************************************/
        /** @struct        DragSource
         *  @brief      Retains the List and Card indexes captured when a drag begins
         */
        /********************************************************************************************/
        struct DragSource
        {
            std::size_t list; /* index of the List the Card is dragged from */
            std::size_t card; /* index of the Card within that List */
        };


        std::optional<DragSource> m_dragSource; /* active Card drag, when any */


        /********************************************************************************************/
        /** @struct        PendingMove
         *  @brief      Retains the source and destination of a deferred Card move
         */
        /********************************************************************************************/
        struct PendingMove
        {
            DragSource source;      /* Card being moved */
            std::size_t targetList; /* destination List index */
            std::size_t position;   /* insertion index within the target List */
        };


        std::optional<PendingMove> m_pendingMove;         /* Card drop awaiting completion */
        std::optional<std::size_t> m_dragList;            /* index of the List being dragged, when any */
        std::optional<std::size_t> m_pendingListPosition; /* List drop position awaiting completion */

        //UI Element Caches
        std::vector<winrt::Microsoft::UI::Xaml::Controls::ListView> m_cardLists;                  /* Card list control per List column */
        std::vector<std::vector<winrt::Microsoft::UI::Xaml::Controls::ListViewItem>> m_cardItems; /* rendered Card items per List */
        std::vector<winrt::Microsoft::UI::Xaml::Controls::TextBlock> m_emptyLabels;               /* per-List empty placeholder labels */
        std::vector<winrt::Microsoft::UI::Xaml::Controls::TextBlock> m_cardCounts;                /* per-List Card count labels */
        std::vector<winrt::Microsoft::UI::Xaml::Controls::Border> m_columns;                      /* rendered column container per List */
        std::vector<std::size_t> m_visibleColumnIndices; /* List indices visible in the current view */

        winrt::Microsoft::UI::Xaml::Controls::MenuFlyout m_boardPickerFlyout{nullptr}; /* header Board picker flyout */

        //Board Access
        demo::Board& currentBoard();
        demo::Board const& currentBoard() const;

        //Workspace & Navigation Helpers
        void commitWorkspace(demo::Workspace workspace, std::wstring activity = {}, std::vector<std::wstring> activityBoards = {});
        void updateBoardsMenu();
        void selectBoard(std::wstring const& id);
        void showBoardPicker();
        void updateWeekStartMenu();
        void setWeekStart(bool sunday);
        //Dialogs
        void showTextPrompt(std::wstring title, std::wstring placeholder, std::wstring initialValue,
                            std::function<void(std::wstring const&)> const& save);

        void showError(std::wstring const& message);

        //View Presentation
        void showCurrentView(bool reuseDayBoard = false);
        std::wstring m_renderedDayBoardId; /* Day controls eligible for reuse under My day; cleared on data or layout changes. */
        std::wstring m_renderedDayDate;    /* Local calendar day represented by those controls. */

        void prepareDirectoryView();
        void updateAddViewButton();
        void animateBoardTitle(double offset, int durationMs = 150);
        void showMyDayView();
        void startMyDayStartupPresentation();
        winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_myDayStartupOpeningTimer{

            nullptr}; /* Startup-only opening delay, cancelled by input or navigation. */
        void startMyDayStartupDismissal();
        void cancelMyDayStartupDismissal();
        /* One-shot startup preview timer; cleared permanently by input or navigation. */
        winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_myDayStartupTimer{nullptr};
        void dismissMyDay();
        void hideMyDaySheet();
        void updateMyDayHeight();
        void resizeMyDay(double height, bool save);
        bool m_myDayClosing = false; /* Retained my Day Closing state owned by the desktop window */

        winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_myDayDismissAnimation{nullptr};
        winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_myDayAnimation{nullptr};
        void editDailyPlan();
        void openWeeklyPlanning(bool week);
        void showActivityView();
        void openLibrary();
        void showLibraryView();
        void openLibraryLocation(std::wstring const& boardId, std::wstring const& listId);
        void showLibraryList(demo::List const& list, std::wstring const& boardId = {});
        void addLibraryList(demo::List const& source, std::wstring const& boardId);
        void toggleBookmark(std::wstring const& boardId, std::wstring const& listId, std::wstring const& cardId);
        void updateViewNavigation();
        bool navigateViewShortcut(int index);
        bool tryNavigateViewShortcut(int index);
        bool hasModalEditor();
        bool tryToggleNavigationShortcut();
        bool tryOpenMyDayShortcut();

        bool m_userDataExportBusy = false; /* Prevent overlapping whole-workspace exports across settings dialogs. */

        winrt::fire_and_forget exportUserData(winrt::Microsoft::UI::Xaml::Controls::Button button,
                                              winrt::Microsoft::UI::Xaml::Controls::TextBlock status,
                                              winrt::Microsoft::UI::Xaml::Controls::ContentDialog dialog,
                                              std::shared_ptr<std::atomic_bool> cancelled);


        //Editing Commands
        void createBoard();
        void renameBoard();
        void deleteBoard();
        void createList();
        void renameList(std::wstring const& listId);
        void createCard(std::wstring const& listId);
        void deleteCard(std::wstring const& boardId, std::wstring const& listId, std::wstring const& cardId);

        void editCard(std::wstring const& boardId, std::wstring const& listId, std::wstring const& cardId);

        //Board Rendering & Drag Handling
        void showBoard();
        std::size_t listIndex(std::wstring const& id) const;
        std::size_t listDropIndex(winrt::Microsoft::UI::Xaml::DragEventArgs const& args);
        void showListDropPosition(std::optional<std::size_t> position);
        void finishListDrag();
        void showCards(std::size_t listIndex);
        std::size_t dropIndex(std::size_t listIndex, winrt::Microsoft::UI::Xaml::DragEventArgs const& args);

        void showDropPosition(std::size_t listIndex, std::optional<std::size_t> position);
        void showCard(std::wstring const& boardId, std::wstring const& listId, std::wstring const& cardId);
        void renderCardWorkspace();
        void closeCardWorkspace();
        void showCardPreview(demo::Card const& card, std::vector<demo::Card> const& context = {});
        bool updateOpenCard(std::function<void(demo::Card&)> change, std::wstring const& action);
        void editCardField(int field);
        void editChecklistAction(std::size_t checklist, std::size_t item);
        void transferOpenCard(bool copy);
        void archiveOpenCard();
        void showArchivedCards();
        void attachCardFile();
        void exportOpenCard();
        std::wstring m_cardBoardId,                   /* Board identity retained by the Card editor */
            m_cardListId,                             /* List identity retained by the Card editor */
            m_cardId,                                 /* Card identity retained by the Card editor */
            m_cardError;                              /* Inline Card editor failure message */
        std::optional<demo::Card> m_cardPreview;      /* Retained card Preview state owned by the desktop window */
        std::vector<demo::Card> m_cardPreviewContext; /* Retained card Preview Context state owned by the desktop window */
        bool m_cardActivityVisible = true;            /* Retained card Activity Visible state owned by the desktop window */

        winrt::weak_ref<winrt::Microsoft::UI::Xaml::Controls::Control> m_cardReturnFocus;
        std::map<std::wstring, std::wstring> m_cardCommentDrafts; /* Retained card Comment Drafts state owned by the desktop window */
    };


}


/**************************************************************************************************/
/** @namespace  winrt::Plenact::factory_implementation
 *  @brief      Generated runtime factory binding
 *  @details    Connects the MainWindow implementation to its C++/WinRT factory base without defining another window type.
 */
/**************************************************************************************************/

namespace winrt::Plenact::factory_implementation
{
    /********************************************************************************************/
    /** @struct        MainWindow
     *  @brief      Owns desktop navigation, editors, rendering, and the local workspace
     */
    /********************************************************************************************/
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };


}
