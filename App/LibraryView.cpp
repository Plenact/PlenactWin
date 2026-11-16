/**************************************************************************************************/
/** @file       LibraryView.cpp
 *  @brief      Workspace-wide Library for content, List templates, and examples
 */
/**************************************************************************************************/
#include "pch.h"
#include "MainWindow.xaml.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace
{
    /** @fcn        TextBlock libraryText(std::wstring const&, double, bool)
     *  @brief      Creates readable text that wraps within a Library pane
     */
    TextBlock libraryText(std::wstring const& text, double size = 14, bool title = false)
    {
        TextBlock block;
        block.Text(text);
        block.FontSize(size);
        block.TextWrapping(TextWrapping::Wrap);
        if (title) {
            block.FontWeight(Windows::UI::Text::FontWeight{600});
        }
        return block;
    }

    /** @fcn        Button libraryRow(std::wstring const&, std::wstring const&)
     *  @brief      Creates a selectable result with its source context
     */
    Button libraryRow(std::wstring const& title, std::wstring const& context)
    {
        StackPanel content;
        content.Spacing(3);
        content.Children().Append(libraryText(title, 15, true));
        content.Children().Append(libraryText(context, 12));

        Button button;
        button.HorizontalAlignment(HorizontalAlignment::Stretch);
        button.HorizontalContentAlignment(HorizontalAlignment::Left);
        button.Padding(Thickness{12, 8, 12, 8});
        button.Content(content);
        return button;
    }

    /** @fcn        bool containsSearchText(std::wstring_view, std::wstring_view)
     *  @brief      Matches Library search text case-insensitively using the Windows user locale
     */
    bool containsSearchText(std::wstring_view text, std::wstring_view query)
    {
        return query.empty() || (!text.empty()
            && FindNLSStringEx(LOCALE_NAME_USER_DEFAULT, FIND_FROMSTART | NORM_IGNORECASE,
                               text.data(), static_cast<int>(text.size()), query.data(), static_cast<int>(query.size()),
                               nullptr, nullptr, nullptr, 0) >= 0);
    }

    /** @fcn        std::vector<demo::List> libraryExamples()
     *  @brief      Returns independent, read-only sample Lists for preview and copying
     */
    std::vector<demo::List> libraryExamples()
    {
        return {
            {L"", L"Plan a project", {
                demo::createCard(L"Picture the outcome", L"Write what would make this project worthwhile and how you will know it is done."),
                demo::createCard(L"Choose the first step", L"Pick an action small enough to finish in one sitting."),
                demo::createCard(L"Make time to review", L"Decide when you will look back and adjust your plan.")
            }},
            {L"", L"Weekly reflection", {
                demo::createCard(L"Notice what moved forward", L"Record one thing you completed or learned this week."),
                demo::createCard(L"Revisit the Queue", L"Choose what to keep, defer, or bring into next week."),
                demo::createCard(L"Name next week's focus", L"Choose a realistic priority and write why it matters.")
            }},
            {L"", L"Explore an idea", {
                demo::createCard(L"Capture the idea", L"Describe the possibility in your own words."),
                demo::createCard(L"Gather what you know", L"Keep references, questions, and observations together."),
                demo::createCard(L"Try a small experiment", L"Choose something you can do to learn whether the idea is worth pursuing.")
            }}
        };
    }
}

namespace winrt::Plenact::implementation
{
    /** @fcn        void MainWindow::openLibrary()
     *  @brief      Opens the Library from any Board without changing the selected Board
     */
    void MainWindow::openLibrary()
    {
        if (!m_workspace.boards.empty()) {
            m_currentView = WorkspaceView::Library;
            showCurrentView();
        }
    }

    /** @fcn        void MainWindow::LibrarySection_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Changes the active Library section
     */
    void MainWindow::LibrarySection_Click(Windows::Foundation::IInspectable const& sender, RoutedEventArgs const&)
    {
        auto tag = unbox_value<hstring>(sender.as<FrameworkElement>().Tag());
        if (tag == L"templates") {
            m_librarySection = LibrarySection::Templates;
        } else if (tag == L"examples") {
            m_librarySection = LibrarySection::Examples;
        } else if (tag == L"data") {
            m_librarySection = LibrarySection::Data;
        } else {
            m_librarySection = LibrarySection::Content;
        }
        showLibraryView();
    }

    /** @fcn        void MainWindow::LibrarySearch_Changed(IInspectable const&, TextChangedEventArgs const&)
     *  @brief      Refreshes Library matches after typing
     */
    void MainWindow::LibrarySearch_Changed(Windows::Foundation::IInspectable const&, TextChangedEventArgs const&)
    {
        if (m_currentView == WorkspaceView::Library) {
            showLibraryView();
        }
    }

    /** @fcn        void MainWindow::LibraryKind_Changed(IInspectable const&, SelectionChangedEventArgs const&)
     *  @brief      Refreshes Library matches after choosing a content type
     */
    void MainWindow::LibraryKind_Changed(Windows::Foundation::IInspectable const&, SelectionChangedEventArgs const&)
    {
        if (m_currentView == WorkspaceView::Library) {
            showLibraryView();
        }
    }

    /** @fcn        void MainWindow::showLibraryView()
     *  @brief      Presents workspace content, personal templates, examples, or local data information
     */
    void MainWindow::showLibraryView()
    {
        const bool content = m_librarySection == LibrarySection::Content;
        LibraryFilters().Visibility(content ? Visibility::Visible : Visibility::Collapsed);
        LibraryContentTab().IsChecked(content);
        LibraryTemplatesTab().IsChecked(m_librarySection == LibrarySection::Templates);
        LibraryExamplesTab().IsChecked(m_librarySection == LibrarySection::Examples);
        LibraryDataTab().IsChecked(m_librarySection == LibrarySection::Data);

        auto results = LibraryResults().Children();
        auto preview = LibraryPreview().Children();
        results.Clear();
        preview.Clear();

        if (m_librarySection == LibrarySection::Data) {
            LibraryHeading().Text(L"Workspace data");
            std::size_t lists = 0;
            std::size_t cards = 0;
            for (auto const& board : m_workspace.boards) {
                lists += board.lists.size();
                for (auto const& list : board.lists) {
                    cards += list.cards.size();
                }
            }
            results.Append(libraryText(std::to_wstring(m_workspace.boards.size()) + L" Boards", 16, true));
            results.Append(libraryText(std::to_wstring(lists) + L" Lists", 16, true));
            results.Append(libraryText(std::to_wstring(cards) + L" Cards and Notes", 16, true));
            results.Append(libraryText(std::to_wstring(m_workspace.listTemplates.size()) + L" List templates", 16, true));
            preview.Append(libraryText(L"Local workspace file", 18, true));
            auto path = libraryText(m_workspacePath, 13);
            path.IsTextSelectionEnabled(true);
            preview.Append(path);
            return;
        }

        if (!content) {
            const bool templates = m_librarySection == LibrarySection::Templates;
            LibraryHeading().Text(templates ? L"Templates" : L"Examples");
            preview.Append(libraryText(templates ? L"Choose a template to preview it." : L"Choose an example to preview it."));
            auto examples = templates ? std::vector<demo::List>{} : libraryExamples();
            auto const& entries = templates ? m_workspace.listTemplates : examples;
            for (auto const& list : entries) {
                auto row = libraryRow(list.title, std::to_wstring(list.cards.size()) + L" Cards");
                row.Click([this, list](auto const&, RoutedEventArgs const&) { showLibraryList(list); });
                results.Append(row);
            }
            if (entries.empty()) {
                results.Append(libraryText(L"To save your first template, select a List in My content and choose Save as template."));
            }
            return;
        }

        LibraryHeading().Text(L"My content");
        preview.Append(libraryText(L"Select an item to preview it."));
        auto search = std::wstring(LibrarySearch().Text());
        auto first = search.find_first_not_of(L" \t\r\n");
        auto query = first == std::wstring::npos ? std::wstring{} : search.substr(first, search.find_last_not_of(L" \t\r\n") - first + 1);
        int kind = LibraryKind().SelectedIndex();
        auto matches = [&query](std::wstring const& value) { return containsSearchText(value, query); };

        for (auto const& board : m_workspace.boards) {
            if ((kind <= 0 || kind == 1) && matches(board.title)) {
                auto row = libraryRow(board.title, L"Board");
                row.Click([this, title = board.title, id = board.id, count = board.lists.size()](auto const&, RoutedEventArgs const&) {
                    auto pane = LibraryPreview().Children();
                    pane.Clear();
                    pane.Append(libraryText(title, 20, true));
                    pane.Append(libraryText(std::to_wstring(count) + L" Lists"));
                    Button open;
                    open.Content(box_value(L"Open Board"));
                    open.Click([this, id](auto const&, RoutedEventArgs const&) { openLibraryLocation(id, {}); });
                    pane.Append(open);
                });
                results.Append(row);
            }

            for (auto const& list : board.lists) {
                if ((kind <= 0 || kind == 2) && matches(list.title)) {
                    auto row = libraryRow(list.title, L"List · " + board.title);
                    row.Click([this, list, id = board.id](auto const&, RoutedEventArgs const&) { showLibraryList(list, id); });
                    results.Append(row);
                }
                if (kind > 0 && kind != 3) {
                    continue;
                }

                for (auto const& card : list.cards) {
                    if (!matches(card.title) && !matches(card.description) && !matches(card.start) && !matches(card.due)
                        && std::none_of(card.labels.begin(), card.labels.end(), matches)) {
                        continue;
                    }

                    auto location = board.title + L" / " + list.title;
                    auto row = libraryRow(card.title, location);
                    row.Click([this, location, card, boardId = board.id, listId = list.id](auto const&, RoutedEventArgs const&) {
                        auto pane = LibraryPreview().Children();
                        pane.Clear();
                        pane.Append(libraryText(card.title, 20, true));
                        pane.Append(libraryText(location, 12));
                        if (!card.description.empty()) {
                            auto notes = libraryText(card.description);
                            notes.IsTextSelectionEnabled(true);
                            pane.Append(notes);
                        }
                        Button open;
                        open.Content(box_value(L"Open Card"));
                        open.Click([this, boardId, listId, id = card.id](auto const&, RoutedEventArgs const&) {
                            showCard(boardId, listId, id);
                        });
                        pane.Append(open);
                    });
                    results.Append(row);
                }
            }
        }
        if (results.Size() == 0) {
            results.Append(libraryText(L"No matching content."));
        }
    }

    /** @fcn        void MainWindow::openLibraryLocation(std::wstring const&, std::wstring const&)
     *  @brief      Opens the original Board or List through Plans
     */
    void MainWindow::openLibraryLocation(std::wstring const& boardId, std::wstring const& listId)
    {
        selectBoard(boardId);
        if (m_workspace.selectedBoardId != boardId) {
            return;
        }
        m_planListId = listId;
        m_currentView = listId.empty() ? WorkspaceView::Plans : WorkspaceView::PlanLists;
        showCurrentView();
        BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
    }

    /** @fcn        void MainWindow::showLibraryList(demo::List const&, std::wstring const&)
     *  @brief      Previews a live List or offers to copy an example or template into a chosen Board
     */
    void MainWindow::showLibraryList(demo::List const& list, std::wstring const& boardId)
    {
        auto pane = LibraryPreview().Children();
        pane.Clear();
        pane.Append(libraryText(list.title, 20, true));

        if (!boardId.empty()) {
            Button open;
            open.Content(box_value(L"Open List"));
            open.Click([this, boardId, id = list.id](auto const&, RoutedEventArgs const&) { openLibraryLocation(boardId, id); });
            pane.Append(open);

            Button save;
            save.Content(box_value(L"Save as template"));
            save.Click([this, list](auto const&, RoutedEventArgs const&) {
                showTextPrompt(L"Save List as template", L"Template name", list.title, [this, list](std::wstring const& title) {
                    auto updated = m_workspace;
                    updated.listTemplates.push_back(demo::copyListForPlanning(list, title));
                    m_librarySection = LibrarySection::Templates;
                    commitWorkspace(std::move(updated), L"Saved List template: " + title);
                });
            });
            pane.Append(save);
        } else {
            ComboBox destination;
            destination.Header(box_value(L"Destination Board"));
            std::vector<std::wstring> ids;
            for (auto const& board : m_workspace.boards) {
                destination.Items().Append(box_value(board.title));
                if (board.id == m_workspace.selectedBoardId) {
                    destination.SelectedIndex(static_cast<int32_t>(ids.size()));
                }
                ids.push_back(board.id);
            }
            pane.Append(destination);

            Button add;
            add.Content(box_value(m_librarySection == LibrarySection::Examples ? L"Add a copy" : L"Create List from template"));
            add.Click([this, list, destination, ids = std::move(ids)](auto const&, RoutedEventArgs const&) {
                auto index = destination.SelectedIndex();
                if (index >= 0 && static_cast<std::size_t>(index) < ids.size()) {
                    addLibraryList(list, ids[index]);
                }
            });
            pane.Append(add);
            pane.Append(libraryText(L"Adds a new List. Dates, checklist progress, and Activity start fresh.", 12));
        }

        for (auto const& card : list.cards) {
            pane.Append(libraryText(card.title, 15, true));
            if (!card.description.empty()) {
                pane.Append(libraryText(card.description, 13));
            }
        }
        if (list.cards.empty()) {
            pane.Append(libraryText(L"This List has no Cards."));
        }
    }

    /** @fcn        void MainWindow::addLibraryList(demo::List const&, std::wstring const&)
     *  @brief      Creates a fresh List on the selected destination and opens the saved copy
     */
    void MainWindow::addLibraryList(demo::List const& source, std::wstring const& boardId)
    {
        showTextPrompt(L"Create a List", L"List name", source.title, [this, source, boardId](std::wstring const& title) {
            auto updated = m_workspace;
            auto board = std::find_if(updated.boards.begin(), updated.boards.end(),
                                      [&boardId](auto const& value) { return value.id == boardId; });
            if (board == updated.boards.end()) {
                throw std::logic_error("The destination Board could not be found.");
            }
            if (board->isWeekBoard) {
                auto weekdays = demo::weekDayTitles(updated.weekStartsOnSunday);
                auto todayLists = demo::todayListTitles();
                if (std::find(weekdays.begin(), weekdays.end(), title) != weekdays.end()
                    || std::find(todayLists.begin(), todayLists.end(), title) != todayLists.end()) {
                    throw std::logic_error("Choose a name outside the weekly Board's reserved Lists.");
                }
            }
            auto list = demo::copyListForPlanning(source, title);
            auto id = list.id;
            board->lists.push_back(std::move(list));
            updated.selectedBoardId = boardId;
            commitWorkspace(std::move(updated), L"Created List from Library: " + title);
            openLibraryLocation(boardId, id);
        });
    }
}
