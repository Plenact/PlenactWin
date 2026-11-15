#include "pch.h"
#include "MainWindow.xaml.h"
#include "TodaySlogan.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include <winrt/Windows.UI.Text.h>
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <stdexcept>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;

namespace
{
    SolidColorBrush color(uint8_t red, uint8_t green, uint8_t blue)
    {
        return SolidColorBrush(Windows::UI::Color{255, red, green, blue});
    }

    TextBlock label(std::wstring const& value, double size = 14)
    {
        TextBlock result;
        result.Text(value);
        result.FontSize(size);
        result.Foreground(color(43, 58, 52));
        result.TextWrapping(TextWrapping::Wrap);
        return result;
    }

    TextBlock heading(std::wstring const& value, double size = 14)
    {
        auto result = label(value, size);
        result.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
        return result;
    }

    void addDetail(StackPanel const& content, std::wstring const& title,
                   std::wstring const& value)
    {
        StackPanel detail;
        detail.Spacing(4);
        auto detailTitle = heading(title, 12);
        detailTitle.Foreground(color(103, 116, 108));
        detail.Children().Append(detailTitle);
        detail.Children().Append(label(value, 13));
        content.Children().Append(detail);
    }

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

    std::wstring fixturePath()
    {
        std::wstring path(32768, L'\0');
        DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0 || length == path.size()) {
            throw std::runtime_error("Could not locate the running application.");
        }
        path.resize(length);
        return (std::filesystem::path(path).parent_path() / L"demo-data"
                / L"complete-workspace.json").wstring();
    }

    std::wstring cardSummary(demo::Card const& card)
    {
        std::wstring summary;
        if (!card.description.empty()) {
            summary = L"Notes";
        }
        std::size_t completed = 0;
        std::size_t total = 0;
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

    template<typename T>
    void moveVisual(std::vector<T>& items, std::size_t source, std::size_t position)
    {
        if (position < source) {
            std::rotate(items.begin() + position, items.begin() + source, items.begin() + source + 1);
        } else {
            std::rotate(items.begin() + source, items.begin() + source + 1, items.begin() + position);
        }
    }
}

namespace winrt::Plenact::implementation
{
    void MainWindow::Root_Loaded(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        if (m_loaded) {
            return;
        }
        m_loaded = true;
        try {
            ExtendsContentIntoTitleBar(true);
            SetTitleBar(TitleBar());
            updateSlogan();
            auto const dispatcher =
                Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
            m_sloganTimer = dispatcher.CreateTimer();
            m_sloganTimer.Interval(std::chrono::minutes{1});
            m_sloganTimer.IsRepeating(true);
            m_sloganTimer.Tick([this](auto const&, auto const&) { updateSlogan(); });
            m_board = demo::makeDemoBoard(demo::loadWorkspace(fixturePath()));
            showBoard();
        } catch (hresult_error const& error) {
            BoardColumns().Children().Clear();
            BoardColumns().Children().Append(label(std::wstring(error.message())));
        } catch (std::exception const& error) {
            BoardColumns().Children().Clear();
            BoardColumns().Children().Append(label(std::wstring(to_hstring(error.what()))));
        }
    }

    void MainWindow::Exit_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        Application::Current().Exit();
    }

    void MainWindow::ShowSystemStatus_Click(Windows::Foundation::IInspectable const&,
                                           RoutedEventArgs const&)
    {
        ContentDialog dialog;
        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"System status"));
        dialog.Content(label(L"Plenact is a local demo with synthetic sample content. "
                             L"Changes are session-only; nothing is saved or synchronized."));
        dialog.CloseButtonText(L"Close");
        dialog.ShowAsync();
    }

    void MainWindow::ShowDemoHelp_Click(Windows::Foundation::IInspectable const&,
                                       RoutedEventArgs const&)
    {
        ContentDialog dialog;
        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"How to use this demo"));
        dialog.Content(label(L"Drag List headers to reorder Lists. Drag Cards within or between "
                             L"Lists. Select a Card to view its read-only details. Changes reset "
                             L"when Plenact closes."));
        dialog.CloseButtonText(L"Close");
        dialog.ShowAsync();
    }

    void MainWindow::updateSlogan()
    {
        auto const slogan = demo::ui::todaySlogan();
        if (slogan == m_displayedSlogan) {
            return;
        }
        m_displayedSlogan = slogan;
        FocusSlogan().Text(slogan.data());
    }

    void MainWindow::showBoard()
    {
        auto columns = BoardColumns().Children();
        columns.Clear();
        m_cardLists.clear();
        m_cardItems.clear();
        m_emptyLabels.clear();
        m_cardCounts.clear();
        m_columns.clear();
        BoardScroll().AllowDrop(true);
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

        for (std::size_t listIndex = 0; listIndex < m_board.lists.size(); ++listIndex) {
            auto const& list = m_board.lists[listIndex];
            auto listId = list.id;
            Border column;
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
            listHeader.CanDrag(true);
            ToolTipService::SetToolTip(listHeader, box_value(L"Drag to reorder this List"));
            listHeader.DragStarting([this, listId](auto const&, DragStartingEventArgs const& args) {
                auto index = this->listIndex(listId);
                m_dragList = index;
                m_pendingListPosition.reset();
                args.Data().SetText(m_board.lists[index].title);
                args.Data().RequestedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
            });
            listHeader.DropCompleted([this](auto const&, DropCompletedEventArgs const&) {
                finishListDrag();
            });
            auto title = heading(list.title, 15);
            listHeader.Children().Append(title);
            auto count = label(std::to_wstring(list.cards.size()), 12);
            count.HorizontalAlignment(HorizontalAlignment::Right);
            count.Foreground(color(103, 116, 108));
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
            m_cardLists.push_back(cards);
            m_cardItems.emplace_back();
            m_emptyLabels.push_back(emptyLabel);
            m_cardCounts.push_back(count);
            m_columns.push_back(column);
            showCards(listIndex);
            cards.ItemClick([this, listId](auto const&, ItemClickEventArgs const& args) {
                auto item = args.ClickedItem().as<StackPanel>();
                showCard(this->listIndex(listId), unbox_value<uint32_t>(item.Tag()));
            });
            cards.DragItemsStarting([this, listId](auto const&, DragItemsStartingEventArgs const& args) {
                auto item = args.Items().GetAt(0).as<StackPanel>();
                auto cardIndex = unbox_value<uint32_t>(item.Tag());
                auto listIndex = this->listIndex(listId);
                m_dragSource = DragSource{listIndex, cardIndex};
                m_pendingMove.reset();
                args.Data().SetText(m_board.lists.at(listIndex).cards.at(cardIndex).id);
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
                    if (demo::moveCard(m_board, move.source.list, move.source.card,
                                       move.targetList, move.position)) {
                        showCards(move.source.list);
                        if (move.source.list != move.targetList) {
                            showCards(move.targetList);
                        }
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
                auto position = dropIndex(listIndex, args);
                showDropPosition(listIndex, position);
                args.AcceptedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
                args.DragUIOverride().Caption(L"Move to " + m_board.lists[listIndex].title);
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
    }

    std::size_t MainWindow::listIndex(std::wstring const& id) const
    {
        auto found = std::find_if(m_board.lists.begin(), m_board.lists.end(),
                                  [&id](auto const& list) { return list.id == id; });
        if (found == m_board.lists.end()) {
            throw std::logic_error("List not found in the demo Board.");
        }
        return static_cast<std::size_t>(found - m_board.lists.begin());
    }

    std::size_t MainWindow::listDropIndex(DragEventArgs const& args)
    {
        auto panel = BoardColumns();
        auto x = args.GetPosition(panel).X;
        for (std::size_t index = 0; index < m_columns.size(); ++index) {
            auto const& column = m_columns[index];
            auto left = column.TransformToVisual(panel).TransformPoint({0, 0}).X;
            if (x < left + column.ActualWidth() / 2) {
                return index;
            }
        }
        return m_columns.size();
    }

    void MainWindow::showListDropPosition(std::optional<std::size_t> position)
    {
        auto count = m_columns.size();
        for (std::size_t index = 0; index < count; ++index) {
            bool before = position && *position == index;
            bool after = position && *position == count && index + 1 == count;
            m_columns[index].BorderBrush(before || after ? color(49, 95, 84) : color(242, 244, 241));
            m_columns[index].BorderThickness(Thickness{before ? 4.0 : 1.0, 1, after ? 4.0 : 1.0, 1});
        }
    }

    void MainWindow::finishListDrag()
    {
        showListDropPosition(std::nullopt);
        if (m_dragList && m_pendingListPosition) {
            auto source = *m_dragList;
            auto position = *m_pendingListPosition;
            if (demo::moveList(m_board, source, position)) {
                auto columns = BoardColumns().Children();
                auto column = columns.GetAt(static_cast<uint32_t>(source));
                columns.RemoveAt(static_cast<uint32_t>(source));
                auto target = position > source ? position - 1 : position;
                columns.InsertAt(static_cast<uint32_t>(target), column);
                moveVisual(m_cardLists, source, position);
                moveVisual(m_cardItems, source, position);
                moveVisual(m_emptyLabels, source, position);
                moveVisual(m_cardCounts, source, position);
                moveVisual(m_columns, source, position);
            }
        }
        m_dragList.reset();
        m_pendingListPosition.reset();
    }

    void MainWindow::showCards(std::size_t listIndex)
    {
        auto const& list = m_board.lists.at(listIndex);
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
            items.Append(button);
            cardItems.push_back(button);
        }
    }

    std::size_t MainWindow::dropIndex(std::size_t listIndex, DragEventArgs const& args)
    {
        auto panel = m_cardLists.at(listIndex);
        auto y = args.GetPosition(panel).Y;
        auto const count = m_board.lists.at(listIndex).cards.size();
        for (std::size_t index = 0; index < count; ++index) {
            auto button = m_cardItems.at(listIndex).at(index);
            auto top = button.TransformToVisual(panel).TransformPoint({0, 0}).Y;
            if (y < top + button.ActualHeight() / 2) {
                return index;
            }
        }
        return count;
    }

    void MainWindow::showDropPosition(std::size_t listIndex, std::optional<std::size_t> position)
    {
        auto count = m_board.lists.at(listIndex).cards.size();
        m_columns.at(listIndex).BorderBrush(position ? color(49, 95, 84) : color(242, 244, 241));
        for (std::size_t index = 0; index < count; ++index) {
            auto button = m_cardItems.at(listIndex).at(index);
            bool before = position && *position == index;
            bool after = position && *position == count && index + 1 == count;
            button.BorderBrush(before || after ? color(49, 95, 84) : color(222, 227, 221));
            button.BorderThickness(Thickness{1, before ? 3.0 : 1.0, 1, after ? 3.0 : 1.0});
        }
    }

    void MainWindow::Board_SizeChanged(Windows::Foundation::IInspectable const&,
                                       SizeChangedEventArgs const& args)
    {
        if (!m_loaded) {
            return;
        }
        auto height = (std::max)(160.0, static_cast<double>(args.NewSize().Height) - 24);
        for (auto const& child : BoardColumns().Children()) {
            if (auto column = child.try_as<Border>()) {
                column.MaxHeight(height);
            }
        }
    }

    void MainWindow::showCard(std::size_t listIndex, std::size_t cardIndex)
    {
        auto const& list = m_board.lists.at(listIndex);
        auto const& card = list.cards.at(cardIndex);

        ContentDialog dialog;
        dialog.XamlRoot(Root().XamlRoot());
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(dialog, card.title);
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
        description.Children().Append(sectionHeading(L"≡", L"Description"));
        auto descriptionText = label(card.description.empty()
                                     ? L"No additional notes in this sample." : card.description, 14);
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
            auto percent = checklist.items.empty() ? 0.0
                : 100.0 * static_cast<double>(completed) / checklist.items.size();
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
            Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(
                progress, checklist.title + L" progress");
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
                Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(
                    check, item.title + L" (" + item.kind + L")");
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
        activity.Children().Append(sectionHeading(L"▤", L"Comments and activity"));
        auto activityText = label(L"Comments and activity are not available in this local demo.", 13);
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
        info.Children().Append(label(L"Local sample · read only", 12));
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
        dialog.ShowAsync();
    }
}
