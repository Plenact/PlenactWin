/**************************************************************************************************/
/** @file       MyDayView.cpp
 *  @brief      Desktop daily direction, linked priorities, and routes into planning
 */
/**************************************************************************************************/
#include "pch.h"
#include "MainWindow.xaml.h"

#include <algorithm>
#include <stdexcept>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <iomanip>
#include <sstream>
#include <chrono>
#include <limits>
#include <cmath>
#include <winrt/Windows.UI.ViewManagement.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace
{
    /** @fcn        std::wstring dayKey()
     *  @brief      Returns today's local calendar date for daily plan ownership
     */
    std::wstring dayKey()
    {
        SYSTEMTIME date{};
        GetLocalTime(&date);
        std::wostringstream text;
        text << date.wYear << L'-' << std::setfill(L'0') << std::setw(2) << date.wMonth
             << L'-' << std::setw(2) << date.wDay;
        return text.str();
    }

    /** @fcn        TextBlock dayText(std::wstring const&, double)
     *  @brief      Creates wrapping text for the daily planning surface
     */
    TextBlock dayText(std::wstring const& text, double size = 14)
    {
        TextBlock block;
        block.Text(text);
        block.FontSize(size);
        block.TextWrapping(TextWrapping::Wrap);
        return block;
    }

    /** @fcn        Button dayAction(std::wstring const&)
     *  @brief      Creates a consistently sized daily planning action
     */
    Button dayAction(std::wstring const& title)
    {
        Button button;
        button.Content(box_value(title));
        button.HorizontalAlignment(HorizontalAlignment::Left);
        return button;
    }
}

namespace winrt::Plenact::implementation
{
    /**********************************************************************************************/
    /** @fcn        void MainWindow::ToggleNavigation_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Expands or collapses desktop navigation from the title toolbar
     */
    /**********************************************************************************************/
    void MainWindow::ToggleNavigation_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        DesktopNavigation().IsPaneOpen(!DesktopNavigation().IsPaneOpen());
    }


    /** @fcn        void MainWindow::DesktopNavigation_ItemInvoked(NavigationView const&, NavigationViewItemInvokedEventArgs const&)
     *  @brief      Routes the desktop destinations from the collapsible navigation
     */
    void MainWindow::DesktopNavigation_ItemInvoked(NavigationView const&, NavigationViewItemInvokedEventArgs const& args)
    {
        auto item = args.InvokedItemContainer();
        if (!item || m_workspace.boards.empty()) {
            return;
        }
        auto tag = unbox_value<hstring>(item.Tag());
        if (tag == L"account") {
            auto flyout = Primitives::FlyoutBase::GetAttachedFlyout(AccountNavigation());
            flyout.XamlRoot(Root().XamlRoot());
            flyout.ShowAt(AccountNavigation());
        } else if (tag == L"today") {
            openWeeklyPlanning(false);
        } else if (tag == L"library") {
            openLibrary();
        } else {
            m_currentView = tag == L"day" ? WorkspaceView::MyDay : WorkspaceView::Plans;
            showCurrentView();
        }
    }

    /** @fcn        void MainWindow::openWeeklyPlanning(bool)
     *  @brief      Opens Day or Week on the weekly Board through the existing navigation
     */
    void MainWindow::openWeeklyPlanning(bool week)
    {
        auto board = std::find_if(m_workspace.boards.begin(), m_workspace.boards.end(),
                                  [](auto const& value) { return value.isWeekBoard && value.followsCurrentWeek; });
        if (board == m_workspace.boards.end()) {
            board = std::find_if(m_workspace.boards.begin(), m_workspace.boards.end(),
                                  [](auto const& value) { return value.isWeekBoard; });
        }
        if (board == m_workspace.boards.end()) {
            showError(L"This workspace has no weekly Board.");
            return;
        }
        auto id = board->id;
        selectBoard(id);
        if (m_workspace.selectedBoardId == id) {
            m_currentView = week ? WorkspaceView::Week : WorkspaceView::Today;
            showCurrentView();
            BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
        }
    }

    /** @fcn        void MainWindow::showMyDayView()
     *  @brief      Presents a small daily plan and expands into original Cards and scheduled work
     */
    void MainWindow::showMyDayView()
    {
        const bool opening = m_myDayClosing || MyDayOverlay().Visibility() != Visibility::Visible;
        if (m_myDayClosing) {
            m_myDayClosing = false;
            m_myDayDismissAnimation.Stop();
        }
        MyDaySheet().Opacity(1);
        MyDaySheetTranslation().Y(0);
        MyDayOverlay().IsHitTestVisible(true);
        MyDayContent().Children().Clear();
        MyDayOverlay().Visibility(Visibility::Visible);
        updateMyDayHeight();
        BoardName().Text(L"My day");
        auto date = dayKey();
        auto saved = std::find_if(m_workspace.dailyPlans.begin(), m_workspace.dailyPlans.end(),
                                  [&date](auto const& plan) { return plan.date == date; });

        StackPanel page;
        page.MaxWidth(980);
        page.Spacing(16);
        MyDayContent().Children().Append(page);
        page.Children().Append(dayText(date, 13));

        Grid panels;
        panels.ColumnSpacing(18);
        panels.RowSpacing(18);
        ColumnDefinition directionColumn;
        directionColumn.Width(GridLength{3, GridUnitType::Star});
        panels.ColumnDefinitions().Append(directionColumn);
        ColumnDefinition commitmentsColumn;
        commitmentsColumn.Width(GridLength{2, GridUnitType::Star});
        panels.ColumnDefinitions().Append(commitmentsColumn);

        StackPanel direction;
        direction.Spacing(12);
        direction.Children().Append(dayText(L"My direction", 22));
        direction.Children().Append(dayText(saved == m_workspace.dailyPlans.end() || saved->direction.empty()
            ? L"What would make today worthwhile?" : saved->direction, 18));

        auto edit = dayAction(saved == m_workspace.dailyPlans.end() ? L"Shape my day" : L"Adjust my plan");
        edit.Click([this](auto const&, RoutedEventArgs const&) { editDailyPlan(); });
        direction.Children().Append(edit);
        direction.Children().Append(dayText(L"Chosen priorities", 18));

        if (saved == m_workspace.dailyPlans.end() || saved->priorities.empty()) {
            direction.Children().Append(dayText(L"Choose the activities that support your direction."));
        } else {
            for (auto const& priority : saved->priorities) {
                auto board = std::find_if(m_workspace.boards.begin(), m_workspace.boards.end(),
                                          [&priority](auto const& value) { return value.id == priority.boardId; });
                bool found = false;
                if (board != m_workspace.boards.end()) {
                    for (auto const& list : board->lists) {
                        auto card = std::find_if(list.cards.begin(), list.cards.end(),
                                                 [&priority](auto const& value) { return value.id == priority.cardId; });
                        if (card == list.cards.end()) {
                            continue;
                        }
                        found = true;
                        auto open = dayAction(card->title);
                        open.HorizontalAlignment(HorizontalAlignment::Stretch);
                        open.HorizontalContentAlignment(HorizontalAlignment::Left);
                        open.Content(dayText(card->title, 16));
                        open.Click([this, owner = board->id, listId = list.id, id = card->id](auto const&, RoutedEventArgs const&) {
                            dismissMyDay();
                            showCard(owner, listId, id);
                        });
                        direction.Children().Append(open);
                        direction.Children().Append(dayText(board->title + L" / " + list.title, 12));
                        auto organize = dayAction(L"Open its Board");
                        organize.Click([this, owner = board->id](auto const&, RoutedEventArgs const&) {
                            dismissMyDay();
                            selectBoard(owner);
                            if (m_workspace.selectedBoardId == owner) {
                                m_planListId.clear();
                                m_currentView = WorkspaceView::PlanLists;
                                showCurrentView();
                                BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
                            }
                        });
                        direction.Children().Append(organize);
                    }
                }
                if (!found) {
                    direction.Children().Append(dayText(priority.title + L" — unavailable. Adjust your plan to choose another activity."));
                }
            }
        }

        StackPanel commitments;
        commitments.Spacing(10);
        commitments.Children().Append(dayText(L"Commitments", 22));
        commitments.Children().Append(dayText(L"Scheduled for today", 13));
        std::size_t count = 0;
        for (auto const& board : m_workspace.boards) {
            for (auto const& list : board.lists) {
                for (auto const& card : list.cards) {
                    if (!demo::cardScheduledBetween(card, date, date)) {
                        continue;
                    }
                    auto open = dayAction(card.title);
                    open.Content(dayText(card.title));
                    open.Click([this, owner = board.id, listId = list.id, id = card.id](auto const&, RoutedEventArgs const&) {
                        dismissMyDay();
                        showCard(owner, listId, id);
                    });
                    commitments.Children().Append(open);
                    commitments.Children().Append(dayText(board.title + L" / " + list.title, 12));
                    commitments.Children().Append(dayText(L"Start: " + card.start + L"\nDue: " + card.due, 12));
                    ++count;
                }
            }
        }
        if (count == 0) {
            commitments.Children().Append(dayText(L"No dated commitments today. Open an activity to set its start or due date."));
        }
        auto day = dayAction(L"Open my Day");
        day.Click([this](auto const&, RoutedEventArgs const&) { openWeeklyPlanning(false); });
        commitments.Children().Append(day);
        auto week = dayAction(L"Review my Week");
        week.Click([this](auto const&, RoutedEventArgs const&) { openWeeklyPlanning(true); });
        commitments.Children().Append(week);

        auto panel = [](StackPanel const& content) {
            Border border;
            border.Background(Media::SolidColorBrush(Windows::UI::Color{255, 255, 253, 249}));
            border.CornerRadius(CornerRadius{12, 12, 12, 12});
            border.Padding(Thickness{20, 20, 20, 20});
            border.Child(content);
            return border;
        };
        auto left = panel(direction);
        auto right = panel(commitments);
        Grid::SetColumn(right, 1);
        panels.Children().Append(left);
        panels.Children().Append(right);
        page.Children().Append(panels);

        auto explore = dayAction(L"Explore my Library");
        explore.Click([this](auto const&, RoutedEventArgs const&) { openLibrary(); });
        page.Children().Append(explore);
        if (opening && Windows::UI::ViewManagement::UISettings().AnimationsEnabled()) {
            using namespace Media::Animation;
            if (m_myDayAnimation) { m_myDayAnimation.Stop(); }
            m_myDayAnimation = Storyboard();
            DoubleAnimation rise;
            rise.From(BoardScroll().ActualHeight());
            rise.To(0.0);
            rise.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds{350}));
            CubicEase ease;
            ease.EasingMode(EasingMode::EaseOut);
            rise.EasingFunction(ease);
            rise.EnableDependentAnimation(true);
            Storyboard::SetTarget(rise, MyDaySheetTranslation());
            Storyboard::SetTargetProperty(rise, L"Y");
            m_myDayAnimation.Children().Append(rise);
            m_myDayAnimation.Begin();
        }
    }

    /** @fcn        void MainWindow::updateMyDayHeight()
     *  @brief      Keeps a saved height within the available window area
     */
    void MainWindow::updateMyDayHeight()
    {
        const double available = BoardScroll().ActualHeight();
        const double maximum = (std::max)(0.0, available * 0.85);
        MyDaySheet().MaxHeight(maximum);
        MyDaySheet().Height(m_workspace.myDayHeightRatio > 0
            ? std::clamp(available * m_workspace.myDayHeightRatio, (std::min)(180.0, maximum), maximum)
            : std::numeric_limits<double>::quiet_NaN());
    }

    /** @fcn        void MainWindow::resizeMyDay(double height, bool save)
     *  @brief      Resizes from the title grip and saves only completed gestures or keyboard steps
     */
    void MainWindow::resizeMyDay(double height, bool save)
    {
        const double available = BoardScroll().ActualHeight();
        if (available <= 0 || !std::isfinite(height)) {
            return;
        }
        const bool automatic = height < 0;
        const double maximum = available * 0.85;
        const double chosen = std::clamp(height, (std::min)(180.0, maximum), maximum);
        MyDaySheet().Height(automatic ? std::numeric_limits<double>::quiet_NaN() : chosen);
        if (save) {
            try {
                auto updated = m_workspace;
                updated.myDayHeightRatio = automatic ? 0 : (std::min)(0.85, chosen / available);
                demo::saveWorkspaceStore(m_workspacePath, updated);
                m_workspace = std::move(updated);
            } catch (std::exception const& error) {
                updateMyDayHeight();
                showError(std::wstring(to_hstring(error.what())));
            } catch (hresult_error const& error) {
                updateMyDayHeight();
                showError(std::wstring(error.message()));
            }
        }
    }

    /** @fcn        void MainWindow::hideMyDaySheet()
     *  @brief      Slides the daily panel below the window while immediately returning input to the destination
     */
    void MainWindow::hideMyDaySheet()
    {
        if (MyDayOverlay().Visibility() != Visibility::Visible || m_myDayClosing) {
            return;
        }
        const double offset = MyDaySheetTranslation().Y();
        if (m_myDayAnimation) { m_myDayAnimation.Stop(); }
        MyDaySheetTranslation().Y(offset);
        MyDayOverlay().IsHitTestVisible(false);
        if (!Windows::UI::ViewManagement::UISettings().AnimationsEnabled()) {
            MyDayOverlay().Visibility(Visibility::Collapsed);
            MyDaySheetTranslation().Y(0);
            return;
        }
        using namespace Media::Animation;
        m_myDayClosing = true;
        m_myDayDismissAnimation = Storyboard();
        DoubleAnimation slide;
        slide.From(offset);
        slide.To((std::max)(offset, MyDayOverlay().ActualHeight()) + 32.0);
        slide.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds{400}));
        slide.EnableDependentAnimation(true);
        CubicEase ease;
        ease.EasingMode(EasingMode::EaseInOut);
        slide.EasingFunction(ease);
        Storyboard::SetTarget(slide, MyDaySheetTranslation());
        Storyboard::SetTargetProperty(slide, L"Y");
        m_myDayDismissAnimation.Children().Append(slide);
        m_myDayDismissAnimation.Completed([weak = get_weak()](auto const&, auto const&) {
            if (auto self = weak.get(); self && self->m_myDayClosing) {
                self->MyDayOverlay().Visibility(Visibility::Collapsed);
                self->m_myDayClosing = false;
                self->m_myDayDismissAnimation.Stop();
                self->MyDaySheet().Opacity(1);
                self->MyDaySheetTranslation().Y(0);
            }
        });
        m_myDayDismissAnimation.Begin();
    }

    /** @fcn        void MainWindow::dismissMyDay()
     *  @brief      Reveals Day beneath the daily planning sheet without changing saved plans
     */
    void MainWindow::dismissMyDay()
    {
        if (m_currentView != WorkspaceView::MyDay) {
            return;
        }
        m_currentView = currentBoard().isWeekBoard ? WorkspaceView::Today : WorkspaceView::Plans;
        showCurrentView();
        TodayView().Focus(FocusState::Keyboard);
    }

    /** @fcn        void MainWindow::editDailyPlan()
     *  @brief      Saves daily direction and owner-qualified Card references after explicit confirmation
     */
    void MainWindow::editDailyPlan()
    {
        auto date = dayKey();
        demo::DailyPlan draft{date, {}, {}};
        auto existing = std::find_if(m_workspace.dailyPlans.begin(), m_workspace.dailyPlans.end(),
                                     [&date](auto const& plan) { return plan.date == date; });
        if (existing != m_workspace.dailyPlans.end()) {
            draft = *existing;
        }

        ContentDialog dialog;
        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Shape my day"));
        dialog.PrimaryButtonText(L"Save plan");
        dialog.CloseButtonText(L"Cancel");

        StackPanel content;
        content.Spacing(12);
        TextBox direction;
        direction.Header(box_value(L"My direction"));
        direction.PlaceholderText(L"What would make today worthwhile?");
        direction.AcceptsReturn(true);
        direction.TextWrapping(TextWrapping::Wrap);
        direction.MaxLength(2000);
        direction.Text(draft.direction);
        content.Children().Append(direction);
        content.Children().Append(dayText(L"Choose priorities from your activities"));

        TextBox search;
        search.PlaceholderText(L"Find an activity");
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(search, L"Find an activity for My day");
        content.Children().Append(search);

        StackPanel choices;
        choices.Spacing(4);
        std::vector<std::pair<demo::PriorityLink, CheckBox>> selections;
        for (auto const& board : m_workspace.boards) {
            for (auto const& list : board.lists) {
                for (auto const& card : list.cards) {
                    CheckBox choice;
                    choice.Content(dayText(card.title + L"\n" + board.title + L" / " + list.title));
                    choice.IsChecked(std::any_of(draft.priorities.begin(), draft.priorities.end(), [&board, &card](auto const& link) {
                        return link.boardId == board.id && link.cardId == card.id;
                    }));
                    selections.push_back({{board.id, card.id, card.title}, choice});
                    choices.Children().Append(choice);
                }
            }
        }
        search.TextChanged([selections](auto const& sender, TextChangedEventArgs const&) {
            auto text = std::wstring(sender.template as<TextBox>().Text());
            for (auto const& [link, choice] : selections) {
                bool matches = text.empty() || FindNLSStringEx(LOCALE_NAME_USER_DEFAULT, FIND_FROMSTART | NORM_IGNORECASE,
                    link.title.c_str(), -1, text.c_str(), -1, nullptr, nullptr, nullptr, 0) >= 0;
                choice.Visibility(matches ? Visibility::Visible : Visibility::Collapsed);
            }
        });
        ScrollViewer scroll;
        scroll.MaxHeight(220);
        scroll.Content(choices);
        content.Children().Append(scroll);

        auto error = dayText(L"");
        error.Visibility(Visibility::Collapsed);
        content.Children().Append(error);
        dialog.Content(content);
        dialog.PrimaryButtonClick([this, date, direction, selections, error](auto const&, ContentDialogButtonClickEventArgs const& args) {
            try {
                demo::DailyPlan plan{date, std::wstring(direction.Text()), {}};
                for (auto const& [link, choice] : selections) {
                    if (choice.IsChecked().Value()) {
                        plan.priorities.push_back(link);
                    }
                }
                auto updated = m_workspace;
                auto position = std::find_if(updated.dailyPlans.begin(), updated.dailyPlans.end(),
                                             [&date](auto const& value) { return value.date == date; });
                if (position == updated.dailyPlans.end()) {
                    updated.dailyPlans.push_back(std::move(plan));
                } else {
                    *position = std::move(plan);
                }
                commitWorkspace(std::move(updated));
            } catch (hresult_error const& failure) {
                error.Text(failure.message());
                error.Visibility(Visibility::Visible);
                args.Cancel(true);
            } catch (std::exception const& failure) {
                error.Text(to_hstring(failure.what()));
                error.Visibility(Visibility::Visible);
                args.Cancel(true);
            }
        });
        dialog.ShowAsync();
    }
}
