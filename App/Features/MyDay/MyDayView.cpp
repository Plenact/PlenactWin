/**************************************************************************************************/
/** @file       MyDayView.cpp
 *  @brief      Desktop daily direction, linked priorities, and routes into planning
 */
/**************************************************************************************************/

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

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


/**************************************************************************************************/
/** @name       Anonymous namespace (MyDayView.cpp)
 *  @brief      Daily planning date and control helpers
 *  @details    Creates local date keys and consistent text/action controls for the My day surface.
 */
/**************************************************************************************************/

namespace
{
    /** @fn         std::wstring dayKey()
     *  @brief      Returns today's local calendar date for daily plan ownership
     */
    std::wstring dayKey()
    {
        SYSTEMTIME date{}; /* Calendar value or stored date document being inspected */

        GetLocalTime(&date);
        std::wostringstream text; /* Prepared text read from the current draft or assembled for display */

        text << date.wYear << L'-' << std::setfill(L'0') << std::setw(2) << date.wMonth << L'-' << std::setw(2) << date.wDay;

        return text.str();
    }


    /** @fn         TextBlock dayText(std::wstring const&, double)
     *  @brief      Creates wrapping text for the daily planning surface
     *
     *  @param      text  Text supplied for display or parsing by this helper
     *  @param      size  Requested text size in device-independent pixels
     */
    TextBlock dayText(std::wstring const& text, double size = 14)
    {
        TextBlock block; /* Display surface grouping block in day Text */

        block.Text(text);
        block.FontSize(size);
        block.TextWrapping(TextWrapping::Wrap);

        return block;
    }


    /** @fn         Button dayAction(std::wstring const&)
     *  @brief      Creates a consistently sized daily planning action
     *
     *  @param      title  Display title supplied to the current UI or record
     */
    Button dayAction(std::wstring const& title)
    {
        Button button; /* Action control returned to the caller */

        button.Content(box_value(title));
        button.HorizontalAlignment(HorizontalAlignment::Left);

        return button;
    }
}


/**************************************************************************************************/
/** @namespace  winrt::Plenact::implementation
 *  @brief      My day panel and desktop planning navigation
 *  @details    Presents direction, priorities, and commitments; manages panel sizing, dismissal, and daily planning routes.
 */
/**************************************************************************************************/

namespace winrt::Plenact::implementation
{
    /**********************************************************************************************/
    /** @fn         void MainWindow::ToggleNavigation_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Expands or collapses desktop navigation from the Plenact icon
     */
    /**********************************************************************************************/
    void MainWindow::ToggleNavigation_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        DesktopNavigation().IsPaneOpen(!DesktopNavigation().IsPaneOpen());
    }


    /** @fn         void MainWindow::DesktopNavigation_ItemInvoked(NavigationView const&, NavigationViewItemInvokedEventArgs const&)
     *  @brief      Routes the desktop destinations from the collapsible navigation
     *
     *  @param      args  Navigation event identifying the sidebar destination selected by the user
     */
    void MainWindow::DesktopNavigation_ItemInvoked(NavigationView const&, NavigationViewItemInvokedEventArgs const& args)
    {
        auto item = args.InvokedItemContainer(); /* Checklist action or menu entry currently being inspected or rendered */

        if (!item || m_workspace.boards.empty()) {

            return;
        }

        auto tag = unbox_value<hstring>(item.Tag()); /* Stable UI tag identifying the requested item or action */

        if (tag == L"account") {

            /* Transient menu associated with the current navigation control */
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


    /** @fn         void MainWindow::openWeeklyPlanning(bool)
     *  @brief      Opens Day or Week on the weekly Board through the existing navigation
     *
     *  @param      week  True opens the Week tab; false opens the Day tab for today
     */
    void MainWindow::openWeeklyPlanning(bool week)
    {
        /* Board record owning the current Lists */
        auto board = std::find_if(m_workspace.boards.begin(), m_workspace.boards.end(), [](auto const& value) {

            return value.isWeekBoard && value.followsCurrentWeek;
        });

        if (board == m_workspace.boards.end()) {

            board = std::find_if(m_workspace.boards.begin(), m_workspace.boards.end(), [](auto const& value) {

                return value.isWeekBoard;
            });

        }

        if (board == m_workspace.boards.end()) {

            showError(L"This workspace has no weekly Board.");

            return;
        }

        auto id = board->id; /* Stable identity retained across callbacks and model updates */

        selectBoard(id);

        if (m_workspace.selectedBoardId == id) {

            m_currentView = week ? WorkspaceView::Week : WorkspaceView::Today;
            showCurrentView();
            BoardScroll().ChangeView(0.0, 0.0, nullptr, true);
        }
    }


    /** @fn         void MainWindow::startMyDayStartupPresentation()
     *  @brief      Render Day immediately, then offer My day after a startup-only 200 ms pause.
     *  @details    Input, navigation, editors, or Card details cancel the delayed offer. Manual opening stays immediate.
     */
    void MainWindow::startMyDayStartupPresentation()
    {
        m_currentView = WorkspaceView::Today;
        bool weekly   = std::any_of(m_workspace.boards.begin(), m_workspace.boards.end(), [](auto const& board) {

            return board.isWeekBoard;
        }); /* The existing weekly destination logic owns Board selection and persistence. */

        if (weekly) {

            openWeeklyPlanning(false);
        } else {

            showCurrentView();

            return;
        }

        if (m_currentView != WorkspaceView::Today || !currentBoard().isWeekBoard)

            return;
        auto boardId = currentBoard().id; /* Never raise the sheet over a different destination. */

        m_myDayStartupOpeningTimer = DispatcherQueue().CreateTimer();
        m_myDayStartupOpeningTimer.IsRepeating(false);
        m_myDayStartupOpeningTimer.Interval(std::chrono::milliseconds{200});
        m_myDayStartupOpeningTimer.Tick([weak = get_weak(), boardId](auto const&, auto const&) {

            if (auto self = weak.get()) {

                self->cancelMyDayStartupDismissal();

                if (self->m_currentView != WorkspaceView::Today || self->currentBoard().id != boardId || self->hasModalEditor()
                    || self->CardOverlay().Visibility() == Visibility::Visible)

                    return;
                self->m_currentView = WorkspaceView::MyDay;
                self->showCurrentView();
                self->startMyDayStartupDismissal();
            }

        });

        m_myDayStartupOpeningTimer.Start();
    }


    /** @fn         void MainWindow::cancelMyDayStartupDismissal()
     *  @brief      Cancels startup-only opening and dismissal without changing the displayed plan
     */
    void MainWindow::cancelMyDayStartupDismissal()
    {
        if (m_myDayStartupOpeningTimer) {

            m_myDayStartupOpeningTimer.Stop();
            m_myDayStartupOpeningTimer = nullptr;
        }

        if (m_myDayStartupTimer) {

            m_myDayStartupTimer.Stop();
            m_myDayStartupTimer = nullptr;
        }
    }


    /** @fn         void MainWindow::startMyDayStartupDismissal()
     *  @brief      Lets an untouched startup preview slide away after 1.75 seconds
     *  @details    Called only after initial rendering; later navigation never rearms the timer.
     *              Open editors, popups, and Card details prevent automatic dismissal.
     */
    void MainWindow::startMyDayStartupDismissal()
    {
        cancelMyDayStartupDismissal();

        if (m_currentView != WorkspaceView::MyDay || MyDayOverlay().Visibility() != Visibility::Visible) {

            return;
        }

        m_myDayStartupTimer = DispatcherQueue().CreateTimer();
        m_myDayStartupTimer.IsRepeating(false);
        m_myDayStartupTimer.Interval(std::chrono::milliseconds{1750});
        m_myDayStartupTimer.Tick([weak = get_weak()](auto const&, auto const&) {

            if (auto self = weak.get()) {

                self->cancelMyDayStartupDismissal();

                if (self->m_currentView == WorkspaceView::MyDay && !self->m_myDayClosing
                    && self->MyDayOverlay().Visibility() == Visibility::Visible && self->CardOverlay().Visibility() != Visibility::Visible
                    && Media::VisualTreeHelper::GetOpenPopupsForXamlRoot(self->Root().XamlRoot()).Size() == 0) {

                    self->dismissMyDay();
                }
            }

        });

        m_myDayStartupTimer.Start();
    }


    /** @fn         void MainWindow::showMyDayView()
     *  @brief      Presents a small daily plan and expands into original Cards and scheduled work
     */
    void MainWindow::showMyDayView()
    {
        /* Whether this render begins a newly visible panel interaction */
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
        auto date = dayKey(); /* Calendar value or stored date document being inspected */
        /* Matching saved position in the current retained collection */
        auto saved = std::find_if(m_workspace.dailyPlans.begin(), m_workspace.dailyPlans.end(), [&date](auto const& plan) {

            return plan.date == date;
        });

        StackPanel page; /* Display surface grouping page in show My Day View */

        page.MaxWidth(980);
        page.Spacing(12);
        MyDayContent().Children().Append(page);
        MyDayResizeThumb().Tag(box_value(date)); /* Date belongs to the defined, draggable header. */

        Grid panels; /* Display surface grouping panels in show My Day View */

        panels.ColumnSpacing(14);
        panels.RowSpacing(14);
        ColumnDefinition directionColumn; /* Layout definition controlling space for direction Column */

        directionColumn.Width(GridLength{3, GridUnitType::Star});
        panels.ColumnDefinitions().Append(directionColumn);
        ColumnDefinition commitmentsColumn; /* Layout definition controlling space for commitments Column */

        commitmentsColumn.Width(GridLength{2, GridUnitType::Star});
        panels.ColumnDefinitions().Append(commitmentsColumn);

        StackPanel direction; /* Controls showing the saved daily direction and chosen priorities */

        direction.Spacing(10);
        direction.Children().Append(dayText(L"My direction", 20));
        direction.Children().Append(dayText(
            saved == m_workspace.dailyPlans.end() || saved->direction.empty() ? L"What would make today worthwhile?" : saved->direction,
            16));

        /* Action opening the daily direction and priority editor */
        auto edit = dayAction(saved == m_workspace.dailyPlans.end() ? L"Shape my day" : L"Adjust my plan");

        edit.Click([this](auto const&, RoutedEventArgs const&) {

            editDailyPlan();
        });

        direction.Children().Append(edit);
        direction.Children().Append(dayText(L"Chosen priorities", 16));

        if (saved == m_workspace.dailyPlans.end() || saved->priorities.empty()) {

            direction.Children().Append(dayText(L"Choose the activities that support your direction."));
        } else {

            /* Current priority from saved->priorities; iteration preserves collection order */
            for (auto const& priority : saved->priorities) {

                /* Board record owning the current Lists */
                auto board = std::find_if(m_workspace.boards.begin(), m_workspace.boards.end(), [&priority](auto const& value) {

                    return value.id == priority.boardId;
                });

                bool found = false; /* Whether a matching active Card has been located */

                if (board != m_workspace.boards.end()) {

                    for (auto const& list : board->lists) { /* Current list from board->lists; iteration preserves collection order */

                        /* Card record being inspected or updated in this operation */
                        auto card = std::find_if(list.cards.begin(), list.cards.end(), [&priority](auto const& value) {

                            return value.id == priority.cardId;
                        });

                        if (card == list.cards.end()) {

                            continue;
                        }

                        found     = true;
                        auto open = dayAction(card->title); /* Action opening the selected commitment or priority Card */

                        open.HorizontalAlignment(HorizontalAlignment::Stretch);
                        open.HorizontalContentAlignment(HorizontalAlignment::Left);
                        open.Content(dayText(card->title, 16));
                        open.Click([this, owner = board->id, listId = list.id, id = card->id](auto const&, RoutedEventArgs const&) {

                            dismissMyDay();
                            showCard(owner, listId, id);
                        });

                        direction.Children().Append(open);
                        direction.Children().Append(dayText(board->title + L" / " + list.title, 12));
                        auto organize = dayAction(L"Open its Board"); /* Action navigating to the priority Card owning Board */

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

        StackPanel commitments; /* Activities whose stored schedule includes the current day */

        commitments.Spacing(8);
        commitments.Children().Append(dayText(L"Commitments", 20));
        commitments.Children().Append(dayText(L"Scheduled for today", 13));
        std::size_t count = 0; /* Number of matching entries accumulated for the current result */

        for (auto const& board : m_workspace.boards) { /* Current board from m_workspace.boards; iteration preserves collection order */

            for (auto const& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

                for (auto const& card : list.cards) { /* Current card from list.cards; iteration preserves collection order */

                    if (!demo::cardScheduledBetween(card, date, date)) {

                        continue;
                    }

                    auto open = dayAction(card.title); /* Action opening the selected commitment or priority Card */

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

        auto day = dayAction(L"Open my Day"); /* Calendar day or normalized date key used for scheduling */

        day.Click([this](auto const&, RoutedEventArgs const&) {

            openWeeklyPlanning(false);
        });

        commitments.Children().Append(day);
        auto week = dayAction(L"Review my Week"); /* ISO week number or action opening the weekly Planning view */

        week.Click([this](auto const&, RoutedEventArgs const&) {

            openWeeklyPlanning(true);
        });

        commitments.Children().Append(week);

        auto panel = [](StackPanel const& content) {                /* Daily planning surface or reusable section container */

                                                     Border border; /* Display surface grouping border in show My Day View */

                                                     border.Background(Media::SolidColorBrush(Windows::UI::Color{255, 255, 253, 249}));
                                                     border.CornerRadius(CornerRadius{12, 12, 12, 12});
                                                     border.Padding(Thickness{16, 16, 16, 16});
                                                     border.Child(content);

                                                     return border;
        };

        auto left  = panel(direction);   /* Daily direction panel beside the commitments panel */
        auto right = panel(commitments); /* Commitments panel beside the daily direction panel */

        Grid::SetColumn(right, 1);
        panels.Children().Append(left);
        panels.Children().Append(right);
        page.Children().Append(panels);

        auto explore = dayAction(L"Explore my Library"); /* Action opening the workspace-wide Library */

        explore.Click([this](auto const&, RoutedEventArgs const&) {

            openLibrary();
        });

        page.Children().Append(explore);

        if (opening && Windows::UI::ViewManagement::UISettings().AnimationsEnabled()) {

            using namespace Media::Animation;

            if (m_myDayAnimation) {

                m_myDayAnimation.Stop();
            }

            m_myDayAnimation = Storyboard();
            DoubleAnimation rise; /* Upward translation used to reveal the My day panel */

            rise.From(BoardScroll().ActualHeight());
            rise.To(0.0);
            rise.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds{450}));
            CubicEase ease; /* Easing curve applied to the current UI transition */

            ease.EasingMode(EasingMode::EaseOut);
            rise.EasingFunction(ease);
            rise.EnableDependentAnimation(true);
            Storyboard::SetTarget(rise, MyDaySheetTranslation());
            Storyboard::SetTargetProperty(rise, L"Y");
            m_myDayAnimation.Children().Append(rise);
            m_myDayAnimation.Begin();
        }
    }


    /** @fn         void MainWindow::updateMyDayHeight()
     *  @brief      Keeps a saved height within the available window area
     */
    void MainWindow::updateMyDayHeight()
    {
        const double available = BoardScroll().ActualHeight();      /* Current Board content height in device-independent pixels */
        const double maximum   = (std::max)(0.0, available * 0.85); /* Upper panel-height bound calculated from the available viewport */

        MyDaySheet().MaxHeight(maximum);
        MyDaySheet().Height(m_workspace.myDayHeightRatio > 0
                                ? std::clamp(available * m_workspace.myDayHeightRatio, (std::min)(180.0, maximum), maximum)
                                : std::numeric_limits<double>::quiet_NaN());
    }


    /** @fn         void MainWindow::resizeMyDay(double height, bool save)
     *  @brief      Resizes from the title grip and saves only completed gestures or keyboard steps
     *
     *  @param      height  Requested panel height in device-independent pixels; negative selects automatic sizing
     *  @param      save  Whether the completed interaction persists the chosen height preference
     */
    void MainWindow::resizeMyDay(double height, bool save)
    {
        const double available = BoardScroll().ActualHeight(); /* Current Board content height in device-independent pixels */

        if (available <= 0 || !std::isfinite(height)) {

            return;
        }

        const bool automatic = height < 0;       /* Whether the user requested content-fit rather than a fixed proportion */
        const double maximum = available * 0.85; /* Upper panel-height bound calculated from the available viewport */
        /* Requested panel height clamped to its supported viewport bounds */
        const double chosen = std::clamp(height, (std::min)(180.0, maximum), maximum);

        MyDaySheet().Height(automatic ? std::numeric_limits<double>::quiet_NaN() : chosen);

        if (save) {

            try {

                auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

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


    /** @fn         void MainWindow::hideMyDaySheet()
     *  @brief      Slides the daily panel below the window while immediately returning input to the destination
     */
    void MainWindow::hideMyDaySheet()
    {
        if (MyDayOverlay().Visibility() != Visibility::Visible || m_myDayClosing) {

            return;
        }

        const double offset = MyDaySheetTranslation().Y(); /* Current panel translation retained when interrupting its animation */

        if (m_myDayAnimation) {

            m_myDayAnimation.Stop();
        }

        MyDaySheetTranslation().Y(offset);
        MyDayOverlay().IsHitTestVisible(false);

        if (!Windows::UI::ViewManagement::UISettings().AnimationsEnabled()) {

            MyDayOverlay().Visibility(Visibility::Collapsed);
            MyDaySheetTranslation().Y(0);

            return;
        }

        using namespace Media::Animation;
        m_myDayClosing          = true;
        m_myDayDismissAnimation = Storyboard();
        DoubleAnimation slide; /* Downward translation used to dismiss the My day panel */

        slide.From(offset);
        slide.To((std::max)(offset, MyDayOverlay().ActualHeight()) + 32.0);
        slide.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds{400}));
        slide.EnableDependentAnimation(true);
        CubicEase ease; /* Easing curve applied to the current UI transition */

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


    /** @fn         void MainWindow::dismissMyDay()
     *  @brief      Reveals Day beneath the daily planning sheet without changing saved plans
     */
    void MainWindow::dismissMyDay()
    {
        if (m_currentView != WorkspaceView::MyDay) {

            return;
        }

        m_currentView = currentBoard().isWeekBoard ? WorkspaceView::Today : WorkspaceView::Plans;
        showCurrentView(true); /* Dismissing a sheet is not a reason to recreate the Day Board. */
        TodayView().Focus(FocusState::Pointer);
    }


    /** @fn         void MainWindow::editDailyPlan()
     *  @brief      Saves daily direction and owner-qualified Card references after explicit confirmation
     */
    void MainWindow::editDailyPlan()
    {
        auto date = dayKey(); /* Calendar value or stored date document being inspected */

        demo::DailyPlan draft{date, {}, {}};
        /* Existing record found before applying an additive change */
        auto existing = std::find_if(m_workspace.dailyPlans.begin(), m_workspace.dailyPlans.end(), [&date](auto const& plan) {

            return plan.date == date;
        });

        if (existing != m_workspace.dailyPlans.end()) {

            draft = *existing;
        }

        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Shape my day"));
        dialog.PrimaryButtonText(L"Save plan");
        dialog.CloseButtonText(L"Cancel");

        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(12);
        TextBox direction; /* Controls showing the saved daily direction and chosen priorities */

        direction.Header(box_value(L"My direction"));
        direction.PlaceholderText(L"What would make today worthwhile?");
        direction.AcceptsReturn(true);
        direction.TextWrapping(TextWrapping::Wrap);
        direction.MaxLength(2000);
        direction.Text(draft.direction);
        content.Children().Append(direction);
        content.Children().Append(dayText(L"Choose priorities from your activities"));

        TextBox search; /* Draft text field for search; persisted only after explicit Save */

        search.PlaceholderText(L"Find an activity");
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(search, L"Find an activity for My day");
        content.Children().Append(search);

        StackPanel choices; /* Display surface grouping choices in edit Daily Plan */

        choices.Spacing(4);
        std::vector<std::pair<demo::PriorityLink, CheckBox>> selections; /* Priority links paired with their selection checkboxes */

        for (auto const& board : m_workspace.boards) { /* Current board from m_workspace.boards; iteration preserves collection order */

            for (auto const& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

                for (auto const& card : list.cards) { /* Current card from list.cards; iteration preserves collection order */

                    CheckBox choice; /* Current destination or archived-Card selection control */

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

            /* Draft text field for text; persisted only after explicit Save */
            auto text = std::wstring(sender.template as<TextBox>().Text());

            /* Paired values [link, choice] from selections; retained together while applying the selection */
            for (auto const& [link, choice] : selections) {

                bool matches = text.empty() /* Workspace content matching the current search or filter */
                            || FindNLSStringEx(LOCALE_NAME_USER_DEFAULT, FIND_FROMSTART | NORM_IGNORECASE, link.title.c_str(), -1,
                                               text.c_str(), -1, nullptr, nullptr, nullptr, 0)
                                   >= 0;
                choice.Visibility(matches ? Visibility::Visible : Visibility::Collapsed);
            }

        });

        ScrollViewer scroll; /* Scrollable container for content that can exceed the viewport */

        scroll.MaxHeight(220);
        scroll.Content(choices);
        content.Children().Append(scroll);

        auto error = dayText(L""); /* Failure details or inline error control used by the current operation */

        error.Visibility(Visibility::Collapsed);
        content.Children().Append(error);
        dialog.Content(content);
        dialog.PrimaryButtonClick([this, date, direction, selections, error](auto const&, ContentDialogButtonClickEventArgs const& args) {

            try {

                demo::DailyPlan plan{date, std::wstring(direction.Text()), {}};

                /* Paired values [link, choice] from selections; retained together while applying the selection */
                for (auto const& [link, choice] : selections) {

                    if (choice.IsChecked().Value()) {

                        plan.priorities.push_back(link);
                    }
                }

                auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */
                /* Insertion or lookup position within the ordered collection */
                auto position = std::find_if(updated.dailyPlans.begin(), updated.dailyPlans.end(), [&date](auto const& value) {

                    return value.date == date;
                });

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
