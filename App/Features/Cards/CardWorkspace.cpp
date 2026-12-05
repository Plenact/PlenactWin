/**************************************************************************************************/
/** @file       CardWorkspace.cpp
 *  @brief      Local desktop Card workspace and shared read-only template previews
 */
/**************************************************************************************************/

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

#include "pch.h"
#include "MainWindow.xaml.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <shobjidl.h>
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")
#include <microsoft.ui.xaml.window.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;


/**************************************************************************************************/
/** @name       Anonymous namespace (CardWorkspace.cpp)
 *  @brief      Card presentation, lookup, and file-selection helpers
 *  @details    Builds Card controls, normalizes editable values, resolves identities, and selects supported local files.
 */
/**************************************************************************************************/

namespace
{

    /********************************************************************************************/
    /** @fn         TextBlock cardText(std::wstring const& text, double size = 14)
     *  @brief      Creates readable wrapping text for Card details
     *
     *  @param      text  Text supplied for display or parsing by this helper
     *  @param      size  Requested text size in device-independent pixels
     */
    /********************************************************************************************/
    TextBlock cardText(std::wstring const& text, double size = 14)
    {

        TextBlock value; /* Current decoded value or display object being prepared for its caller */

        value.Text(text);
        value.FontSize(size);
        value.TextWrapping(TextWrapping::Wrap);

        if (size >= 18) {

            value.FontWeight(Windows::UI::Text::FontWeight{600});
        }

        return value;
    }


    /********************************************************************************************/
    /** @fn         Media::SolidColorBrush cardBrush(BYTE r, BYTE g, BYTE b)
     *  @brief      Creates an opaque brush from the supplied RGB channels
     *
     *  @param      r  Red channel of the opaque RGB brush
     *  @param      g  Green channel of the opaque RGB brush
     *  @param      b  Blue channel of the opaque RGB brush
     */
    /********************************************************************************************/
    Media::SolidColorBrush cardBrush(BYTE r, BYTE g, BYTE b)
    {

        return Media::SolidColorBrush(Windows::UI::Color{255, r, g, b});
    }


    /********************************************************************************************/
    /** @fn         Button cardButton(std::wstring const& text, std::function<void()> action)
     *  @brief      Creates an action button and registers its invocation callback
     *
     *  @param      text  Text supplied for display or parsing by this helper
     *  @param      action  Callback invoked when the associated control is selected
     */
    /********************************************************************************************/
    Button cardButton(std::wstring const& text, std::function<void()> action)
    {

        Button button; /* Action control returned to the caller */

        button.Content(box_value(text));
        button.Click([action](auto const&, auto const&) {

            action();
        });

        return button;
    }


    /********************************************************************************************/
    /** @fn         std::wstring cardTime()
     *  @brief      Formats the local time for retained Card comments and history
     */
    /********************************************************************************************/
    std::wstring cardTime()
    {

        SYSTEMTIME t{}; /* Local calendar time used to construct a recorded timestamp */

        GetLocalTime(&t);
        std::wostringstream out; /* Text stream assembling a formatted date or timestamp */

        out << t.wYear << L'-' << std::setfill(L'0') << std::setw(2) << t.wMonth << L'-' << std::setw(2) << t.wDay << L' ' << std::setw(2)
            << t.wHour << L':' << std::setw(2) << t.wMinute << L':' << std::setw(2) << t.wSecond;

        return out.str();
    }


    /********************************************************************************************/
    /** @fn         std::wstring trimCard(std::wstring value)
     *  @brief      Removes surrounding whitespace from editable Card text
     *
     *  @param      value  Input value inspected or transformed by this helper
     */
    /********************************************************************************************/
    std::wstring trimCard(std::wstring value)
    {

        auto first = value.find_first_not_of(L" \t\r\n"); /* Beginning of the retained non-whitespace range */

        return first == std::wstring::npos ? L"" : value.substr(first, value.find_last_not_of(L" \t\r\n") - first + 1);
    }


    /********************************************************************************************/
    /** @fn         std::vector<std::wstring> cardNames(std::wstring const& source)
     *  @brief      Normalizes a comma-separated list of manual names or labels
     *
     *  @param      source  Comma-separated names or labels entered in the editor
     */
    /********************************************************************************************/
    std::vector<std::wstring> cardNames(std::wstring const& source)
    {

        std::vector<std::wstring> values; /* Ordered values collected for the current conversion or UI selection */

        std::wistringstream input(source); /* Stream splitting comma-separated names into individual entries */
        std::wstring name;                 /* Display name or retained field text used by this component */

        while (std::getline(input, name, L',')) {

            name = trimCard(name);

            if (!name.empty() && std::find(values.begin(), values.end(), name) == values.end()) {

                values.push_back(name);
            }
        }

        return values;
    }


    /********************************************************************************************/
    /** @fn         std::wstring joinedNames(std::vector<std::wstring> const& names)
     *  @brief      Builds editable comma-separated text from retained names
     *
     *  @param      names  Ordered manual names or labels joined for editing
     */
    /********************************************************************************************/
    std::wstring joinedNames(std::vector<std::wstring> const& names)
    {

        std::wstring result; /* Result accumulated for the caller of this operation */

        for (auto const& name : names) { /* Current name from names; iteration preserves collection order */

            if (!result.empty()) {

                result += L", ";
            }

            result += name;
        }

        return result;
    }


    /********************************************************************************************/
    /** @fn         demo::Card* findWorkspaceCard(demo::Workspace& workspace, std::wstring const& boardId, std::wstring& listId,
     *             std::wstring const& id)
     *  @brief      Resolves an active Card by stable identity and updates its containing List identity
     *
     *  @param      workspace  Workspace owning the records used by this operation
     *  @param      boardId  Stable identity of the owning or destination Board
     *  @param      listId  Output identity of the List containing the matching active Card
     *  @param      id  Stable identity retained across callbacks and model updates
     */
    /********************************************************************************************/
    demo::Card* findWorkspaceCard(demo::Workspace& workspace, std::wstring const& boardId, std::wstring& listId, std::wstring const& id)
    {

        for (auto& board : workspace.boards) { /* Current board from workspace.boards; iteration preserves collection order */

            if (board.id != boardId) {

                continue;
            }

            for (auto& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

                for (auto& card : list.cards) { /* Current card from list.cards; iteration preserves collection order */

                    if (card.id == id) {

                        listId = list.id;

                        return &card;
                    }
                }
            }
        }

        return nullptr;
    }


    /********************************************************************************************/
    /** @fn         std::wstring nativePick(HWND owner, bool save)
     *  @brief      Selects a local input or export file through a native Windows dialog
     *
     *  @param      owner  Native application window owning the Windows file dialog
     *  @param      save  True selects an export destination; false selects an existing attachment
     */
    /********************************************************************************************/
    std::wstring nativePick(HWND owner, bool save)
    {

        com_ptr<IFileDialog> dialog;

        if (save) {

            dialog = create_instance<IFileSaveDialog>(CLSID_FileSaveDialog);
        } else {

            dialog = create_instance<IFileOpenDialog>(CLSID_FileOpenDialog);
        }

        DWORD options{}; /* Native file-dialog flags preserved while filesystem constraints are added */

        check_hresult(dialog->GetOptions(&options));
        check_hresult(dialog->SetOptions(options | FOS_FORCEFILESYSTEM | (save ? FOS_OVERWRITEPROMPT : FOS_FILEMUSTEXIST)));

        if (save) {

            /* Selected checklist action kind or native export file filter */
            COMDLG_FILTERSPEC type{L"Local Plenact Card (*.json)", L"*.json"};

            check_hresult(dialog->SetFileTypes(1, &type));
            check_hresult(dialog->SetDefaultExtension(L"json"));
            check_hresult(dialog->SetFileName(L"Plenact Card.json"));
        }

        check_hresult(dialog->SetTitle(save ? L"Export local Card metadata" : L"Attach a file to this Card"));
        auto result = dialog->Show(owner); /* Result accumulated for the caller of this operation */

        if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {

            return {};
        }

        check_hresult(result);
        com_ptr<IShellItem> item;
        check_hresult(dialog->GetResult(item.put()));
        PWSTR raw = nullptr; /* Shell-owned path text copied before releasing its allocation */

        check_hresult(item->GetDisplayName(SIGDN_FILESYSPATH, &raw));
        std::wstring path(raw); /* Filesystem location used for the current input or output operation */
        CoTaskMemFree(raw);

        return path;
    }


    /********************************************************************************************/
    /** @fn         bool imageFile(std::filesystem::path const& path)
     *  @brief      Checks whether a filename uses a supported cover-image extension
     *
     *  @param      path  Filesystem location used for the current input or output operation
     */
    /********************************************************************************************/
    bool imageFile(std::filesystem::path const& path)
    {

        auto ext = path.extension().wstring(); /* Normalized filename extension used to identify supported cover images */

        std::transform(ext.begin(), ext.end(), ext.begin(), ::towlower);

        return ext == L".png" || ext == L".jpg" || ext == L".jpeg" || ext == L".bmp";
    }


    /********************************************************************************************/
    /** @fn         bool webAddress(std::wstring const& url)
     *  @brief      Restricts checklist web actions to HTTP or HTTPS addresses
     *
     *  @param      url  Editable web address associated with a checklist action
     */
    /********************************************************************************************/
    bool webAddress(std::wstring const& url)
    {

        return url.rfind(L"https://", 0) == 0 || url.rfind(L"http://", 0) == 0;
    }
}


/**************************************************************************************************/
/** @namespace  winrt::Plenact::implementation
 *  @brief      Card workspace interactions and editing
 *  @details    Implements live Card details, read-only previews, attachments, checklists, discussion, and Card lifecycle commands.
 */
/**************************************************************************************************/

namespace winrt::Plenact::implementation
{

    /********************************************************************************************/
    /** @fn         void MainWindow::closeCardWorkspace()
     *  @brief      Closes the Card layer without changing its underlying navigation.
     */
    /********************************************************************************************/

    void MainWindow::closeCardWorkspace()
    {

        const bool wasOpen = CardOverlay().Visibility() == Visibility::Visible; /* Whether the Card layer had focus before it was hidden */

        CardOverlay().Visibility(Visibility::Collapsed);
        m_cardPreview.reset();
        m_cardPreviewContext.clear();

        if (wasOpen) {

            if (auto focused = m_cardReturnFocus.get()) {

                focused.Focus(FocusState::Programmatic);
            }
        }
    }


    /********************************************************************************************/
    /** @fn         void MainWindow::showCardPreview(demo::Card const& card, std::vector<demo::Card> const& context)
     *  @brief      Show card preview
     *
     *  @param      card  Card whose content is inspected or updated
     *  @param      context  Sibling preview Cards used to resolve links without editing live workspace data
     */
    /********************************************************************************************/
    void MainWindow::showCardPreview(demo::Card const& card, std::vector<demo::Card> const& context)
    {

        m_cardError.clear();

        if (auto focused = Input::FocusManager::GetFocusedElement(Root().XamlRoot()).try_as<Control>()) {

            m_cardReturnFocus = focused;
        }

        m_cardPreview        = card;
        m_cardPreviewContext = context;
        m_cardId             = card.id;
        renderCardWorkspace();
    }


    /********************************************************************************************/
    /** @fn         bool MainWindow::updateOpenCard(std::function<void(demo::Card&)> change, std::wstring const& action)
     *  @brief      Applies a local Card mutation atomically and records actual per-Card history.
     *
     *  @param      change  Mutation applied to an independent Card draft before persistence
     *  @param      action  Human-readable change text recorded in Card history
     */
    /********************************************************************************************/

    bool MainWindow::updateOpenCard(std::function<void(demo::Card&)> change, std::wstring const& action)
    {

        if (m_cardPreview) {

            return false;
        }

        try {

            const auto boardId = m_cardBoardId, /* Owning Board identity */
                cardId         = m_cardId;      /* Card identity */
            auto listId        = m_cardListId;  /* Stable identity of the List containing the selected Card */
            auto updated       = m_workspace;   /* Independent workspace draft; persisted before replacing live state */
            /* Card record being inspected or updated in this operation */
            auto card = findWorkspaceCard(updated, boardId, listId, cardId); /* Card record being inspected or updated in this operation */

            if (!card) {

                throw std::runtime_error("The Card is no longer available.");
            }

            change(*card);

            if (!action.empty()) {

                card->history.insert(card->history.begin(),
                                     {demo::createId(), action,
                                      m_workspace.profileDisplayName.empty() ? L"Local user" : m_workspace.profileDisplayName, cardTime()});
            }

            commitWorkspace(std::move(updated), action.empty() ? action : action + L": " + card->title, {boardId});
            m_cardError.clear();
            showCard(boardId, listId, cardId);

            return true;
        } catch (hresult_error const& error) {

            m_cardError = std::wstring(error.message());
        } catch (std::exception const& error) {

            m_cardError = std::wstring(to_hstring(error.what()));
        }

        renderCardWorkspace();

        return false;
    }


    /********************************************************************************************/
    /** @fn         void MainWindow::renderCardWorkspace()
     *  @brief      Builds the live Card workspace or the same layout as a read-only template preview.
     */
    /********************************************************************************************/

    void MainWindow::renderCardWorkspace()
    {

        /* Whether this render begins a newly visible panel interaction */

        const bool opening = CardOverlay().Visibility() != Visibility::Visible;
        /* Mutable live Card, absent when rendering a template preview */

        auto live = m_cardPreview ? nullptr : findWorkspaceCard(m_workspace, m_cardBoardId, m_cardListId, m_cardId);

        if (!m_cardPreview && !live) {

            closeCardWorkspace();
            showError(L"The Card is no longer available.");

            return;
        }

        const auto card    = m_cardPreview ? *m_cardPreview : *live; // UI callbacks never retain model references.
        const bool preview = m_cardPreview.has_value(); /* Read-only preview state or portrait control for the current editor */

        if (live && live->lastViewed != cardTime()) {

            try {

                /* Independent workspace draft; persisted before replacing live state */
                auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */
                /* List record or identity used to locate the selected content */

                auto list = m_cardListId;

                findWorkspaceCard(updated, m_cardBoardId, list, m_cardId)->lastViewed = cardTime();
                demo::saveWorkspaceStore(m_workspacePath, updated);
                live->lastViewed = cardTime();
            } catch (...) { /* A failed recent-visit write must not hide Card content. */

            }
        }

        auto host = CardWorkspaceHost(); /* Root container rebuilt for the current Card workspace */

        host.Children().Clear();
        host.RowDefinitions().Clear();
        RowDefinition top; /* Upper layout row or vertical coordinate of the current insertion target */

        top.Height(GridLengthHelper::Auto());
        host.RowDefinitions().Append(top);
        RowDefinition body; /* Layout row that receives the scrollable Card contents */

        body.Height(GridLength{1, GridUnitType::Star});
        host.RowDefinitions().Append(body);
        StackPanel header; /* Cover, title, and toolbar controls above the scrollable Card details */

        header.Spacing(10);
        header.Margin(Thickness{24, 18, 24, 14});

        if (!m_cardError.empty()) {

            /* Failure details or inline error control used by the current operation */

            auto error = cardText(L"Could not save: " + m_cardError);

            error.Foreground(cardBrush(160, 45, 45));
            header.Children().Append(error);
        }

        /* Selected image attachment used as the Card banner */

        auto cover = std::find_if(card.attachments.begin(), card.attachments.end(), [&card](auto const& a) {

            return a.id == card.coverAttachmentId;
        });

        if (cover != card.attachments.end()) {

            /* Filesystem value used for file during render Card Workspace */

            auto file = std::filesystem::path(m_workspacePath).parent_path() / L"attachments" / cover->fileName;

            if (std::filesystem::exists(file)) {

                Border coverFrame; /* Fixed-height viewport for the centered cover crop */

                coverFrame.Height(120);
                auto uri = L"file:///" + file.wstring();

                std::replace(uri.begin(), uri.end(), L'\\', L'/');
                Media::ImageBrush coverBrush; /* Image brush that fills the banner while preserving the cover aspect ratio */

                coverBrush.ImageSource(Media::Imaging::BitmapImage(Windows::Foundation::Uri(uri)));
                coverBrush.Stretch(Media::Stretch::UniformToFill);
                coverBrush.AlignmentY(Media::AlignmentY::Center);
                coverFrame.Background(coverBrush);
                header.Children().Append(coverFrame);
            } else {

                header.Children().Append(cardText(L"Cover image is unavailable on this device.", 12));
            }
        }

        Grid title;            /* Display title supplied to the current UI or record */
        ColumnDefinition fill; /* Flexible title column that consumes space left by the commands */

        fill.Width(GridLength{1, GridUnitType::Star});
        title.ColumnDefinitions().Append(fill);
        ColumnDefinition commands; /* Auto-sized column reserved for Card toolbar actions */

        commands.Width(GridLengthHelper::Auto());
        title.ColumnDefinitions().Append(commands);
        StackPanel names; /* Breadcrumb and title controls for the current Card */

        names.Spacing(6);
        /* Human-readable Board/List or preview location shown above the title */

        std::wstring context = preview ? L"Library / Read-only preview" : L"";

        if (!preview) {

            /* Current board from m_workspace.boards; iteration preserves collection order */
            for (auto const& board : m_workspace.boards) {

                if (board.id == m_cardBoardId) {

                    for (auto const& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

                        if (list.id == m_cardListId) {

                            context = board.title + L" / " + list.title;
                        }
                    }
                }
            }
        }

        names.Children().Append(cardText(context, 12));
        CheckBox completion; /* Card-level completion control, independent of checklist progress */

        completion.IsChecked(card.completed);
        completion.IsEnabled(!preview);
        completion.Content(cardText(card.title, 26));
        completion.Click([this](auto const& sender, auto const&) {

            const bool done = sender.as<CheckBox>().IsChecked().Value(); /* Requested completion state captured before rebuilding the UI */

            updateOpenCard(
                [done](auto& value) {

                    value.completed = done;
                },
                done ? L"Completed Card" : L"Reopened Card");
        });

        if (preview) {

            names.Children().Append(cardText(card.title, 26));
        } else {

            names.Children().Append(completion);
        }

        title.Children().Append(names);
        StackPanel tools; /* Compact Card commands kept outside the scrolling content */

        tools.Orientation(Orientation::Horizontal);
        tools.Spacing(6);
        Grid::SetColumn(tools, 1);

        if (!preview) {

            tools.Children().Append(cardButton(card.bookmarked ? L"Bookmarked" : L"Bookmark", [this, saved = card.bookmarked] {

                updateOpenCard(
                    [saved](auto& value) {

                        value.bookmarked = !saved;
                    },
                    saved ? L"Removed bookmark" : L"Bookmarked Card");
            }));
            Button more; /* Overflow control exposing less frequent Card actions */

            more.Content(box_value(L"..."));
            MenuFlyout menu; /* Transient command collection for the current control */
            /* Invocation callback or command line used by this operation */
            auto command = [&menu](std::wstring const& text, std::function<void()> action) {

                MenuFlyoutItem item; /* Checklist action or menu entry currently being inspected or rendered */

                item.Text(text);
                item.Click([action](auto const&, auto const&) {

                    action();
                });

                menu.Items().Append(item);
            };

            command(L"Move", [this] {

                transferOpenCard(false);
            });

            command(L"Copy", [this] {

                transferOpenCard(true);
            });

            command(L"Share / export metadata", [this] {

                exportOpenCard();
            });

            command(L"Archive", [this] {

                archiveOpenCard();
            });

            command(L"Archived Cards", [this] {

                showArchivedCards();
            });

            command(L"Remove cover", [this] {

                updateOpenCard(
                    [](auto& c) {

                        c.coverAttachmentId.clear();
                    },
                    L"Removed cover");
            });

            more.Flyout(menu);
            tools.Children().Append(more);
        }

        tools.Children().Append(cardButton(m_cardActivityVisible ? L"Hide activity" : L"Show activity", [this] {

            m_cardActivityVisible = !m_cardActivityVisible;
            renderCardWorkspace();
        }));
        /* Action returning keyboard focus to the Card opener */
        auto close = cardButton(L"Close", [this] {

            closeCardWorkspace();
        });

        Automation::AutomationProperties::SetName(close, L"Close Card");
        tools.Children().Append(close);
        title.Children().Append(tools);
        header.Children().Append(title);

        if (!preview) {

            StackPanel actions; /* Related action controls or retained checklist actions for this component */

            actions.Orientation(Orientation::Horizontal);
            actions.Spacing(6);
            actions.Children().Append(cardButton(L"Edit title", [this] {

                editCardField(0);
            }));
            actions.Children().Append(cardButton(L"Dates", [this] {

                editCardField(4);
            }));
            actions.Children().Append(cardButton(L"Checklist", [this] {

                showTextPrompt(L"Add checklist", L"Checklist title", L"", [this](auto const& text) {

                    if (!updateOpenCard(
                            [&text](auto& c) {

                                c.checklists.push_back({text, {}, demo::createId()});
                            },
                            L"Added checklist")) {

                        throw std::runtime_error(to_string(m_cardError));
                    }

                });

            }));
            actions.Children().Append(cardButton(L"Attachment", [this] {

                attachCardFile();
            }));
            actions.Children().Append(cardButton(L"Location", [this] {

                editCardField(3);
            }));
            header.Children().Append(actions);
        }

        host.Children().Append(header);
        Grid columns; /* Layout that separates working content from discussion */

        columns.ColumnSpacing(20);
        columns.Margin(Thickness{24, 0, 24, 20});
        Grid::SetRow(columns, 1);
        const bool compact = Root().ActualWidth() < 850; /* Whether the viewport requires discussion below the main content */

        if (!compact && m_cardActivityVisible) {

            ColumnDefinition main; /* Primary Card-details column width definition */

            main.Width(GridLength{1.65, GridUnitType::Star});
            columns.ColumnDefinitions().Append(main);
            ColumnDefinition rail; /* Comments and history column width definition */

            rail.Width(GridLength{1, GridUnitType::Star});
            columns.ColumnDefinitions().Append(rail);
        }

        StackPanel main; /* Display surface grouping main in render Card Workspace */

        main.Spacing(14);
        StackPanel meta; /* Member and label groups displayed above the Card Notes */

        meta.Orientation(Orientation::Horizontal);
        meta.Spacing(18);

        for (int field : {1, 2}) { /* Current field from {1, 2}; iteration preserves collection order */

            StackPanel section; /* Display surface grouping section in render Card Workspace */

            section.Spacing(6);
            section.MaxWidth(340);
            section.Children().Append(cardText(field == 1 ? L"Members (local assignments)" : L"Labels", 14));
            /* Ordered values collected for the current conversion or UI selection */

            auto const& values = field == 1 ? card.members : card.labels;

            if (values.empty()) {

                section.Children().Append(cardText(field == 1 ? L"No members assigned" : L"No labels", 12));
            }

            StackPanel badges; /* Compact row of member or label chips */

            badges.Orientation(Orientation::Horizontal);
            badges.Spacing(6);
            section.Children().Append(badges);

            for (auto const& value : values) { /* Current value from values; iteration preserves collection order */

                Border pill; /* Visual badge for one member or label */

                pill.CornerRadius(CornerRadius{6, 6, 6, 6});
                pill.Padding(Thickness{9, 5, 9, 5});
                auto shade = std::hash<std::wstring>{}(value) % 3; /* Stable palette slot derived from the displayed label text */

                pill.Background(field == 1   ? cardBrush(234, 239, 231)
                                : shade == 0 ? cardBrush(215, 234, 213)
                                : shade == 1 ? cardBrush(249, 228, 180)
                                             : cardBrush(204, 230, 237));
                pill.Child(cardText(value, 13));
                badges.Children().Append(pill);
            }

            if (!preview) {

                section.Children().Append(cardButton(L"Edit", [this, field] {

                    editCardField(field);
                }));
            }

            meta.Children().Append(section);
        }

        main.Children().Append(meta);

        if (!card.start.empty() || !card.due.empty()) {

            main.Children().Append(cardText(L"Start: " + (card.start.empty() ? L"Not set" : card.start) + L"    Due: "
                                                + (card.due.empty() ? L"Not set" : card.due),
                                            13));
        }

        if (!card.location.empty()) {

            main.Children().Append(cardText(L"Location: " + card.location, 14));
            main.Children().Append(cardButton(L"Open location in Maps", [place = card.location] {

                auto address = L"https://www.bing.com/maps?q=" + std::wstring(Windows::Foundation::Uri::EscapeComponent(place));

                ShellExecuteW(nullptr, L"open", address.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }));
        }

        StackPanel notes; /* Display surface grouping notes in render Card Workspace */

        notes.Spacing(8);
        notes.Children().Append(cardText(L"Notes", 18));
        /* Selectable Notes text displayed in the Card workspace */

        auto writing = cardText(card.description.empty() ? L"Add the context that helps you move forward." : card.description);

        writing.IsTextSelectionEnabled(true);
        notes.Children().Append(writing);

        if (!preview) {

            notes.Children().Append(cardButton(L"Edit Notes", [this] {

                editCardField(5);
            }));
        }

        main.Children().Append(notes);

        /* Traversal index ci; loop continues while ci < card.checklists.size() */
        for (std::size_t ci = 0; ci < card.checklists.size(); ++ci) {

            auto const& checklist = card.checklists[ci]; /* Checklist whose actions and completion progress are being rendered */
            StackPanel section;                          /* Display surface grouping section in render Card Workspace */

            section.Spacing(8);
            section.Children().Append(cardText(checklist.title, 18));
            /* Requested completion state captured before rebuilding the UI */

            auto done = std::count_if(checklist.items.begin(), checklist.items.end(), [](auto const& i) {

                return i.completed;
            });

            section.Children().Append(
                cardText(std::to_wstring(done) + L" of " + std::to_wstring(checklist.items.size()) + L" complete", 12));
            ProgressBar progress; /* Checklist completion indicator; does not complete the Card */

            progress.Minimum(0);
            progress.Maximum(100);
            progress.Value(checklist.items.empty() ? 0.0 : 100.0 * done / checklist.items.size());
            progress.Foreground(cardBrush(102, 145, 91));
            section.Children().Append(progress);

            /* Traversal index ii; loop continues while ii < checklist.items.size() */
            for (std::size_t ii = 0; ii < checklist.items.size(); ++ii) {

                auto const& item = checklist.items[ii]; /* Checklist action or menu entry currently being inspected or rendered */
                Grid row;                               /* Single displayed result, action, or activity entry */
                ColumnDefinition actionColumn;          /* Flexible column holding a checklist action and its text */

                actionColumn.Width(GridLength{1, GridUnitType::Star});
                row.ColumnDefinitions().Append(actionColumn);
                ColumnDefinition linkColumn; /* Auto-sized column holding link and edit actions */

                linkColumn.Width(GridLengthHelper::Auto());
                row.ColumnDefinitions().Append(linkColumn);
                CheckBox check; /* Completion control for one checklist action */

                check.IsChecked(item.completed);
                check.IsEnabled(!preview);
                check.Content(cardText(item.title));
                check.Click([this, ci, ii](auto const& sender, auto const&) {

                    /* Requested completion state captured before rebuilding the UI */

                    bool done = sender.as<CheckBox>().IsChecked().Value();

                    updateOpenCard(
                        [=](auto& c) {

                            c.checklists.at(ci).items.at(ii).completed = done;
                        },
                        done ? L"Completed checklist action" : L"Reopened checklist action");
                });

                row.Children().Append(check);
                StackPanel links; /* Navigation and edit actions associated with a checklist item */

                links.Orientation(Orientation::Horizontal);
                links.Spacing(4);
                Grid::SetColumn(links, 1);

                if (!item.url.empty() && webAddress(item.url)) {

                    links.Children().Append(cardButton(L"Open link", [url = item.url] {

                        ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    }));
                } else if (!item.targetCardId.empty()) {

                    links.Children().Append(cardButton(L"Open Card", [this, id = item.targetCardId] {

                        if (m_cardPreview) {

                            /* Destination selected for the current Card or collection operation */
                            auto target =
                                std::find_if(m_cardPreviewContext.begin(), m_cardPreviewContext.end(), [&id](auto const& candidate) {

                                    return candidate.id == id;
                                });

                            if (target != m_cardPreviewContext.end()) {

                                const auto selected = *target; /* Selected input, record, or identity retained before rebuilding the UI */
                                /* Human-readable Board/List or preview location shown above the title */

                                const auto context = m_cardPreviewContext;

                                showCardPreview(selected, context);

                                return;
                            }
                        }

                        /* Current b from m_workspace.boards; iteration preserves collection order */
                        for (auto const& b : m_workspace.boards) {

                            for (auto const& l : b.lists) { /* Current l from b.lists; iteration preserves collection order */

                                for (auto const& c : l.cards) { /* Current c from l.cards; iteration preserves collection order */

                                    if (c.id == id) {

                                        showCard(b.id, l.id, c.id);

                                        return;
                                    }
                                }
                            }
                        }

                        showError(L"The linked Card is unavailable.");
                    }));
                } else if (item.kind != L"Action") {

                    links.Children().Append(cardText(item.kind, 11));
                }

                if (!preview) {

                    links.Children().Append(cardButton(L"Edit", [this, ci, ii] {

                        editChecklistAction(ci, ii);
                    }));
                }

                row.Children().Append(links);
                section.Children().Append(row);
            }

            if (!preview) {

                section.Children().Append(cardButton(L"+ Add an action", [this, ci] {

                    editChecklistAction(ci, static_cast<std::size_t>(-1));
                }));
            }

            main.Children().Append(section);
        }

        if (!card.attachments.empty()) {

            main.Children().Append(cardText(L"Attachments", 18));

            /* Current attachment from card.attachments; iteration preserves collection order */
            for (auto const& attachment : card.attachments) {

                StackPanel row; /* Single displayed result, action, or activity entry */

                row.Spacing(4);
                row.Children().Append(cardText(attachment.name));
                /* Filesystem location used for the current input or output operation */

                auto path = std::filesystem::path(m_workspacePath).parent_path() / L"attachments" / attachment.fileName;

                if (std::filesystem::exists(path)) {

                    row.Children().Append(cardButton(L"Open file", [this, path] {

                        auto result = /* Result accumulated for the caller of this operation */
                            reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL));

                        if (result <= 32) {

                            showError(L"Windows could not open this attachment.");
                        }

                    }));

                    if (attachment.image && !preview) {

                        row.Children().Append(cardButton(L"Use as cover", [this, id = attachment.id] {

                            updateOpenCard(
                                [id](auto& c) {

                                    c.coverAttachmentId = id;
                                },
                                L"Changed cover");
                        }));
                    }

                } else {

                    row.Children().Append(cardText(L"Original file unavailable on this device", 12));
                }

                main.Children().Append(row);
            }
        }

        StackPanel activity; /* Discussion and retained change-history controls */

        activity.Spacing(12);
        activity.Children().Append(cardText(L"Comments & History", 20));

        if (!preview) {

            TextBox draft; /* Unposted comment text retained while the Card UI is rebuilt */

            draft.AcceptsReturn(true);
            draft.TextWrapping(TextWrapping::Wrap);
            draft.MinHeight(76);
            draft.MaxHeight(160);
            draft.PlaceholderText(L"Write a comment...");
            draft.Text(m_cardCommentDrafts[card.id]);
            draft.TextChanged([this, id = card.id](auto const& sender, auto const&) {

                m_cardCommentDrafts[id] = std::wstring(sender.as<TextBox>().Text());
            });

            activity.Children().Append(draft);
            activity.Children().Append(cardButton(L"Post", [this, draft] {

                auto text = trimCard(std::wstring(draft.Text())); /* Prepared text read from the current draft or assembled for display */

                if (text.empty()) {

                    return;
                }

                /* Local display name recorded with this comment or change */

                auto author = m_workspace.profileDisplayName.empty() ? L"Local user" : m_workspace.profileDisplayName;

                if (updateOpenCard(
                        [text, author](auto& c) {

                            c.comments.insert(c.comments.begin(), {demo::createId(), text, author, cardTime()});
                        },
                        L"Added comment")) {

                    m_cardCommentDrafts[m_cardId].clear();
                    renderCardWorkspace();
                }

            }));
        }

        auto events = card.history; /* Combined comment/history entries sorted by their retained timestamps */

        events.insert(events.end(), card.comments.begin(), card.comments.end());
        std::stable_sort(events.begin(), events.end(), [](auto const& a, auto const& b) {

            return a.timestamp > b.timestamp;
        });

        if (events.empty()) {

            activity.Children().Append(cardText(preview ? L"New copies start with fresh comments and history."
                                                        : L"Your comments and saved Card changes will appear here.",
                                                13));
        }

        for (auto const& event : events) { /* Current event from events; iteration preserves collection order */

            Border entry; /* Record or display row currently being added to its ordered collection */

            entry.Background(cardBrush(255, 253, 249));
            entry.Padding(Thickness{12, 10, 12, 10});
            entry.CornerRadius(CornerRadius{8, 8, 8, 8});
            StackPanel content; /* Child controls owned by the current editor or preview */

            content.Spacing(5);
            content.Children().Append(cardText(event.author, 13));
            content.Children().Append(cardText(event.text));
            content.Children().Append(cardText(event.timestamp.empty() ? L"Example discussion" : event.timestamp, 11));
            entry.Child(content);
            activity.Children().Append(entry);
        }

        auto scrolling =                                        /* Factory for independently scrollable Card columns */
            [](UIElement const& content) {                      /* Factory for independently scrollable Card columns */

                                           ScrollViewer scroll; /* Scrollable container for content that can exceed the viewport */

                                           scroll.Content(content);
                                           scroll.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
                                           scroll.HorizontalScrollMode(ScrollMode::Disabled);
                                           scroll.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);

                                           return scroll;
            };

        if (compact || !m_cardActivityVisible) {

            if (m_cardActivityVisible) {

                main.Children().Append(activity);
            }

            columns.Children().Append(scrolling(main));
        } else {

            columns.Children().Append(scrolling(main));
            Border rail; /* Display surface grouping rail in render Card Workspace */

            rail.Background(cardBrush(239, 242, 228));
            rail.Padding(Thickness{16, 14, 16, 14});
            rail.CornerRadius(CornerRadius{10, 10, 10, 10});
            rail.Child(scrolling(activity));
            Grid::SetColumn(rail, 1);
            columns.Children().Append(rail);
        }

        host.Children().Append(columns);
        CardOverlay().Visibility(Visibility::Visible);

        if (opening) {

            close.Focus(FocusState::Programmatic);
        }
    }


    /********************************************************************************************/
    /** @fn         void MainWindow::editCardField(int field)
     *  @brief      Explicit Save/Cancel editor shared by Card metadata and Notes.
     *
     *  @param      field  Editor selector: 0 title, 1 members, 2 labels, 3 location, 4 dates, 5 Notes
     */
    /********************************************************************************************/

    void MainWindow::editCardField(int field)
    {

        if (m_cardPreview) {

            return;
        }

        auto listId = m_cardListId; /* Stable identity of the List containing the selected Card */
        /* Original record or file retained while preparing the new result */

        auto source = findWorkspaceCard(m_workspace, m_cardBoardId, listId, m_cardId);

        if (!source) {

            return;
        }

        auto card = *source;  /* Card record being inspected or updated in this operation */
        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.PrimaryButtonText(L"Save");
        dialog.CloseButtonText(L"Cancel");
        /* Display headings indexed by the selected metadata field */

        const std::wstring titles[]{L"Card title", L"Members (manual local names)", L"Labels", L"Location", L"Dates", L"Notes"};

        dialog.Title(box_value(titles[field]));
        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(10);
        TextBox input; /* Draft text field for input; persisted only after explicit Save */

        input.Text(field == 0   ? card.title
                   : field == 1 ? joinedNames(card.members)
                   : field == 2 ? joinedNames(card.labels)
                   : field == 3 ? card.location
                                : card.description);
        input.MaxLength(field == 5 ? 100000 : 2000);

        if (field == 5) {

            input.AcceptsReturn(true);
            input.TextWrapping(TextWrapping::Wrap);
            input.MinHeight(180);
            input.MaxHeight(360);
        }

        TextBox start,   /* Start-date editor */
            due;         /* Due-date editor */
        TextBlock error; /* Failure details or inline error control used by the current operation */

        error.TextWrapping(TextWrapping::Wrap);

        if (field == 4) {

            start.Header(box_value(L"Start (YYYY-MM-DD)"));
            due.Header(box_value(L"Due (YYYY-MM-DD)"));
            start.Text(card.start.substr(0, 10));
            due.Text(card.due.substr(0, 10));
            content.Children().Append(start);
            content.Children().Append(due);
            content.Children().Append(cardText(L"Blank clears a date. Existing time text is retained when its date is unchanged.", 12));
        } else {

            content.Children().Append(input);

            if (field == 1 || field == 2) {

                content.Children().Append(cardText(L"Separate names with commas. Clear the field to remove all.", 12));
            }
        }

        content.Children().Append(error);
        dialog.Content(content);
        dialog.PrimaryButtonClick(
            [this, field, input, start, due, error, card](auto const&, ContentDialogButtonClickEventArgs const& args) {

                auto text = trimCard(std::wstring(input.Text())); /* Prepared text read from the current draft or assembled for display */
                /* Normalized starting date or source position used for the change */

                auto from = trimCard(std::wstring(start.Text())), /* Original or edited start-date text */
                    to    = trimCard(std::wstring(due.Text()));   /* Original or edited due-date text */

                if ((field == 0 && text.empty())
                    || (field == 4
                        && ((!from.empty() && !demo::isValidCalendarDate(from)) || (!to.empty() && !demo::isValidCalendarDate(to))
                            || (!from.empty() && !to.empty() && from > to)))) {

                    error.Text(L"Enter a title, or valid dates with start on or before due.");
                    args.Cancel(true);

                    return;
                }

                /* History messages indexed by the metadata field being saved */

                const std::wstring changes[]{L"Renamed Card",     L"Updated members", L"Updated labels",
                                             L"Updated location", L"Updated dates",   L"Updated Notes"};

                if (!updateOpenCard(
                        [=](auto& value) {

                            if (field == 0) {

                                value.title = text;
                            } else if (field == 1) {

                                value.members = cardNames(text);
                            } else if (field == 2) {

                                value.labels = cardNames(text);
                            } else if (field == 3) {

                                value.location = text;
                            } else if (field == 4) {

                                value.start = from == card.start.substr(0, 10) ? card.start : from;
                                value.due   = to == card.due.substr(0, 10) ? card.due : to;
                            } else {

                                value.description = std::wstring(input.Text());
                            }

                        },
                        changes[field])) {

                    error.Text(m_cardError);
                    args.Cancel(true);
                }

            });

        dialog.ShowAsync();
    }


    /********************************************************************************************/
    /** @fn         void MainWindow::editChecklistAction(std::size_t ci, std::size_t ii)
     *  @brief      Edits standard, web-link, and linked-Card checklist actions without copying targets.
     *
     *  @param      ci  Index of the checklist in the open Card
     *  @param      ii  Index of the action within the selected checklist
     */
    /********************************************************************************************/

    void MainWindow::editChecklistAction(std::size_t ci, std::size_t ii)
    {

        auto listId = m_cardListId; /* Stable identity of the List containing the selected Card */
        /* Original record or file retained while preparing the new result */

        auto source = findWorkspaceCard(m_workspace, m_cardBoardId, listId, m_cardId);

        if (!source || ci >= source->checklists.size()) {

            return;
        }

        /* Whether the action editor creates a new item instead of replacing one */

        bool adding = ii == static_cast<std::size_t>(-1);

        demo::ChecklistItem item = adding ? demo::ChecklistItem{} : source->checklists[ci].items.at(ii);
        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(adding ? L"Add checklist action" : L"Edit checklist action"));
        dialog.PrimaryButtonText(L"Save");
        dialog.CloseButtonText(L"Cancel");
        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(10);
        TextBox title; /* Display title supplied to the current UI or record */

        title.Header(box_value(L"Action"));
        title.Text(item.title);
        title.MaxLength(2000);
        content.Children().Append(title);
        ComboBox kind; /* Selected content/action kind controlling the available editor fields */

        kind.Header(box_value(L"Action type"));

        /* Current name from {L"Action", L"Web link", L"Linked card"}; iteration preserves collection order */
        for (auto name : {L"Action", L"Web link", L"Linked card"}) {

            kind.Items().Append(box_value(name));
        }

        kind.SelectedIndex(!item.url.empty() ? 1 : !item.targetCardId.empty() ? 2 : 0);
        content.Children().Append(kind);
        TextBox url; /* Editable web address associated with a checklist action */

        url.Header(box_value(L"Web address (https://...)"));
        url.Text(item.url);
        content.Children().Append(url);
        ComboBox target; /* User control for target in edit Checklist Action */

        target.Header(box_value(L"Linked Card"));
        target.MaxWidth(440);
        std::vector<std::wstring> ids; /* Stable identities corresponding to the displayed choices */

        for (auto const& b : m_workspace.boards) { /* Current b from m_workspace.boards; iteration preserves collection order */

            for (auto const& l : b.lists) { /* Current l from b.lists; iteration preserves collection order */

                for (auto const& c : l.cards) { /* Current c from l.cards; iteration preserves collection order */

                    if (c.id == m_cardId) {

                        continue;
                    }

                    target.Items().Append(box_value(b.title + L" / " + l.title + L" / " + c.title));
                    ids.push_back(c.id);

                    if (c.id == item.targetCardId) {

                        target.SelectedIndex(static_cast<int>(ids.size() - 1));
                    }
                }
            }
        }

        content.Children().Append(target);
        /* Updates dependent action-editor fields for the selected action type */
        auto visibility = [kind, url, target] {

            url.Visibility(kind.SelectedIndex() == 1 ? Visibility::Visible : Visibility::Collapsed);
            target.Visibility(kind.SelectedIndex() == 2 ? Visibility::Visible : Visibility::Collapsed);
        };

        visibility();
        kind.SelectionChanged([url, target](auto const& sender, auto const&) {

            /* Selected input, record, or identity retained before rebuilding the UI */

            auto selected = sender.as<ComboBox>().SelectedIndex();

            url.Visibility(selected == 1 ? Visibility::Visible : Visibility::Collapsed);
            target.Visibility(selected == 2 ? Visibility::Visible : Visibility::Collapsed);
        });

        TextBlock error; /* Failure details or inline error control used by the current operation */

        error.TextWrapping(TextWrapping::Wrap);
        content.Children().Append(error);
        dialog.Content(content);
        dialog.PrimaryButtonClick(
            [this, ci, ii, adding, item, title, kind, url, target, ids, error](auto const&, ContentDialogButtonClickEventArgs const& args) {

                /* Prepared text read from the current draft or assembled for display */
                auto text     = trimCard(std::wstring(title.Text()));
                auto address  = trimCard(std::wstring(url.Text())); /* Normalized web address checked before opening or saving */
                auto type     = kind.SelectedIndex();               /* Selected checklist action kind or native export file filter */
                auto selected = target.SelectedIndex(); /* Selected input, record, or identity retained before rebuilding the UI */

                if (text.empty() || (type == 1 && !webAddress(address))
                    || (type == 2 && (selected < 0 || static_cast<std::size_t>(selected) >= ids.size()))) {

                    error.Text(L"Enter action text and choose a valid web address or linked Card.");
                    args.Cancel(true);

                    return;
                }

                auto updated = item; /* Independent workspace draft; persisted before replacing live state */

                updated.title = text;

                if (updated.id.empty()) {

                    updated.id = demo::createId();
                }

                updated.kind         = type == 1 ? L"Web link" : type == 2 ? L"Linked card" : L"Action";
                updated.url          = type == 1 ? address : L"";
                updated.targetCardId = type == 2 ? ids[selected] : L"";

                if (!updateOpenCard(
                        [=](auto& c) {

                            if (adding) {

                                c.checklists.at(ci).items.push_back(updated);
                            } else {

                                c.checklists.at(ci).items.at(ii) = updated;
                            }

                        },
                        adding ? L"Added checklist action" : L"Edited checklist action")) {

                    error.Text(m_cardError);
                    args.Cancel(true);
                }

            });

        dialog.ShowAsync();
    }


    /********************************************************************************************/
    /** @fn         void MainWindow::transferOpenCard(bool copy)
     *  @brief      Moves or independently copies a Card to an explicitly chosen destination List.
     *
     *  @param      copy  True creates a fresh Card copy; false relocates the existing Card
     */
    /********************************************************************************************/

    void MainWindow::transferOpenCard(bool copy)
    {

        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(copy ? L"Copy Card" : L"Move Card"));
        dialog.PrimaryButtonText(copy ? L"Copy" : L"Move");
        dialog.CloseButtonText(L"Cancel");
        ComboBox choice; /* Current destination or archived-Card selection control */

        choice.Header(box_value(L"Destination List"));
        choice.MaxWidth(500);
        /* Board/List identity pairs corresponding to the displayed destinations */

        std::vector<std::pair<std::wstring, std::wstring>> targets;

        for (auto const& b : m_workspace.boards) { /* Current b from m_workspace.boards; iteration preserves collection order */

            for (auto const& l : b.lists) { /* Current l from b.lists; iteration preserves collection order */

                choice.Items().Append(box_value(b.title + L" / " + l.title));
                targets.emplace_back(b.id, l.id);
            }
        }

        if (!targets.empty()) {

            choice.SelectedIndex(0);
        }

        StackPanel editor; /* Controls and inline failures owned by the current modal editor */

        editor.Spacing(10);
        editor.Children().Append(choice);
        TextBlock failure; /* Inline operation failure presented without nesting another modal */

        failure.TextWrapping(TextWrapping::Wrap);
        editor.Children().Append(failure);
        dialog.Content(editor);
        dialog.PrimaryButtonClick([this, copy, choice, targets, failure](auto const&, ContentDialogButtonClickEventArgs const& args) {

            auto index = choice.SelectedIndex(); /* Position in the currently displayed or serialized collection */

            if (index < 0 || static_cast<std::size_t>(index) >= targets.size()) {

                args.Cancel(true);

                return;
            }

            try {

                auto updated    = m_workspace;  /* Independent workspace draft; persisted before replacing live state */
                auto sourceList = m_cardListId; /* Identity of the List containing the Card before the transfer */
                /* Original record or file retained while preparing the new result */

                auto source = findWorkspaceCard(updated, m_cardBoardId, sourceList, m_cardId);

                if (!source) {

                    throw std::runtime_error("Source Card is unavailable.");
                }

                auto card        = *source;        /* Card record being inspected or updated in this operation */
                auto destination = targets[index]; /* Selected target location for the copied or moved content */

                if (copy) {

                    demo::List temporary{L"", L"Copy", {card}};
                    /* Independent copied content with newly allocated owned identities */

                    auto fresh = demo::copyListForPlanning(temporary, L"Copy");
                    auto from  = card.start, /* Original or edited start-date text */
                        to     = card.due;   /* Original or edited due-date text */
                    card       = fresh.cards.front();
                    card.start = from;
                    card.due   = to;
                } else {

                    for (auto& b : updated.boards) { /* Current b from updated.boards; iteration preserves collection order */

                        if (b.id == m_cardBoardId) {

                            for (auto& l : b.lists) { /* Current l from b.lists; iteration preserves collection order */

                                if (l.id == sourceList) {

                                    l.cards.erase(std::remove_if(l.cards.begin(), l.cards.end(),
                                                                 [this](auto const& c) {

                                                                     return c.id == m_cardId;
                                                                 }),
                                                  l.cards.end());
                                }
                            }
                        }
                    }
                }

                auto id = card.id; /* Stable identity retained across callbacks and model updates */

                card.history.insert(card.history.begin(),
                                    {demo::createId(), copy ? L"Copied Card" : L"Moved Card",
                                     updated.profileDisplayName.empty() ? L"Local user" : updated.profileDisplayName, cardTime()});

                for (auto& b : updated.boards) { /* Current b from updated.boards; iteration preserves collection order */

                    if (b.id == destination.first) {

                        for (auto& l : b.lists) { /* Current l from b.lists; iteration preserves collection order */

                            if (l.id == destination.second) {

                                l.cards.push_back(card);
                            }
                        }
                    }
                }

                commitWorkspace(std::move(updated), (copy ? L"Copied Card: " : L"Moved Card: ") + card.title,
                                {m_cardBoardId, destination.first});
                showCard(destination.first, destination.second, id);
            } catch (std::exception const& e) {

                failure.Text(to_hstring(e.what()));
                args.Cancel(true);
            } catch (hresult_error const& e) {

                failure.Text(e.message());
                args.Cancel(true);
            }

        });

        dialog.ShowAsync();
    }


    /********************************************************************************************/
    /** @fn         void MainWindow::archiveOpenCard()
     *  @brief      Archives without deleting; all supporting Card content is retained in its List.
     */
    /********************************************************************************************/

    void MainWindow::archiveOpenCard()
    {

        try {

            auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */
            std::wstring archivedTitle; /* Card title captured before moving it to the archive. */
            bool found = false;         /* Whether a matching active Card has been located */

            for (auto& b : updated.boards) { /* Current b from updated.boards; iteration preserves collection order */

                if (b.id == m_cardBoardId) {

                    for (auto& l : b.lists) { /* Current l from b.lists; iteration preserves collection order */

                        /* Card record being inspected or updated in this operation */

                        auto card = std::find_if(l.cards.begin(), l.cards.end(), [this](auto const& c) {

                            return c.id == m_cardId;
                        });

                        if (card != l.cards.end()) {

                            archivedTitle = card->title;
                            auto retained = *card; /* Content snapshot preserved before removing it from the active collection */

                            retained.history.insert(retained.history.begin(),
                                                    {demo::createId(), L"Archived Card", updated.profileDisplayName, cardTime()});
                            l.archivedCards.push_back(std::move(retained));
                            l.cards.erase(card);
                            found = true;
                            break;
                        }
                    }
                }
            }

            if (found) {

                commitWorkspace(std::move(updated), L"Archived Card: " + archivedTitle, {m_cardBoardId});
            }

        } catch (std::exception const& e) {

            showError(std::wstring(to_hstring(e.what())));
        } catch (hresult_error const& e) {

            showError(std::wstring(e.message()));
        }
    }


    /********************************************************************************************/
    /** @fn         void MainWindow::showArchivedCards()
     *  @brief      Show archived cards
     */
    /********************************************************************************************/
    void MainWindow::showArchivedCards()
    {

        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Archived Cards"));
        dialog.PrimaryButtonText(L"Restore selected Card");
        dialog.CloseButtonText(L"Close");
        ComboBox choice; /* Current destination or archived-Card selection control */

        choice.Header(box_value(L"Choose a Card to restore"));
        choice.MaxWidth(500);
        std::vector<std::wstring> ids; /* Stable identities corresponding to the displayed choices */

        for (auto const& b : m_workspace.boards) { /* Current b from m_workspace.boards; iteration preserves collection order */

            for (auto const& l : b.lists) { /* Current l from b.lists; iteration preserves collection order */

                for (auto const& c : l.archivedCards) { /* Current c from l.archivedCards; iteration preserves collection order */

                    choice.Items().Append(box_value(b.title + L" / " + l.title + L" / " + c.title));
                    ids.push_back(c.id);
                }
            }
        }

        TextBlock failure; /* Inline operation failure presented without nesting another modal */

        failure.TextWrapping(TextWrapping::Wrap);

        if (ids.empty()) {

            dialog.Content(cardText(L"No archived Cards. Archive retains a Card's content until you restore it."));
            dialog.IsPrimaryButtonEnabled(false);
        } else {

            choice.SelectedIndex(0);
            StackPanel editor; /* Controls and inline failures owned by the current modal editor */

            editor.Spacing(10);
            editor.Children().Append(choice);
            editor.Children().Append(failure);
            dialog.Content(editor);
        }

        dialog.PrimaryButtonClick([this, choice, ids, failure](auto const&, ContentDialogButtonClickEventArgs const& args) {

            int index = choice.SelectedIndex(); /* Position in the currently displayed or serialized collection */

            if (index < 0 || static_cast<std::size_t>(index) >= ids.size()) {

                args.Cancel(true);

                return;
            }

            try {

                auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */
                std::wstring restoredTitle; /* Retained title included in the restore timeline event. */
                std::wstring boardId,       /* Owning Board identity */
                    listId,                 /* Owning List identity */
                    cardId = ids[index];    /* Card identity */

                for (auto& b : updated.boards) { /* Current b from updated.boards; iteration preserves collection order */

                    for (auto& l : b.lists) { /* Current l from b.lists; iteration preserves collection order */

                        /* Retained Card located in its original List archive */

                        auto archived = std::find_if(l.archivedCards.begin(), l.archivedCards.end(), [&cardId](auto const& c) {

                            return c.id == cardId;
                        });

                        if (archived != l.archivedCards.end()) {

                            restoredTitle = archived->title;
                            auto card     = *archived; /* Card record being inspected or updated in this operation */

                            card.history.insert(card.history.begin(),
                                                {demo::createId(), L"Restored Card", updated.profileDisplayName, cardTime()});
                            l.cards.push_back(std::move(card));
                            l.archivedCards.erase(archived);
                            boardId = b.id;
                            listId  = l.id;
                        }
                    }
                }

                if (!boardId.empty()) {

                    commitWorkspace(std::move(updated), L"Restored Card: " + restoredTitle, {boardId});
                    showCard(boardId, listId, cardId);
                }

            } catch (std::exception const& e) {

                failure.Text(to_hstring(e.what()));
                args.Cancel(true);
            } catch (hresult_error const& e) {

                failure.Text(e.message());
                args.Cancel(true);
            }

        });

        dialog.ShowAsync();
    }


    /********************************************************************************************/
    /** @fn         void MainWindow::attachCardFile()
     *  @brief      Copies a user-selected original into the local immutable attachment store.
     */
    /********************************************************************************************/

    void MainWindow::attachCardFile()
    {

        try {

            HWND owner{}; /* Native owner window for the Windows file dialog */

            check_hresult(get_strong().as<IWindowNative>()->get_WindowHandle(&owner));
            auto selected = nativePick(owner, false); /* Selected input, record, or identity retained before rebuilding the UI */

            if (selected.empty()) {

                return;
            }

            std::filesystem::path source(selected); /* Original record or file retained while preparing the new result */

            if (std::filesystem::file_size(source) > 50ULL * 1024 * 1024) {

                showError(L"Choose a file no larger than 50 MB for this local beta.");

                return;
            }

            auto id   = demo::createId();                  /* Stable identity retained across callbacks and model updates */
            auto name = id + source.extension().wstring(); /* Display name or retained field text used by this component */
            /* Directory holding workspace-owned attachment originals */

            auto directory = std::filesystem::path(m_workspacePath).parent_path() / L"attachments";

            std::filesystem::create_directories(directory);
            std::filesystem::copy_file(source, directory / name, std::filesystem::copy_options::none);
            demo::CardAttachment attachment{id, source.filename().wstring(), name, imageFile(source)};
            updateOpenCard(
                [attachment](auto& c) {

                    c.attachments.push_back(attachment);
                },
                L"Attached file: " + attachment.name);
        } catch (std::exception const& e) {

            showError(std::wstring(to_hstring(e.what())));
        } catch (hresult_error const& e) {

            showError(std::wstring(e.message()));
        }
    }


    /********************************************************************************************/
    /** @fn         void MainWindow::exportOpenCard()
     *  @brief      Exports explicitly local metadata; attached original files are not embedded or uploaded.
     */
    /********************************************************************************************/

    void MainWindow::exportOpenCard()
    {

        try {

            auto list = m_cardListId; /* List record or identity used to locate the selected content */
            /* Original record or file retained while preparing the new result */

            auto source = findWorkspaceCard(m_workspace, m_cardBoardId, list, m_cardId);

            if (!source) {

                return;
            }

            auto card = *source; /* Card record being inspected or updated in this operation */
            HWND owner{};        /* Native owner window for the Windows file dialog */

            check_hresult(get_strong().as<IWindowNative>()->get_WindowHandle(&owner));
            auto path = nativePick(owner, true); /* Filesystem location used for the current input or output operation */

            if (path.empty()) {

                return;
            }

            auto data = demo::serializeCardExport(card); /* Serialized Card metadata written to the explicitly selected export file */

            std::ofstream output(std::filesystem::path(path), std::ios::binary | std::ios::trunc);
            output.write(data.data(), static_cast<std::streamsize>(data.size()));
            output.close();

            if (!output) {

                throw std::runtime_error("The Card export could not be written.");
            }

        } catch (std::exception const& e) {

            showError(std::wstring(to_hstring(e.what())));
        } catch (hresult_error const& e) {

            showError(std::wstring(e.message()));
        }
    }
}
