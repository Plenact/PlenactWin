/**************************************************************************************************/
/** @file       LibraryView.cpp
 *  @brief      Workspace-wide Library for content, List templates, and examples
 */
/**************************************************************************************************/

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

#include "pch.h"
#include "MainWindow.xaml.h"

#include <algorithm>
#include <map>
#include <cwchar>
#include <stdexcept>
#include <utility>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;


/**************************************************************************************************/
/** @name       Anonymous namespace (LibraryView.cpp)
 *  @brief      Library presentation and catalog helpers
 *  @details    Creates result controls, matches search text, and supplies the shared read-only example catalog.
 */
/**************************************************************************************************/

namespace
{
    /** @fn         TextBlock libraryText(std::wstring const&, double, bool)
     *  @brief      Creates readable text that wraps within a Library pane
     *
     *  @param      text  Text supplied for display or parsing by this helper
     *  @param      size  Requested text size in device-independent pixels
     *  @param      title  Display title supplied to the current UI or record
     */
    TextBlock libraryText(std::wstring const& text, double size = 14, bool title = false)
    {
        TextBlock block; /* Display surface grouping block in library Text */

        block.Text(text);
        block.FontSize(size);
        block.TextWrapping(TextWrapping::Wrap);

        if (title) {

            block.FontWeight(Windows::UI::Text::FontWeight{600});
        }

        return block;
    }


    /** @fn         Button libraryRow(std::wstring const&, std::wstring const&)
     *  @brief      Creates a selectable result with its source context
     *
     *  @param      title  Display title supplied to the current UI or record
     *  @param      context  Human-readable Board/List or preview location shown above the title
     */
    Button libraryRow(std::wstring const& title, std::wstring const& context)
    {
        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(3);
        content.Children().Append(libraryText(title, 15, true));
        content.Children().Append(libraryText(context, 12));

        Button button; /* Action control returned to the caller */

        button.HorizontalAlignment(HorizontalAlignment::Stretch);
        button.HorizontalContentAlignment(HorizontalAlignment::Left);
        button.Padding(Thickness{12, 8, 12, 8});
        button.Content(content);

        return button;
    }


    /** @fn         bool containsSearchText(std::wstring_view, std::wstring_view)
     *  @brief      Matches Library search text case-insensitively using the Windows user locale
     *
     *  @param      text  Text supplied for display or parsing by this helper
     *  @param      query  Normalized search text matched against retained workspace content
     */
    bool containsSearchText(std::wstring_view text, std::wstring_view query)
    {
        return query.empty()
            || (!text.empty()
                && FindNLSStringEx(LOCALE_NAME_USER_DEFAULT, FIND_FROMSTART | NORM_IGNORECASE, text.data(), static_cast<int>(text.size()),
                                   query.data(), static_cast<int>(query.size()), nullptr, nullptr, nullptr, 0)
                       >= 0);
    }


    /********************************************************************************************/
    /** @fn         std::wstring libraryDayOffset(int days)
     *  @brief      Formats a local calendar date offset for workspace-wide due-date filtering.
     */
    std::wstring libraryDayOffset(int days)
    {
        SYSTEMTIME today{}; /* Local calendar components; arithmetic uses a naive midnight date. */

        GetLocalTime(&today);
        today.wHour = today.wMinute = today.wSecond = today.wMilliseconds = 0;
        FILETIME file{}; /* Calendar conversion without DST-dependent elapsed-time calculations. */

        check_bool(SystemTimeToFileTime(&today, &file));
        ULARGE_INTEGER ticks{}; /* Whole-day offset in Windows 100-nanosecond units. */

        ticks.LowPart  = file.dwLowDateTime;
        ticks.HighPart = file.dwHighDateTime;
        ticks.QuadPart += static_cast<ULONGLONG>(days) * 864000000000ULL;
        file.dwLowDateTime  = ticks.LowPart;
        file.dwHighDateTime = ticks.HighPart;
        check_bool(FileTimeToSystemTime(&file, &today));
        wchar_t text[11]{}; /* ISO calendar key matching stored Card dates. */
        swprintf_s(text, L"%04u-%02u-%02u", today.wYear, today.wMonth, today.wDay);

        return text;
    }


    /** @fn         std::vector<demo::List> libraryExamples()
     *  @brief      Returns the shared rich sample catalog for Library previews and fresh copies.
     */
    /********************************************************************************************/

    std::vector<demo::List> libraryExamples()
    {
        return demo::planningExamples();
    }
}


/**************************************************************************************************/
/** @namespace  winrt::Plenact::implementation
 *  @brief      Workspace-wide Library browsing and reusable content
 *  @details    Implements Library categories, filters, previews, original-record navigation, and template application.
 */
/**************************************************************************************************/

namespace winrt::Plenact::implementation
{
    /** @fn         void MainWindow::openLibrary()
     *  @brief      Opens the Library from any Board without changing the selected Board
     */
    void MainWindow::openLibrary()
    {
        if (!m_workspace.boards.empty()) {

            m_currentView = WorkspaceView::Library;
            showCurrentView();
        }
    }


    /** @fn         void MainWindow::LibrarySection_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Changes the active Library section
     *
     *  @param      sender  Input sender used by Library Section_Click
     */
    void MainWindow::LibrarySection_Click(Windows::Foundation::IInspectable const& sender, RoutedEventArgs const&)
    {
        auto tag = unbox_value<hstring>(sender.as<FrameworkElement>().Tag()); /* Stable UI tag identifying the requested item or action */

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


    /** @fn         void MainWindow::LibrarySearch_Changed(IInspectable const&, TextChangedEventArgs const&)
     *  @brief      Refreshes Library matches after typing
     */
    void MainWindow::LibrarySearch_Changed(Windows::Foundation::IInspectable const&, TextChangedEventArgs const&)
    {
        if (m_currentView == WorkspaceView::Library) {

            showLibraryView();
        }
    }


    /** @fn         void MainWindow::LibraryKind_Changed(IInspectable const&, SelectionChangedEventArgs const&)
     *  @brief      Refreshes Library matches after choosing a content type
     */
    void MainWindow::LibraryKind_Changed(Windows::Foundation::IInspectable const&, SelectionChangedEventArgs const&)
    {
        if (m_currentView == WorkspaceView::Library) {

            showLibraryView();
        }
    }


    /** @fn void MainWindow::showLibraryExamplePicker()
     *  @brief Choose a read-only example, then use its existing destination-and-copy workflow.
     */
    void MainWindow::showLibraryExamplePicker()
    {
        MenuFlyout examples; /* Named built-in choices, not a writable example catalog. */

        examples.Placement(Primitives::FlyoutPlacementMode::BottomEdgeAlignedRight);

        for (auto const& list : libraryExamples()) {

            MenuFlyoutItem choice; /* Preview this source before creating a copy. */

            choice.Text(list.title);
            choice.Click([this, list](auto const&, auto const&) {

                showLibraryList(list);
            });

            examples.Items().Append(choice);
        }

        examples.ShowAt(HeaderCreateButton());
    }


    /** @fn         void MainWindow::showLibraryView()
     *  @brief      Presents workspace content, personal templates, examples, or local data information
     */
    void MainWindow::showLibraryView()
    {
        updateHeaderActions();
        const bool content = m_librarySection == LibrarySection::Content; /* Child controls owned by the current editor or preview */

        LibraryFilters().Visibility(content ? Visibility::Visible : Visibility::Collapsed);
        LibraryContentTab().IsChecked(content);
        LibraryTemplatesTab().IsChecked(m_librarySection == LibrarySection::Templates);
        LibraryExamplesTab().IsChecked(m_librarySection == LibrarySection::Examples);
        LibraryDataTab().IsChecked(m_librarySection == LibrarySection::Data);

        auto results = LibraryResults().Children(); /* Collection of matching content or Library result rows */
        auto preview = LibraryPreview().Children(); /* Read-only preview state or portrait control for the current editor */

        results.Clear();
        preview.Clear();

        if (m_librarySection == LibrarySection::Data) {

            LibraryHeading().Text(L"Workspace data");
            Button archives; /* User control for archives in show Library View */

            archives.Content(box_value(L"Archived Cards"));
            archives.Click([this](auto const&, auto const&) {

                showArchivedCards();
            });

            results.Append(archives);
            std::size_t lists = 0; /* List records or identities belonging to the current Board */
            std::size_t cards = 0; /* Card records or locations matching the current view */

            /* Current board from m_workspace.boards; iteration preserves collection order */
            for (auto const& board : m_workspace.boards) {

                lists += board.lists.size();

                for (auto const& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

                    cards += list.cards.size();
                }
            }

            results.Append(libraryText(std::to_wstring(m_workspace.boards.size()) + L" Boards", 16, true));
            results.Append(libraryText(std::to_wstring(lists) + L" Lists", 16, true));
            results.Append(libraryText(std::to_wstring(cards) + L" Cards and Notes", 16, true));
            results.Append(libraryText(std::to_wstring(m_workspace.listTemplates.size()) + L" List templates", 16, true));
            preview.Append(libraryText(L"Local workspace file", 18, true));
            auto path = libraryText(m_workspacePath, 13); /* Filesystem location used for the current input or output operation */

            path.IsTextSelectionEnabled(true);
            preview.Append(path);

            return;
        }

        if (!content) {

            /* Whether the Library is presenting reusable templates */
            const bool templates = m_librarySection == LibrarySection::Templates;

            LibraryHeading().Text(templates ? L"Templates" : L"Examples");
            preview.Append(libraryText(templates ? L"Choose a template to preview it." : L"Choose an example to preview it."));
            /* Independent built-in examples used for preview and fresh copies */

            auto examples = templates ? std::vector<demo::List>{} : libraryExamples();
            /* Ordered records or child controls to display in this section */
            auto const& entries = templates ? m_workspace.listTemplates : examples;

            for (auto const& list : entries) { /* Current list from entries; iteration preserves collection order */

                if (!m_catalogQuery.empty() && !demo::ui::filterContains(list.title, m_catalogQuery)
                    && std::none_of(list.cards.begin(), list.cards.end(), [this](auto const& card) {

                           return demo::ui::filterContains(card.title, m_catalogQuery)
                               || demo::ui::filterContains(card.description, m_catalogQuery);
                       }))
                    continue;

                /* Single displayed result, action, or activity entry */

                auto row = libraryRow(list.title, std::to_wstring(list.cards.size()) + L" Cards");

                row.Click([this, list](auto const&, RoutedEventArgs const&) {

                    showLibraryList(list);
                });

                results.Append(row);
            }

            if (results.Size() == 0 && !m_catalogQuery.empty()) {

                results.Append(libraryText(L"No entries match this filter. Use Filter to adjust or clear it."));
            } else if (entries.empty()) {

                results.Append(libraryText(L"To save your first template, select a List in My content and choose Save as template."));
            }

            return;
        }

        LibraryHeading().Text(L"My content");
        preview.Append(libraryText(L"Select an item to preview it."));
        auto search = std::wstring(LibrarySearch().Text()); /* Library search text used to narrow the current results */
        auto first  = search.find_first_not_of(L" \t\r\n"); /* Beginning of the retained non-whitespace range */
        /* Normalized search text matched against retained workspace content */

        auto query = first == std::wstring::npos ? std::wstring{} : search.substr(first, search.find_last_not_of(L" \t\r\n") - first + 1);
        int kind   = LibraryKind().SelectedIndex(); /* Selected content/action kind controlling the available editor fields */
        /* Workspace content matching the current search or filter */
        auto matches = [&query](std::wstring const& value) {

            return containsSearchText(value, query);
        };

        if (kind >= 4) {

            preview.Clear();
            preview.Append(libraryText(L"Choose a Card to open its original workspace."));
            static constexpr wchar_t const* titles[] = {L"Recently viewed", L"Bookmarked", L"Due soon", L"By label"}; /* Content filters. */
            LibraryHeading().Text(titles[kind - 4]);
            results.Append(libraryText(L"All boards · use search to narrow these Cards.", 13));


            /** @struct     CardMatch
             *  @brief      Retains the original Card location while building a Library collection.
             */
            struct CardMatch
            {
                std::wstring boardId;  /* Original owning Board identity. */
                std::wstring listId;   /* Original containing List identity. */
                std::wstring location; /* Visible Board/List context. */

                demo::Card const* card; /* Saved Card retained until results are rebuilt. */
            };


            std::vector<CardMatch> cards;             /* Saved active Cards matching this Library collection and search. */
            const auto horizon = libraryDayOffset(7); /* Exclusive upper boundary: today plus seven calendar days. */
            const auto today   = libraryDayOffset(0); /* Current local date for due labels. */

            for (auto const& board : m_workspace.boards) {

                if (!m_libraryFilter.boardId.empty() && board.id != m_libraryFilter.boardId)
                    continue;

                for (auto const& list : board.lists) {

                    for (auto const& card : list.cards) {

                        if (!demo::ui::matchesCard(card, m_libraryFilter, today, horizon))
                            continue;

                        if (!matches(card.title) && !matches(card.description) && !matches(card.start) && !matches(card.due)
                            && std::none_of(card.labels.begin(), card.labels.end(), matches)) {

                            continue;
                        }

                        const auto due = card.due.substr(0, 10); /* Stored date prefix independent of optional time text. */

                        if ((kind == 4 && card.lastViewed.empty()) || (kind == 5 && !card.bookmarked)
                            || (kind == 6 && (card.completed || !demo::isValidCalendarDate(due) || due >= horizon))
                            || (kind == 7 && card.labels.empty())) {

                            continue;
                        }

                        cards.push_back({board.id, list.id, board.title + L" / " + list.title, &card});
                    }
                }
            }

            if (kind == 4 || kind == 6) {

                std::stable_sort(cards.begin(), cards.end(), [kind](auto const& a, auto const& b) {

                    return kind == 4 ? a.card->lastViewed > b.card->lastViewed : a.card->due < b.card->due;
                });

            }

            if (kind == 4 && cards.size() > 20) {

                cards.resize(20);
            }

            auto append = [this, results, today, kind](CardMatch const& match) {

                auto context = match.location; /* Source location plus due-date status for the Due soon collection. */

                if (kind == 6) {

                    const auto due = match.card->due.substr(0, 10); /* Explicit due day, including overdue Cards. */

                    context += std::wstring(L" · ") + (due < today ? L"Overdue " : due == today ? L"Due today · " : L"Due ") + due;
                }

                auto row = libraryRow(match.card->title, context); /* Opens the original Card, not a duplicate. */

                row.Click([this, boardId = match.boardId, listId = match.listId, id = match.card->id](auto const&, auto const&) {

                    showCard(boardId, listId, id);
                });

                results.Append(row);
            };

            if (kind == 7) {

                std::map<std::wstring, std::vector<CardMatch>> groups; /* Labels retain their names and may share a Card. */

                for (auto const& card : cards) {

                    for (auto const& name : card.card->labels) {

                        groups[name].push_back(card);
                    }
                }

                for (auto const& [name, entries] : groups) {

                    results.Append(libraryText(name, 16, true));

                    for (auto const& entry : entries) {

                        append(entry);
                    }
                }

            } else {

                for (auto const& card : cards) {

                    append(card);
                }
            }

            if (cards.empty()) {

                results.Append(libraryText(L"No matching Cards in this collection."));
            }

            return;
        }

        auto filterToday   = libraryDayOffset(0); /* Card-filter date lower bound. */
        auto filterHorizon = libraryDayOffset(7); /* Exclusive next-seven-days boundary. */

        for (auto const& board : m_workspace.boards) { /* Current board from m_workspace.boards; iteration preserves collection order */

            if (!m_libraryFilter.boardId.empty() && board.id != m_libraryFilter.boardId)
                continue;

            if (!m_libraryFilter.cardCriteria() && (kind <= 0 || kind == 1) && matches(board.title)) {

                auto row = libraryRow(board.title, L"Board"); /* Single displayed result, action, or activity entry */

                row.Click([this, title = board.title, id = board.id, count = board.lists.size()](auto const&, RoutedEventArgs const&) {

                    auto pane = LibraryPreview().Children(); /* Preview controls for the currently selected Library item */

                    pane.Clear();
                    pane.Append(libraryText(title, 20, true));
                    pane.Append(libraryText(std::to_wstring(count) + L" Lists"));
                    Button open; /* User control for open in show Library View */

                    open.Content(box_value(L"Open Board"));
                    open.Click([this, id](auto const&, RoutedEventArgs const&) {

                        openLibraryLocation(id, {});
                    });

                    pane.Append(open);
                });

                results.Append(row);
            }

            for (auto const& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

                if (!m_libraryFilter.cardCriteria() && (kind <= 0 || kind == 2) && matches(list.title)) {

                    auto row = libraryRow(list.title, L"List · " + board.title); /* Single displayed result, action, or activity entry */

                    row.Click([this, list, id = board.id](auto const&, RoutedEventArgs const&) {

                        showLibraryList(list, id);
                    });

                    results.Append(row);
                }

                if (kind > 0 && kind != 3) {

                    continue;
                }

                for (auto const& card : list.cards) { /* Current card from list.cards; iteration preserves collection order */

                    if (!demo::ui::matchesCard(card, m_libraryFilter, filterToday, filterHorizon))
                        continue;

                    if (!matches(card.title) && !matches(card.description) && !matches(card.start) && !matches(card.due)
                        && std::none_of(card.labels.begin(), card.labels.end(), matches)) {

                        continue;
                    }

                    auto location = board.title + L" / " + list.title; /* Owning Board/List/Card coordinates retained with a result */
                    auto row      = libraryRow(card.title, location);  /* Single displayed result, action, or activity entry */

                    row.Click([this, location, card, boardId = board.id, listId = list.id](auto const&, RoutedEventArgs const&) {

                        auto pane = LibraryPreview().Children(); /* Preview controls for the currently selected Library item */

                        pane.Clear();
                        pane.Append(libraryText(card.title, 20, true));
                        pane.Append(libraryText(location, 12));

                        if (!card.description.empty()) {

                            auto notes = libraryText(card.description); /* Wrapping Notes control for the selected Card */

                            notes.IsTextSelectionEnabled(true);
                            pane.Append(notes);
                        }

                        Button open; /* User control for open in show Library View */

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


    /** @fn         void MainWindow::openLibraryLocation(std::wstring const&, std::wstring const&)
     *  @brief      Opens the original Board or List through Plans
     *
     *  @param      boardId  Stable identity of the owning or destination Board
     *  @param      listId  Stable identity of the List containing the selected Card
     */
    void MainWindow::openLibraryLocation(std::wstring const& boardId, std::wstring const& listId)
    {
        selectBoard(boardId);

        if (m_workspace.selectedBoardId != boardId) {

            return;
        }

        m_planListId  = listId;
        m_currentView = listId.empty() ? WorkspaceView::Plans : WorkspaceView::PlanLists;
        showCurrentView();
        BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
    }


    /** @fn         void MainWindow::showLibraryList(demo::List const&, std::wstring const&)
     *  @brief      Previews a live List or offers to copy an example or template into a chosen Board
     *
     *  @param      list  List owning the Cards inspected or changed
     *  @param      boardId  Stable identity of the owning or destination Board
     */
    void MainWindow::showLibraryList(demo::List const& list, std::wstring const& boardId)
    {
        auto pane = LibraryPreview().Children(); /* Preview controls for the currently selected Library item */

        pane.Clear();
        pane.Append(libraryText(list.title, 20, true));

        if (!boardId.empty()) {

            Button open; /* User control for open in show Library List */

            open.Content(box_value(L"Open List"));
            open.Click([this, boardId, id = list.id](auto const&, RoutedEventArgs const&) {

                openLibraryLocation(boardId, id);
            });

            pane.Append(open);

            Button save; /* User control for save in show Library List */

            save.Content(box_value(L"Save as template"));
            save.Click([this, list, boardId](auto const&, RoutedEventArgs const&) {

                showTextPrompt(L"Save List as template", L"Template name", list.title, [this, list, boardId](std::wstring const& title) {

                    auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

                    updated.listTemplates.push_back(demo::copyListForPlanning(list, title));
                    m_librarySection = LibrarySection::Templates;
                    commitWorkspace(std::move(updated), L"Saved List template: " + title, {boardId});
                });

            });

            pane.Append(save);
        } else {

            ComboBox destination; /* Selected target location for the copied or moved content */

            destination.Header(box_value(L"Destination Board"));
            std::vector<std::wstring> ids; /* Stable identities corresponding to the displayed choices */

            /* Current board from m_workspace.boards; iteration preserves collection order */
            for (auto const& board : m_workspace.boards) {

                destination.Items().Append(box_value(board.title));

                if (board.id == m_workspace.selectedBoardId) {

                    destination.SelectedIndex(static_cast<int32_t>(ids.size()));
                }

                ids.push_back(board.id);
            }

            pane.Append(destination);

            Button add; /* User control for add in show Library List */

            add.Content(box_value(m_librarySection == LibrarySection::Examples ? L"Add a copy" : L"Create List from template"));
            add.Click([this, list, destination, ids = std::move(ids)](auto const&, RoutedEventArgs const&) {

                auto index = destination.SelectedIndex(); /* Position in the currently displayed or serialized collection */

                if (index >= 0 && static_cast<std::size_t>(index) < ids.size()) {

                    addLibraryList(list, ids[index]);
                }

            });

            pane.Append(add);
            pane.Append(libraryText(L"Adds a new List. Dates, checklist progress, and Activity start fresh.", 12));
        }

        for (auto const& card : list.cards) { /* Current card from list.cards; iteration preserves collection order */

            /* Single displayed result, action, or activity entry */

            auto row = libraryRow(card.title, card.description.empty() ? L"Open Card preview" : card.description);

            row.Click([this, card, cards = list.cards, boardId, listId = list.id](auto const&, auto const&) {

                if (boardId.empty()) {

                    showCardPreview(card, cards);
                } else {

                    showCard(boardId, listId, card.id);
                }

            });

            pane.Append(row);
        }

        if (list.cards.empty()) {

            pane.Append(libraryText(L"This List has no Cards."));
        }
    }


    /** @fn         void MainWindow::addLibraryList(demo::List const&, std::wstring const&)
     *  @brief      Creates a fresh List on the selected destination and opens the saved copy
     *
     *  @param      source  Original record or file retained while preparing the new result
     *  @param      boardId  Stable identity of the owning or destination Board
     */
    void MainWindow::addLibraryList(demo::List const& source, std::wstring const& boardId)
    {
        showTextPrompt(L"Create a List", L"List name", source.title, [this, source, boardId](std::wstring const& title) {

            auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */
            /* Board record owning the current Lists */

            auto board = std::find_if(updated.boards.begin(), updated.boards.end(), [&boardId](auto const& value) {

                return value.id == boardId;
            });

            if (board == updated.boards.end()) {

                throw std::logic_error("The destination Board could not be found.");
            }

            if (board->isWeekBoard) {

                /* Weekday List titles in the configured first-day order */
                auto weekdays   = demo::weekDayTitles(updated.weekStartsOnSunday);
                auto todayLists = demo::todayListTitles(); /* Permanent Day List titles used by the planning views */

                if (std::find(weekdays.begin(), weekdays.end(), title) != weekdays.end()
                    || std::find(todayLists.begin(), todayLists.end(), title) != todayLists.end()) {

                    throw std::logic_error("Choose a name outside the weekly Board's reserved Lists.");
                }
            }

            auto list = demo::copyListForPlanning(source, title); /* List record or identity used to locate the selected content */
            auto id   = list.id;                                  /* Stable identity retained across callbacks and model updates */

            board->lists.push_back(std::move(list));
            updated.selectedBoardId = boardId;
            commitWorkspace(std::move(updated), L"Created List from Library: " + title);
            openLibraryLocation(boardId, id);
        });

    }
}
