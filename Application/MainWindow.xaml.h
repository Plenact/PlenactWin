#pragma once

#include "MainWindow.g.h"
#include "DemoWorkspace.h"
#include <winrt/Microsoft.UI.Dispatching.h>
#include <functional>
#include <optional>
#include <string_view>

namespace winrt::Plenact::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        void Root_Loaded(winrt::Windows::Foundation::IInspectable const&,
                         winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Board_SizeChanged(winrt::Windows::Foundation::IInspectable const&,
                               winrt::Microsoft::UI::Xaml::SizeChangedEventArgs const&);
        void Exit_Click(winrt::Windows::Foundation::IInspectable const&,
                        winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void ShowSystemStatus_Click(winrt::Windows::Foundation::IInspectable const&,
                                    winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void ShowDemoHelp_Click(winrt::Windows::Foundation::IInspectable const&,
                                winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void ShowAbout_Click(winrt::Windows::Foundation::IInspectable const&,
                             winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void BoardPickerButton_Click(winrt::Windows::Foundation::IInspectable const&,
                                     winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void WeekStartsMonday_Click(winrt::Windows::Foundation::IInspectable const&,
                                    winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void WeekStartsSunday_Click(winrt::Windows::Foundation::IInspectable const&,
                                    winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Today_Click(winrt::Windows::Foundation::IInspectable const&,
                         winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Week_Click(winrt::Windows::Foundation::IInspectable const&,
                        winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Plans_Click(winrt::Windows::Foundation::IInspectable const&,
                         winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Activity_Click(winrt::Windows::Foundation::IInspectable const&,
                            winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void AddView_Click(winrt::Windows::Foundation::IInspectable const&,
                           winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        enum class WorkspaceView
        {
            Today,
            Week,
            Plans,
            Activity,
            Custom
        };
        demo::Workspace m_workspace;
        std::wstring m_workspacePath;
        WorkspaceView m_currentView = WorkspaceView::Plans;
        bool m_loaded = false;
        std::wstring_view m_displayedSlogan;
        std::wstring m_displayedDate;
        std::wstring m_customViewId;
        std::wstring m_viewBoardId;
        winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_sloganTimer{nullptr};
        void updateSlogan();
        void updateWeekTitle();
        struct DragSource
        {
            std::size_t list;
            std::size_t card;
        };
        std::optional<DragSource> m_dragSource;
        struct PendingMove
        {
            DragSource source;
            std::size_t targetList;
            std::size_t position;
        };
        std::optional<PendingMove> m_pendingMove;
        std::optional<std::size_t> m_dragList;
        std::optional<std::size_t> m_pendingListPosition;
        std::vector<winrt::Microsoft::UI::Xaml::Controls::ListView> m_cardLists;
        std::vector<std::vector<winrt::Microsoft::UI::Xaml::Controls::ListViewItem>> m_cardItems;
        std::vector<winrt::Microsoft::UI::Xaml::Controls::TextBlock> m_emptyLabels;
        std::vector<winrt::Microsoft::UI::Xaml::Controls::TextBlock> m_cardCounts;
        std::vector<winrt::Microsoft::UI::Xaml::Controls::Border> m_columns;
        std::vector<std::size_t> m_visibleColumnIndices;
        winrt::Microsoft::UI::Xaml::Controls::MenuFlyout m_boardPickerFlyout{nullptr};
        demo::Board& currentBoard();
        demo::Board const& currentBoard() const;
        void commitWorkspace(demo::Workspace workspace, std::wstring activity = {});
        void updateBoardsMenu();
        void selectBoard(std::wstring const& id);
        void showBoardPicker();
        void updateWeekStartMenu();
        void setWeekStart(bool sunday);
        void showTextPrompt(std::wstring title, std::wstring placeholder,
                            std::wstring initialValue,
                            std::function<void(std::wstring const&)> const& save);
        void showError(std::wstring const& message);
        void showCurrentView();
        void showActivityView();
        void updateViewNavigation();
        void createBoard();
        void renameBoard();
        void deleteBoard();
        void createList();
        void renameList(std::wstring const& listId);
        void createCard(std::wstring const& listId);
        void deleteCard(std::wstring const& boardId, std::wstring const& listId,
                        std::wstring const& cardId);
        void editCard(std::wstring const& boardId, std::wstring const& listId,
                      std::wstring const& cardId);
        void showBoard();
        std::size_t listIndex(std::wstring const& id) const;
        std::size_t listDropIndex(winrt::Microsoft::UI::Xaml::DragEventArgs const& args);
        void showListDropPosition(std::optional<std::size_t> position);
        void finishListDrag();
        void showCards(std::size_t listIndex);
        std::size_t dropIndex(std::size_t listIndex,
                              winrt::Microsoft::UI::Xaml::DragEventArgs const& args);
        void showDropPosition(std::size_t listIndex, std::optional<std::size_t> position);
        void showCard(std::wstring const& boardId, std::wstring const& listId,
                      std::wstring const& cardId);
    };
}

namespace winrt::Plenact::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
