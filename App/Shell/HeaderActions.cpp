/**************************************************************************************************/
/** @file       HeaderActions.cpp
 *  @brief      Contextual desktop header commands, destination selection, and temporary filters.
 */
/**************************************************************************************************/
#include "pch.h"
#include "MainWindow.xaml.h"
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <algorithm>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;


/**************************************************************************************************/
/** @namespace  winrt::Plenact::implementation
 *  @brief      Header actions reuse the existing workspace transactions and navigation surfaces.
 */
/**************************************************************************************************/

namespace winrt::Plenact::implementation
{
    /**********************************************************************************************/
    /** @fn         void MainWindow::updateHeaderActions()
     *  @brief      Present only the actions appropriate to the current surface.
     */
    /**********************************************************************************************/
    void MainWindow::updateHeaderActions()
    {
        bool day      = m_currentView == WorkspaceView::Today || m_currentView == WorkspaceView::MyDay; /* Daily context. */
        bool library  = m_currentView == WorkspaceView::Library;                                        /* Workspace discovery context. */
        bool activity = m_currentView == WorkspaceView::Activity;                                       /* Recorded-change context. */
        bool week     = m_currentView == WorkspaceView::Week;                                           /* Calendar Board context. */

        HeaderCreateButton().Visibility(activity ? Visibility::Collapsed : Visibility::Visible);
        HeaderLatestButton().Visibility(activity ? Visibility::Visible : Visibility::Collapsed);
        HeaderSettingsButton().Visibility(day ? Visibility::Visible : Visibility::Collapsed);
        std::wstring primary = library ? L"Create in Library" : L"Add card"; /* Accessible primary action. */

        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(HeaderCreateButton(), primary);
        ToolTipService::SetToolTip(HeaderCreateButton(), box_value(primary));
        bool active            = activity ? m_activityAllBoards || m_activityCategory != 0
                               : library  ? (m_librarySection == LibrarySection::Content
                                                 ? m_libraryFilter.active() || LibraryKind().SelectedIndex() > 0 || !LibrarySearch().Text().empty()
                                                 : m_librarySection != LibrarySection::Data && !m_catalogQuery.empty())
                                          : m_boardFilter.active(); /* Current narrowing cue. */
        std::wstring secondary = day                                                 ? L"My day"
                               : week                                                ? L"Go to today"
                               : library && m_librarySection == LibrarySection::Data ? L"Browse and filter content"
                               : active                                              ? L"Filter (active)"
                                                                                     : L"Filter";

        HeaderSecondaryIcon().Glyph(day ? L"\xE80F" : week ? L"\xE787" : L"\xE71C");
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(HeaderSecondaryButton(), secondary);
        ToolTipService::SetToolTip(HeaderSecondaryButton(), box_value(secondary));
        HeaderFilterBadge().Visibility(active && !day && !week ? Visibility::Visible : Visibility::Collapsed);
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::HeaderCreate_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Capture work or create Library content appropriate to its selected section.
     */
    /**********************************************************************************************/
    void MainWindow::HeaderCreate_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        if (m_currentView != WorkspaceView::Library) {

            if (m_currentView == WorkspaceView::Today || m_currentView == WorkspaceView::MyDay) {

                SYSTEMTIME now{}; /* Current local weekday. */

                GetLocalTime(&now);
                auto title        = demo::currentDayTitle(now); /* Canonical dated-day List title. */
                auto const& lists = currentBoard().lists;
                auto list         = std::find_if(lists.begin(), lists.end(), [&](auto const& item) {

                    return item.title == title;
                });

                if (list != lists.end()) {

                    createCard(list->id);

                    return;
                }
            }

            showHeaderCardDialog();

            return;
        }

        MenuFlyout choices; /* Small contextual creation menu; built-in examples stay read-only. */

        choices.Placement(Primitives::FlyoutPlacementMode::BottomEdgeAlignedRight);
        auto command = [&](wchar_t const* text, auto action) {

            MenuFlyoutItem item; /* One named creation path. */

            item.Text(text);
            item.Click([action](auto const&, auto const&) {

                action();
            });

            choices.Items().Append(item);
        };

        if (m_librarySection == LibrarySection::Templates) {

            command(L"New List template", [this] {

                showTextPrompt(L"New List template", L"Template name", L"", [this](std::wstring const& title) {

                    auto updated = m_workspace; /* Independent saved draft. */

                    updated.listTemplates.push_back(demo::createList(title));
                    commitWorkspace(std::move(updated), L"Created List template: " + title);
                });

            });

        } else if (m_librarySection == LibrarySection::Examples) {

            command(L"Use an example...", [this] {

                showLibraryExamplePicker();
            });

            command(L"Create my own List template", [this] {

                m_librarySection = LibrarySection::Templates;
                showCurrentView();
                showTextPrompt(L"New List template", L"Template name", L"", [this](std::wstring const& title) {

                    auto updated = m_workspace; /* User-owned template, independent of built-in examples. */

                    updated.listTemplates.push_back(demo::createList(title));
                    commitWorkspace(std::move(updated), L"Created List template: " + title);
                });

            });

        } else {

            command(L"New Card...", [this] {

                showHeaderCardDialog();
            });

            command(L"New List on selected Board...", [this] {

                createList();
            });

            command(L"New Board...", [this] {

                createBoard();
            });

        }

        choices.ShowAt(HeaderCreateButton());
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::HeaderSecondary_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Open My day, reveal today's Week column, or edit temporary filters.
     */
    /**********************************************************************************************/
    void MainWindow::HeaderSecondary_Click(Windows::Foundation::IInspectable const& sender, RoutedEventArgs const& args)
    {
        if (m_currentView == WorkspaceView::Today || m_currentView == WorkspaceView::MyDay) {

            MyDay_Click(sender, args);
        } else if (m_currentView == WorkspaceView::Week) {

            goToTodayColumn();
        } else {

            showHeaderFilters();
        }
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::HeaderLatest_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Return to the latest matching recorded change without discarding the current scope.
     */
    /**********************************************************************************************/
    void MainWindow::HeaderLatest_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        BoardScroll().ChangeView(nullptr, 0.0, nullptr, false);
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::goToTodayColumn()
     *  @brief      Bring the current weekday into view, respecting the configured week start.
     */
    /**********************************************************************************************/
    void MainWindow::goToTodayColumn()
    {
        SYSTEMTIME now{}; /* Current local weekday. */

        GetLocalTime(&now);
        auto title = demo::currentDayTitle(now); /* Existing visible weekday List. */

        for (auto index : m_visibleColumnIndices) {

            if (currentBoard().lists[index].title == title) {

                auto point = m_columns[index].TransformToVisual(BoardColumns()).TransformPoint({0, 0}); /* Laid-out List origin. */

                BoardScroll().ChangeView((std::max)(0.0, static_cast<double>(point.X) - 24), nullptr, nullptr, false);

                return;
            }
        }

        showError(L"Today's List is not present on this Board.");
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::showHeaderCardDialog()
     *  @brief      Create a Card with an explicit stable Board/List destination and inline save errors.
     */
    /**********************************************************************************************/
    void MainWindow::showHeaderCardDialog()
    {
        ContentDialog dialog; /* Cancel leaves workspace content unchanged. */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Add a Card"));
        dialog.PrimaryButtonText(L"Add card");
        dialog.CloseButtonText(L"Cancel");
        StackPanel body; /* Title and destination selectors. */

        body.Spacing(12);
        TextBox title; /* Authored Card title. */

        title.Header(box_value(L"Card title"));
        title.MaxLength(500);
        body.Children().Append(title);
        ComboBox board; /* Library can capture into any Board; Planning stays on its selected Board. */

        board.Header(box_value(L"Board"));
        std::vector<std::wstring> ids; /* Stable Board destinations in selector order. */
        int selected = 0;              /* Current Board default. */

        for (auto const& item : m_workspace.boards) {

            if (m_currentView != WorkspaceView::Library && item.id != currentBoard().id)
                continue;

            if (item.id == currentBoard().id)
                selected = static_cast<int>(ids.size());
            ids.push_back(item.id);
            board.Items().Append(box_value(item.title));
        }

        ComboBox list; /* List selector rebuilt when the Board changes. */

        list.Header(box_value(L"List"));
        auto listIds = std::make_shared<std::vector<std::wstring>>(); /* Stable destinations retained independently of UI indexes. */
        auto refresh = [this, weakBoard = make_weak(board), list, ids, listIds] {

            auto board = weakBoard.get(); /* Do not retain the selector through its own event handler. */

            if (!board)

                return;
            list.Items().Clear();
            listIds->clear();

            if (board.SelectedIndex() < 0)

                return;
            auto const& id = ids.at(board.SelectedIndex()); /* Chosen Board. */
            auto found     = std::find_if(m_workspace.boards.begin(), m_workspace.boards.end(), [&](auto const& item) {

                return item.id == id;
            });

            if (found == m_workspace.boards.end())

                return;

            for (auto const& item : found->lists) {

                list.Items().Append(box_value(item.title));
                listIds->push_back(item.id);
            }

            if (!listIds->empty())
                list.SelectedIndex(0);
        };

        board.SelectionChanged([refresh](auto const&, auto const&) {

            refresh();
        });

        board.SelectedIndex(selected);
        refresh();
        body.Children().Append(board);
        body.Children().Append(list);
        TextBlock error; /* Inline destination or persistence failure. */

        error.TextWrapping(TextWrapping::Wrap);
        body.Children().Append(error);
        dialog.Content(body);
        dialog.PrimaryButtonClick(
            [this, title, board, list, ids, listIds, error](auto const&, ContentDialogButtonClickEventArgs const& args) {

                try {

                    std::wstring name(title.Text());                 /* Title trimmed before mutation. */
                    auto start = name.find_first_not_of(L" \t\r\n"); /* First authored character. */

                    if (start == std::wstring::npos)

                        throw std::runtime_error("Enter a Card title.");
                    name = name.substr(start, name.find_last_not_of(L" \t\r\n") - start + 1);

                    if (board.SelectedIndex() < 0 || list.SelectedIndex() < 0)

                        throw std::runtime_error("Choose a Board and List. A Board needs a List before it can receive Cards.");
                    auto boardId     = ids.at(board.SelectedIndex());     /* Stable destination Board. */
                    auto listId      = listIds->at(list.SelectedIndex()); /* Stable destination List. */
                    auto updated     = m_workspace;                       /* Independent mutation persisted by the usual transaction. */
                    auto destination = std::find_if(updated.boards.begin(), updated.boards.end(), [&](auto const& item) {

                        return item.id == boardId;
                    });

                    if (destination == updated.boards.end())

                        throw std::runtime_error("The Board is no longer available.");
                    auto target = std::find_if(destination->lists.begin(), destination->lists.end(), [&](auto const& item) {

                        return item.id == listId;
                    });

                    if (target == destination->lists.end())

                        throw std::runtime_error("The List is no longer available.");
                    target->cards.push_back(demo::createCard(name, L""));
                    commitWorkspace(std::move(updated), L"Added Card: " + name, {boardId});
                } catch (hresult_error const& failure) {

                    error.Text(failure.message());
                    args.Cancel(true);
                } catch (std::exception const& failure) {

                    error.Text(to_hstring(failure.what()));
                    args.Cancel(true);
                }

            });

        dialog.ShowAsync();
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::showHeaderFilters()
     *  @brief      Edit temporary discovery criteria with explicit Apply, Clear, and Cancel actions.
     */
    /**********************************************************************************************/
    void MainWindow::showHeaderFilters()
    {
        bool library  = m_currentView == WorkspaceView::Library;  /* Workspace-wide discovery. */
        bool activity = m_currentView == WorkspaceView::Activity; /* Timeline-specific criteria. */

        if (library && m_librarySection == LibrarySection::Data) {

            m_librarySection = LibrarySection::Content;
            showCurrentView();
        }

        bool catalog = library && m_librarySection != LibrarySection::Content; /* Built-in/user template catalog search. */
        ContentDialog dialog;                                                  /* Filters never change saved model data. */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(activity ? L"Filter Activity" : catalog ? L"Filter this Library section" : L"Filter Cards"));
        dialog.PrimaryButtonText(L"Apply");
        dialog.SecondaryButtonText(L"Clear filters");
        dialog.CloseButtonText(L"Cancel");
        StackPanel body; /* Compact editor, scrollable on smaller windows. */

        body.Spacing(10);
        auto selection = [](wchar_t const* name, std::initializer_list<wchar_t const*> choices, int index) {

            ComboBox result; /* Explicitly labelled native selection. */

            result.Header(box_value(name));

            for (auto choice : choices)
                result.Items().Append(box_value(choice));
            result.SelectedIndex(index);

            return result;
        };

        auto filter = library ? m_libraryFilter : m_boardFilter; /* Existing draft values. */
        TextBox query;                                           /* Existing Library search or planning Card query. */

        query.Header(box_value(catalog ? L"Find by title or Card text" : L"Find by title or Notes"));
        query.Text(catalog ? m_catalogQuery : library ? std::wstring(LibrarySearch().Text()) : filter.query);
        TextBox label; /* Optional label substring. */

        label.Header(box_value(L"Label contains"));
        label.Text(filter.label);
        TextBox member; /* Optional manual member substring. */

        member.Header(box_value(L"Member contains"));
        member.Text(filter.member);
        auto dates      = selection(L"Due date", {L"Any date", L"Overdue and incomplete", L"Due today", L"Next seven days", L"No due date"},
                                    filter.dates);
        auto completion = selection(L"Completion", {L"Any", L"Incomplete", L"Complete"}, filter.completion);
        auto scope      = selection(L"Scope", {L"This board", L"All boards"}, m_activityAllBoards ? 1 : 0);
        auto category   = selection(L"Change type",
                                    {L"All changes", L"Created, added, or copied", L"Edited or renamed", L"Moved",
                                     L"Archived, deleted, or restored", L"Other changes"},
                                    m_activityCategory);
        auto kind       = selection(
            L"Content",
            {L"All content", L"Boards", L"Lists", L"Cards and Notes", L"Recently viewed", L"Bookmarked", L"Due soon", L"By label"},
            LibraryKind().SelectedIndex());
        ComboBox board; /* Optional Library Board scope. */

        board.Header(box_value(L"Board"));
        board.Items().Append(box_value(L"All boards"));
        std::vector<std::wstring> ids{L""}; /* Empty ID includes all Boards. */
        int chosen = 0;                     /* Default all Boards. */

        for (auto const& item : m_workspace.boards) {

            if (filter.boardId == item.id)
                chosen = static_cast<int>(ids.size());
            board.Items().Append(box_value(item.title));
            ids.push_back(item.id);
        }

        board.SelectedIndex(chosen);

        if (activity) {

            body.Children().Append(scope);
            body.Children().Append(category);
        } else {

            body.Children().Append(query);

            if (!catalog) {

                if (library) {

                    body.Children().Append(kind);
                    body.Children().Append(board);
                }

                body.Children().Append(label);
                body.Children().Append(member);
                body.Children().Append(dates);
                body.Children().Append(completion);
                TextBlock note; /* Explain temporary narrowing and drag safety. */

                note.Text(library ? L"Card criteria narrow results to Cards. Clear filters to show everything again."
                                  : L"Filters apply to Boards and custom Kanban views. Day and Week stay unfiltered. Clear "
                                    L"filters to reorder Cards with drag and drop.");
                note.TextWrapping(TextWrapping::Wrap);
                body.Children().Append(note);
            }
        }

        ScrollViewer scroll; /* Fit narrow or short desktop windows. */

        scroll.MaxHeight((std::max)(180.0, (std::min)(450.0, Root().ActualHeight() - 220)));
        scroll.Content(body);
        dialog.Content(scroll);
        dialog.PrimaryButtonClick([this, library, activity, catalog, query, label, member, dates, completion, scope, category, board, ids,
                                   kind](auto const&, auto const&) {

            if (activity) {

                m_activityAllBoards = scope.SelectedIndex() == 1;
                m_activityCategory  = category.SelectedIndex();
            } else if (catalog) {

                m_catalogQuery = query.Text();
            } else {

                auto& target = library ? m_libraryFilter : m_boardFilter; /* Independent scope-specific criteria. */

                target.query      = library ? L"" : std::wstring(query.Text());
                target.label      = label.Text();
                target.member     = member.Text();
                target.dates      = dates.SelectedIndex();
                target.completion = completion.SelectedIndex();
                target.boardId    = library ? ids.at(board.SelectedIndex()) : L"";

                if (library) {

                    LibrarySearch().Text(query.Text());
                    LibraryKind().SelectedIndex(
                        target.cardCriteria() && (kind.SelectedIndex() == 1 || kind.SelectedIndex() == 2) ? 3 : kind.SelectedIndex());
                }
            }

            showCurrentView();

            if (!library && !activity)
                BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
        });

        dialog.SecondaryButtonClick([this, library, activity, catalog](auto const&, auto const&) {

            if (activity) {

                m_activityAllBoards = false;
                m_activityCategory  = 0;
            } else if (catalog) {

                m_catalogQuery.clear();
            } else if (library) {

                m_libraryFilter = {};
                LibrarySearch().Text(L"");
                LibraryKind().SelectedIndex(0);
            } else {

                m_boardFilter = {};
            }

            showCurrentView();

            if (!library && !activity)
                BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
        });

        dialog.ShowAsync();
    }
}
