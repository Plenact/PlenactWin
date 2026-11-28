/**************************************************************************************************/
/** @file       CardWorkspace.cpp
 *  @brief      Local desktop Card workspace and shared read-only template previews
 */
/**************************************************************************************************/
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
namespace
{
    TextBlock cardText(std::wstring const& text, double size = 14)
    {
        TextBlock value;
        value.Text(text);
        value.FontSize(size);
        value.TextWrapping(TextWrapping::Wrap);
        if (size >= 18) {
            value.FontWeight(Windows::UI::Text::FontWeight{600});
        }
        return value;
    }
    Media::SolidColorBrush cardBrush(BYTE r, BYTE g, BYTE b)
    {
        return Media::SolidColorBrush(Windows::UI::Color{255, r, g, b});
    }
    Button cardButton(std::wstring const& text, std::function<void()> action)
    {
        Button button;
        button.Content(box_value(text));
        button.Click([action](auto const&, auto const&) { action(); });
        return button;
    }
    std::wstring cardTime()
    {
        SYSTEMTIME t{};
        GetLocalTime(&t);
        std::wostringstream out;
        out << t.wYear << L'-' << std::setfill(L'0') << std::setw(2) << t.wMonth << L'-' << std::setw(2) << t.wDay << L' ' << std::setw(2)
            << t.wHour << L':' << std::setw(2) << t.wMinute << L':' << std::setw(2) << t.wSecond;
        return out.str();
    }
    std::wstring trimCard(std::wstring value)
    {
        auto first = value.find_first_not_of(L" \t\r\n");
        return first == std::wstring::npos ? L"" : value.substr(first, value.find_last_not_of(L" \t\r\n") - first + 1);
    }
    std::vector<std::wstring> cardNames(std::wstring const& source)
    {
        std::vector<std::wstring> values;
        std::wistringstream input(source);
        std::wstring name;
        while (std::getline(input, name, L',')) {
            name = trimCard(name);
            if (!name.empty() && std::find(values.begin(), values.end(), name) == values.end()) {
                values.push_back(name);
            }
        }
        return values;
    }
    std::wstring joinedNames(std::vector<std::wstring> const& names)
    {
        std::wstring result;
        for (auto const& name : names) {
            if (!result.empty()) {
                result += L", ";
            }
            result += name;
        }
        return result;
    }
    demo::Card* findWorkspaceCard(demo::Workspace& workspace, std::wstring const& boardId, std::wstring& listId, std::wstring const& id)
    {
        for (auto& board : workspace.boards) {
            if (board.id != boardId) {
                continue;
            }
            for (auto& list : board.lists) {
                for (auto& card : list.cards) {
                    if (card.id == id) {
                        listId = list.id;
                        return &card;
                    }
                }
            }
        }
        return nullptr;
    }
    std::wstring nativePick(HWND owner, bool save)
    {
        com_ptr<IFileDialog> dialog;
        if (save) {
            dialog = create_instance<IFileSaveDialog>(CLSID_FileSaveDialog);
        } else {
            dialog = create_instance<IFileOpenDialog>(CLSID_FileOpenDialog);
        }
        DWORD options{};
        check_hresult(dialog->GetOptions(&options));
        check_hresult(dialog->SetOptions(options | FOS_FORCEFILESYSTEM | (save ? FOS_OVERWRITEPROMPT : FOS_FILEMUSTEXIST)));
        if (save) {
            COMDLG_FILTERSPEC type{L"Local Plenact Card (*.json)", L"*.json"};
            check_hresult(dialog->SetFileTypes(1, &type));
            check_hresult(dialog->SetDefaultExtension(L"json"));
            check_hresult(dialog->SetFileName(L"Plenact Card.json"));
        }
        check_hresult(dialog->SetTitle(save ? L"Export local Card metadata" : L"Attach a file to this Card"));
        auto result = dialog->Show(owner);
        if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
            return {};
        }
        check_hresult(result);
        com_ptr<IShellItem> item;
        check_hresult(dialog->GetResult(item.put()));
        PWSTR raw = nullptr;
        check_hresult(item->GetDisplayName(SIGDN_FILESYSPATH, &raw));
        std::wstring path(raw);
        CoTaskMemFree(raw);
        return path;
    }
    bool imageFile(std::filesystem::path const& path)
    {
        auto ext = path.extension().wstring();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::towlower);
        return ext == L".png" || ext == L".jpg" || ext == L".jpeg" || ext == L".bmp";
    }
    bool webAddress(std::wstring const& url)
    {
        return url.rfind(L"https://", 0) == 0 || url.rfind(L"http://", 0) == 0;
    }
}

namespace winrt::Plenact::implementation
{
    /** @brief Closes the Card layer without changing its underlying navigation. */
    void MainWindow::closeCardWorkspace()
    {
        const bool wasOpen = CardOverlay().Visibility() == Visibility::Visible;
        CardOverlay().Visibility(Visibility::Collapsed);
        m_cardPreview.reset();
        m_cardPreviewContext.clear();
        if (wasOpen) {
            if (auto focused = m_cardReturnFocus.get()) {
                focused.Focus(FocusState::Programmatic);
            }
        }
    }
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
    /** @brief Applies a local Card mutation atomically and records actual per-Card history. */
    bool MainWindow::updateOpenCard(std::function<void(demo::Card&)> change, std::wstring const& action)
    {
        if (m_cardPreview) {
            return false;
        }
        try {
            const auto boardId = m_cardBoardId, cardId = m_cardId;
            auto listId  = m_cardListId;
            auto updated = m_workspace;
            auto card    = findWorkspaceCard(updated, boardId, listId, cardId);
            if (!card) {
                throw std::runtime_error("The Card is no longer available.");
            }
            change(*card);
            if (!action.empty()) {
                card->history.insert(card->history.begin(),
                                     {demo::createId(), action,
                                      m_workspace.profileDisplayName.empty() ? L"Local user" : m_workspace.profileDisplayName, cardTime()});
            }
            commitWorkspace(std::move(updated), action);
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
    /** @brief Builds the live Card workspace or the same layout as a read-only template preview. */
    void MainWindow::renderCardWorkspace()
    {
        const bool opening = CardOverlay().Visibility() != Visibility::Visible;
        auto live          = m_cardPreview ? nullptr : findWorkspaceCard(m_workspace, m_cardBoardId, m_cardListId, m_cardId);
        if (!m_cardPreview && !live) {
            closeCardWorkspace();
            showError(L"The Card is no longer available.");
            return;
        }
        const auto card    = m_cardPreview ? *m_cardPreview : *live; // UI callbacks never retain model references.
        const bool preview = m_cardPreview.has_value();
        if (live && live->lastViewed != cardTime()) {
            try {
                auto updated                                                          = m_workspace;
                auto list                                                             = m_cardListId;
                findWorkspaceCard(updated, m_cardBoardId, list, m_cardId)->lastViewed = cardTime();
                demo::saveWorkspaceStore(m_workspacePath, updated);
                live->lastViewed = cardTime();
            } catch (...) { /* A failed recent-visit write must not hide Card content. */
            }
        }
        auto host = CardWorkspaceHost();
        host.Children().Clear();
        host.RowDefinitions().Clear();
        RowDefinition top;
        top.Height(GridLengthHelper::Auto());
        host.RowDefinitions().Append(top);
        RowDefinition body;
        body.Height(GridLength{1, GridUnitType::Star});
        host.RowDefinitions().Append(body);
        StackPanel header;
        header.Spacing(10);
        header.Margin(Thickness{24, 18, 24, 14});
        if (!m_cardError.empty()) {
            auto error = cardText(L"Could not save: " + m_cardError);
            error.Foreground(cardBrush(160, 45, 45));
            header.Children().Append(error);
        }
        auto cover = std::find_if(card.attachments.begin(), card.attachments.end(),
                                  [&card](auto const& a) { return a.id == card.coverAttachmentId; });
        if (cover != card.attachments.end()) {
            auto file = std::filesystem::path(m_workspacePath).parent_path() / L"attachments" / cover->fileName;
            if (std::filesystem::exists(file)) {
                Border coverFrame;
                coverFrame.Height(120);
                auto uri = L"file:///" + file.wstring();
                std::replace(uri.begin(), uri.end(), L'\\', L'/');
                Media::ImageBrush coverBrush;
                coverBrush.ImageSource(Media::Imaging::BitmapImage(Windows::Foundation::Uri(uri)));
                coverBrush.Stretch(Media::Stretch::UniformToFill);
                coverBrush.AlignmentY(Media::AlignmentY::Center);
                coverFrame.Background(coverBrush);
                header.Children().Append(coverFrame);
            } else {
                header.Children().Append(cardText(L"Cover image is unavailable on this device.", 12));
            }
        }
        Grid title;
        ColumnDefinition fill;
        fill.Width(GridLength{1, GridUnitType::Star});
        title.ColumnDefinitions().Append(fill);
        ColumnDefinition commands;
        commands.Width(GridLengthHelper::Auto());
        title.ColumnDefinitions().Append(commands);
        StackPanel names;
        names.Spacing(6);
        std::wstring context = preview ? L"Library / Read-only preview" : L"";
        if (!preview) {
            for (auto const& board : m_workspace.boards) {
                if (board.id == m_cardBoardId) {
                    for (auto const& list : board.lists) {
                        if (list.id == m_cardListId) {
                            context = board.title + L" / " + list.title;
                        }
                    }
                }
            }
        }
        names.Children().Append(cardText(context, 12));
        CheckBox completion;
        completion.IsChecked(card.completed);
        completion.IsEnabled(!preview);
        completion.Content(cardText(card.title, 26));
        completion.Click([this](auto const& sender, auto const&) {
            const bool done = sender.as<CheckBox>().IsChecked().Value();
            updateOpenCard([done](auto& value) { value.completed = done; }, done ? L"Completed Card" : L"Reopened Card");
        });
        if (preview) {
            names.Children().Append(cardText(card.title, 26));
        } else {
            names.Children().Append(completion);
        }
        title.Children().Append(names);
        StackPanel tools;
        tools.Orientation(Orientation::Horizontal);
        tools.Spacing(6);
        Grid::SetColumn(tools, 1);
        if (!preview) {
            tools.Children().Append(cardButton(card.bookmarked ? L"Bookmarked" : L"Bookmark", [this, saved = card.bookmarked] {
                updateOpenCard([saved](auto& value) { value.bookmarked = !saved; }, saved ? L"Removed bookmark" : L"Bookmarked Card");
            }));
            Button more;
            more.Content(box_value(L"..."));
            MenuFlyout menu;
            auto command = [&menu](std::wstring const& text, std::function<void()> action) {
                MenuFlyoutItem item;
                item.Text(text);
                item.Click([action](auto const&, auto const&) { action(); });
                menu.Items().Append(item);
            };
            command(L"Move", [this] { transferOpenCard(false); });
            command(L"Copy", [this] { transferOpenCard(true); });
            command(L"Share / export metadata", [this] { exportOpenCard(); });
            command(L"Archive", [this] { archiveOpenCard(); });
            command(L"Archived Cards", [this] { showArchivedCards(); });
            command(L"Remove cover", [this] { updateOpenCard([](auto& c) { c.coverAttachmentId.clear(); }, L"Removed cover"); });
            more.Flyout(menu);
            tools.Children().Append(more);
        }
        tools.Children().Append(cardButton(m_cardActivityVisible ? L"Hide activity" : L"Show activity", [this] {
            m_cardActivityVisible = !m_cardActivityVisible;
            renderCardWorkspace();
        }));
        auto close = cardButton(L"Close", [this] { closeCardWorkspace(); });
        Automation::AutomationProperties::SetName(close, L"Close Card");
        tools.Children().Append(close);
        title.Children().Append(tools);
        header.Children().Append(title);
        if (!preview) {
            StackPanel actions;
            actions.Orientation(Orientation::Horizontal);
            actions.Spacing(6);
            actions.Children().Append(cardButton(L"Edit title", [this] { editCardField(0); }));
            actions.Children().Append(cardButton(L"Dates", [this] { editCardField(4); }));
            actions.Children().Append(cardButton(L"Checklist", [this] {
                showTextPrompt(L"Add checklist", L"Checklist title", L"", [this](auto const& text) {
                    if (!updateOpenCard([&text](auto& c) { c.checklists.push_back({text, {}, demo::createId()}); }, L"Added checklist")) {
                        throw std::runtime_error(to_string(m_cardError));
                    }
                });
            }));
            actions.Children().Append(cardButton(L"Attachment", [this] { attachCardFile(); }));
            actions.Children().Append(cardButton(L"Location", [this] { editCardField(3); }));
            header.Children().Append(actions);
        }
        host.Children().Append(header);
        Grid columns;
        columns.ColumnSpacing(20);
        columns.Margin(Thickness{24, 0, 24, 20});
        Grid::SetRow(columns, 1);
        const bool compact = Root().ActualWidth() < 850;
        if (!compact && m_cardActivityVisible) {
            ColumnDefinition main;
            main.Width(GridLength{1.65, GridUnitType::Star});
            columns.ColumnDefinitions().Append(main);
            ColumnDefinition rail;
            rail.Width(GridLength{1, GridUnitType::Star});
            columns.ColumnDefinitions().Append(rail);
        }
        StackPanel main;
        main.Spacing(14);
        StackPanel meta;
        meta.Orientation(Orientation::Horizontal);
        meta.Spacing(18);
        for (int field : {1, 2}) {
            StackPanel section;
            section.Spacing(6);
            section.MaxWidth(340);
            section.Children().Append(cardText(field == 1 ? L"Members (local assignments)" : L"Labels", 14));
            auto const& values = field == 1 ? card.members : card.labels;
            if (values.empty()) {
                section.Children().Append(cardText(field == 1 ? L"No members assigned" : L"No labels", 12));
            }
            StackPanel badges;
            badges.Orientation(Orientation::Horizontal);
            badges.Spacing(6);
            section.Children().Append(badges);
            for (auto const& value : values) {
                Border pill;
                pill.CornerRadius(CornerRadius{6, 6, 6, 6});
                pill.Padding(Thickness{9, 5, 9, 5});
                auto shade = std::hash<std::wstring>{}(value) % 3;
                pill.Background(field == 1   ? cardBrush(234, 239, 231)
                                : shade == 0 ? cardBrush(215, 234, 213)
                                : shade == 1 ? cardBrush(249, 228, 180)
                                             : cardBrush(204, 230, 237));
                pill.Child(cardText(value, 13));
                badges.Children().Append(pill);
            }
            if (!preview) {
                section.Children().Append(cardButton(L"Edit", [this, field] { editCardField(field); }));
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
        StackPanel notes;
        notes.Spacing(8);
        notes.Children().Append(cardText(L"Notes", 18));
        auto writing = cardText(card.description.empty() ? L"Add the context that helps you move forward." : card.description);
        writing.IsTextSelectionEnabled(true);
        notes.Children().Append(writing);
        if (!preview) {
            notes.Children().Append(cardButton(L"Edit Notes", [this] { editCardField(5); }));
        }
        main.Children().Append(notes);
        for (std::size_t ci = 0; ci < card.checklists.size(); ++ci) {
            auto const& checklist = card.checklists[ci];
            StackPanel section;
            section.Spacing(8);
            section.Children().Append(cardText(checklist.title, 18));
            auto done = std::count_if(checklist.items.begin(), checklist.items.end(), [](auto const& i) { return i.completed; });
            section.Children().Append(
                cardText(std::to_wstring(done) + L" of " + std::to_wstring(checklist.items.size()) + L" complete", 12));
            ProgressBar progress;
            progress.Minimum(0);
            progress.Maximum(100);
            progress.Value(checklist.items.empty() ? 0.0 : 100.0 * done / checklist.items.size());
            progress.Foreground(cardBrush(102, 145, 91));
            section.Children().Append(progress);
            for (std::size_t ii = 0; ii < checklist.items.size(); ++ii) {
                auto const& item = checklist.items[ii];
                Grid row;
                ColumnDefinition actionColumn;
                actionColumn.Width(GridLength{1, GridUnitType::Star});
                row.ColumnDefinitions().Append(actionColumn);
                ColumnDefinition linkColumn;
                linkColumn.Width(GridLengthHelper::Auto());
                row.ColumnDefinitions().Append(linkColumn);
                CheckBox check;
                check.IsChecked(item.completed);
                check.IsEnabled(!preview);
                check.Content(cardText(item.title));
                check.Click([this, ci, ii](auto const& sender, auto const&) {
                    bool done = sender.as<CheckBox>().IsChecked().Value();
                    updateOpenCard([=](auto& c) { c.checklists.at(ci).items.at(ii).completed = done; },
                                   done ? L"Completed checklist action" : L"Reopened checklist action");
                });
                row.Children().Append(check);
                StackPanel links;
                links.Orientation(Orientation::Horizontal);
                links.Spacing(4);
                Grid::SetColumn(links, 1);
                if (!item.url.empty() && webAddress(item.url)) {
                    links.Children().Append(cardButton(
                        L"Open link", [url = item.url] { ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }));
                } else if (!item.targetCardId.empty()) {
                    links.Children().Append(cardButton(L"Open Card", [this, id = item.targetCardId] {
                        if (m_cardPreview) {
                            auto target = std::find_if(m_cardPreviewContext.begin(), m_cardPreviewContext.end(),
                                                       [&id](auto const& candidate) { return candidate.id == id; });
                            if (target != m_cardPreviewContext.end()) {
                                const auto selected = *target;
                                const auto context  = m_cardPreviewContext;
                                showCardPreview(selected, context);
                                return;
                            }
                        }
                        for (auto const& b : m_workspace.boards) {
                            for (auto const& l : b.lists) {
                                for (auto const& c : l.cards) {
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
                    links.Children().Append(cardButton(L"Edit", [this, ci, ii] { editChecklistAction(ci, ii); }));
                }
                row.Children().Append(links);
                section.Children().Append(row);
            }
            if (!preview) {
                section.Children().Append(
                    cardButton(L"+ Add an action", [this, ci] { editChecklistAction(ci, static_cast<std::size_t>(-1)); }));
            }
            main.Children().Append(section);
        }
        if (!card.attachments.empty()) {
            main.Children().Append(cardText(L"Attachments", 18));
            for (auto const& attachment : card.attachments) {
                StackPanel row;
                row.Spacing(4);
                row.Children().Append(cardText(attachment.name));
                auto path = std::filesystem::path(m_workspacePath).parent_path() / L"attachments" / attachment.fileName;
                if (std::filesystem::exists(path)) {
                    row.Children().Append(cardButton(L"Open file", [this, path] {
                        auto result =
                            reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
                        if (result <= 32) {
                            showError(L"Windows could not open this attachment.");
                        }
                    }));
                    if (attachment.image && !preview) {
                        row.Children().Append(cardButton(L"Use as cover", [this, id = attachment.id] {
                            updateOpenCard([id](auto& c) { c.coverAttachmentId = id; }, L"Changed cover");
                        }));
                    }
                } else {
                    row.Children().Append(cardText(L"Original file unavailable on this device", 12));
                }
                main.Children().Append(row);
            }
        }
        StackPanel activity;
        activity.Spacing(12);
        activity.Children().Append(cardText(L"Comments & History", 20));
        if (!preview) {
            TextBox draft;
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
                auto text = trimCard(std::wstring(draft.Text()));
                if (text.empty()) {
                    return;
                }
                auto author = m_workspace.profileDisplayName.empty() ? L"Local user" : m_workspace.profileDisplayName;
                if (updateOpenCard(
                        [text, author](auto& c) { c.comments.insert(c.comments.begin(), {demo::createId(), text, author, cardTime()}); },
                        L"Added comment")) {
                    m_cardCommentDrafts[m_cardId].clear();
                    renderCardWorkspace();
                }
            }));
        }
        auto events = card.history;
        events.insert(events.end(), card.comments.begin(), card.comments.end());
        std::stable_sort(events.begin(), events.end(), [](auto const& a, auto const& b) { return a.timestamp > b.timestamp; });
        if (events.empty()) {
            activity.Children().Append(cardText(preview ? L"New copies start with fresh comments and history."
                                                        : L"Your comments and saved Card changes will appear here.",
                                                13));
        }
        for (auto const& event : events) {
            Border entry;
            entry.Background(cardBrush(255, 253, 249));
            entry.Padding(Thickness{12, 10, 12, 10});
            entry.CornerRadius(CornerRadius{8, 8, 8, 8});
            StackPanel content;
            content.Spacing(5);
            content.Children().Append(cardText(event.author, 13));
            content.Children().Append(cardText(event.text));
            content.Children().Append(cardText(event.timestamp.empty() ? L"Example discussion" : event.timestamp, 11));
            entry.Child(content);
            activity.Children().Append(entry);
        }
        auto scrolling = [](UIElement const& content) {
            ScrollViewer scroll;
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
            Border rail;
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
    /** @brief Explicit Save/Cancel editor shared by Card metadata and Notes. */
    void MainWindow::editCardField(int field)
    {
        if (m_cardPreview) {
            return;
        }
        auto listId = m_cardListId;
        auto source = findWorkspaceCard(m_workspace, m_cardBoardId, listId, m_cardId);
        if (!source) {
            return;
        }
        auto card = *source;
        ContentDialog dialog;
        dialog.XamlRoot(Root().XamlRoot());
        dialog.PrimaryButtonText(L"Save");
        dialog.CloseButtonText(L"Cancel");
        const std::wstring titles[]{L"Card title", L"Members (manual local names)", L"Labels", L"Location", L"Dates", L"Notes"};
        dialog.Title(box_value(titles[field]));
        StackPanel content;
        content.Spacing(10);
        TextBox input;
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
        TextBox start, due;
        TextBlock error;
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
                auto text = trimCard(std::wstring(input.Text()));
                auto from = trimCard(std::wstring(start.Text())), to = trimCard(std::wstring(due.Text()));
                if ((field == 0 && text.empty())
                    || (field == 4
                        && ((!from.empty() && !demo::isValidCalendarDate(from)) || (!to.empty() && !demo::isValidCalendarDate(to))
                            || (!from.empty() && !to.empty() && from > to)))) {
                    error.Text(L"Enter a title, or valid dates with start on or before due.");
                    args.Cancel(true);
                    return;
                }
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
    /** @brief Edits standard, web-link, and linked-Card checklist actions without copying targets. */
    void MainWindow::editChecklistAction(std::size_t ci, std::size_t ii)
    {
        auto listId = m_cardListId;
        auto source = findWorkspaceCard(m_workspace, m_cardBoardId, listId, m_cardId);
        if (!source || ci >= source->checklists.size()) {
            return;
        }
        bool adding              = ii == static_cast<std::size_t>(-1);
        demo::ChecklistItem item = adding ? demo::ChecklistItem{} : source->checklists[ci].items.at(ii);
        ContentDialog dialog;
        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(adding ? L"Add checklist action" : L"Edit checklist action"));
        dialog.PrimaryButtonText(L"Save");
        dialog.CloseButtonText(L"Cancel");
        StackPanel content;
        content.Spacing(10);
        TextBox title;
        title.Header(box_value(L"Action"));
        title.Text(item.title);
        title.MaxLength(2000);
        content.Children().Append(title);
        ComboBox kind;
        kind.Header(box_value(L"Action type"));
        for (auto name : {L"Action", L"Web link", L"Linked card"}) {
            kind.Items().Append(box_value(name));
        }
        kind.SelectedIndex(!item.url.empty() ? 1 : !item.targetCardId.empty() ? 2 : 0);
        content.Children().Append(kind);
        TextBox url;
        url.Header(box_value(L"Web address (https://...)"));
        url.Text(item.url);
        content.Children().Append(url);
        ComboBox target;
        target.Header(box_value(L"Linked Card"));
        target.MaxWidth(440);
        std::vector<std::wstring> ids;
        for (auto const& b : m_workspace.boards) {
            for (auto const& l : b.lists) {
                for (auto const& c : l.cards) {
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
        auto visibility = [kind, url, target] {
            url.Visibility(kind.SelectedIndex() == 1 ? Visibility::Visible : Visibility::Collapsed);
            target.Visibility(kind.SelectedIndex() == 2 ? Visibility::Visible : Visibility::Collapsed);
        };
        visibility();
        kind.SelectionChanged([url, target](auto const& sender, auto const&) {
            auto selected = sender.as<ComboBox>().SelectedIndex();
            url.Visibility(selected == 1 ? Visibility::Visible : Visibility::Collapsed);
            target.Visibility(selected == 2 ? Visibility::Visible : Visibility::Collapsed);
        });
        TextBlock error;
        error.TextWrapping(TextWrapping::Wrap);
        content.Children().Append(error);
        dialog.Content(content);
        dialog.PrimaryButtonClick(
            [this, ci, ii, adding, item, title, kind, url, target, ids, error](auto const&, ContentDialogButtonClickEventArgs const& args) {
                auto text     = trimCard(std::wstring(title.Text()));
                auto address  = trimCard(std::wstring(url.Text()));
                auto type     = kind.SelectedIndex();
                auto selected = target.SelectedIndex();
                if (text.empty() || (type == 1 && !webAddress(address))
                    || (type == 2 && (selected < 0 || static_cast<std::size_t>(selected) >= ids.size()))) {
                    error.Text(L"Enter action text and choose a valid web address or linked Card.");
                    args.Cancel(true);
                    return;
                }
                auto updated  = item;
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
    /** @brief Moves or independently copies a Card to an explicitly chosen destination List. */
    void MainWindow::transferOpenCard(bool copy)
    {
        ContentDialog dialog;
        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(copy ? L"Copy Card" : L"Move Card"));
        dialog.PrimaryButtonText(copy ? L"Copy" : L"Move");
        dialog.CloseButtonText(L"Cancel");
        ComboBox choice;
        choice.Header(box_value(L"Destination List"));
        choice.MaxWidth(500);
        std::vector<std::pair<std::wstring, std::wstring>> targets;
        for (auto const& b : m_workspace.boards) {
            for (auto const& l : b.lists) {
                choice.Items().Append(box_value(b.title + L" / " + l.title));
                targets.emplace_back(b.id, l.id);
            }
        }
        if (!targets.empty()) {
            choice.SelectedIndex(0);
        }
        StackPanel editor;
        editor.Spacing(10);
        editor.Children().Append(choice);
        TextBlock failure;
        failure.TextWrapping(TextWrapping::Wrap);
        editor.Children().Append(failure);
        dialog.Content(editor);
        dialog.PrimaryButtonClick([this, copy, choice, targets, failure](auto const&, ContentDialogButtonClickEventArgs const& args) {
            auto index = choice.SelectedIndex();
            if (index < 0 || static_cast<std::size_t>(index) >= targets.size()) {
                args.Cancel(true);
                return;
            }
            try {
                auto updated    = m_workspace;
                auto sourceList = m_cardListId;
                auto source     = findWorkspaceCard(updated, m_cardBoardId, sourceList, m_cardId);
                if (!source) {
                    throw std::runtime_error("Source Card is unavailable.");
                }
                auto card        = *source;
                auto destination = targets[index];
                if (copy) {
                    demo::List temporary{L"", L"Copy", {card}};
                    auto fresh = demo::copyListForPlanning(temporary, L"Copy");
                    auto from = card.start, to = card.due;
                    card       = fresh.cards.front();
                    card.start = from;
                    card.due   = to;
                } else {
                    for (auto& b : updated.boards) {
                        if (b.id == m_cardBoardId) {
                            for (auto& l : b.lists) {
                                if (l.id == sourceList) {
                                    l.cards.erase(
                                        std::remove_if(l.cards.begin(), l.cards.end(), [this](auto const& c) { return c.id == m_cardId; }),
                                        l.cards.end());
                                }
                            }
                        }
                    }
                }
                auto id = card.id;
                card.history.insert(card.history.begin(),
                                    {demo::createId(), copy ? L"Copied Card" : L"Moved Card",
                                     updated.profileDisplayName.empty() ? L"Local user" : updated.profileDisplayName, cardTime()});
                for (auto& b : updated.boards) {
                    if (b.id == destination.first) {
                        for (auto& l : b.lists) {
                            if (l.id == destination.second) {
                                l.cards.push_back(card);
                            }
                        }
                    }
                }
                commitWorkspace(std::move(updated), copy ? L"Copied Card" : L"Moved Card");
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
    /** @brief Archives without deleting; all supporting Card content is retained in its List. */
    void MainWindow::archiveOpenCard()
    {
        try {
            auto updated = m_workspace;
            bool found   = false;
            for (auto& b : updated.boards) {
                if (b.id == m_cardBoardId) {
                    for (auto& l : b.lists) {
                        auto card = std::find_if(l.cards.begin(), l.cards.end(), [this](auto const& c) { return c.id == m_cardId; });
                        if (card != l.cards.end()) {
                            auto retained = *card;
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
                commitWorkspace(std::move(updated), L"Archived Card");
            }
        } catch (std::exception const& e) {
            showError(std::wstring(to_hstring(e.what())));
        } catch (hresult_error const& e) {
            showError(std::wstring(e.message()));
        }
    }
    void MainWindow::showArchivedCards()
    {
        ContentDialog dialog;
        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Archived Cards"));
        dialog.PrimaryButtonText(L"Restore selected Card");
        dialog.CloseButtonText(L"Close");
        ComboBox choice;
        choice.Header(box_value(L"Choose a Card to restore"));
        choice.MaxWidth(500);
        std::vector<std::wstring> ids;
        for (auto const& b : m_workspace.boards) {
            for (auto const& l : b.lists) {
                for (auto const& c : l.archivedCards) {
                    choice.Items().Append(box_value(b.title + L" / " + l.title + L" / " + c.title));
                    ids.push_back(c.id);
                }
            }
        }
        TextBlock failure;
        failure.TextWrapping(TextWrapping::Wrap);
        if (ids.empty()) {
            dialog.Content(cardText(L"No archived Cards. Archive retains a Card's content until you restore it."));
            dialog.IsPrimaryButtonEnabled(false);
        } else {
            choice.SelectedIndex(0);
            StackPanel editor;
            editor.Spacing(10);
            editor.Children().Append(choice);
            editor.Children().Append(failure);
            dialog.Content(editor);
        }
        dialog.PrimaryButtonClick([this, choice, ids, failure](auto const&, ContentDialogButtonClickEventArgs const& args) {
            int index = choice.SelectedIndex();
            if (index < 0 || static_cast<std::size_t>(index) >= ids.size()) {
                args.Cancel(true);
                return;
            }
            try {
                auto updated = m_workspace;
                std::wstring boardId, listId, cardId = ids[index];
                for (auto& b : updated.boards) {
                    for (auto& l : b.lists) {
                        auto archived = std::find_if(l.archivedCards.begin(), l.archivedCards.end(),
                                                     [&cardId](auto const& c) { return c.id == cardId; });
                        if (archived != l.archivedCards.end()) {
                            auto card = *archived;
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
                    commitWorkspace(std::move(updated), L"Restored Card");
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
    /** @brief Copies a user-selected original into the local immutable attachment store. */
    void MainWindow::attachCardFile()
    {
        try {
            HWND owner{};
            check_hresult(get_strong().as<IWindowNative>()->get_WindowHandle(&owner));
            auto selected = nativePick(owner, false);
            if (selected.empty()) {
                return;
            }
            std::filesystem::path source(selected);
            if (std::filesystem::file_size(source) > 50ULL * 1024 * 1024) {
                showError(L"Choose a file no larger than 50 MB for this local beta.");
                return;
            }
            auto id        = demo::createId();
            auto name      = id + source.extension().wstring();
            auto directory = std::filesystem::path(m_workspacePath).parent_path() / L"attachments";
            std::filesystem::create_directories(directory);
            std::filesystem::copy_file(source, directory / name, std::filesystem::copy_options::none);
            demo::CardAttachment attachment{id, source.filename().wstring(), name, imageFile(source)};
            updateOpenCard([attachment](auto& c) { c.attachments.push_back(attachment); }, L"Attached file: " + attachment.name);
        } catch (std::exception const& e) {
            showError(std::wstring(to_hstring(e.what())));
        } catch (hresult_error const& e) {
            showError(std::wstring(e.message()));
        }
    }
    /** @brief Exports explicitly local metadata; attached original files are not embedded or uploaded. */
    void MainWindow::exportOpenCard()
    {
        try {
            auto list   = m_cardListId;
            auto source = findWorkspaceCard(m_workspace, m_cardBoardId, list, m_cardId);
            if (!source) {
                return;
            }
            auto card = *source;
            HWND owner{};
            check_hresult(get_strong().as<IWindowNative>()->get_WindowHandle(&owner));
            auto path = nativePick(owner, true);
            if (path.empty()) {
                return;
            }
            auto data = demo::serializeCardExport(card);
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
