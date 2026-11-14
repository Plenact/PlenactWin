#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include <filesystem>
#include <stdexcept>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace
{
    TextBlock label(std::wstring const& value, double size = 15)
    {
        TextBlock result;
        result.Text(value);
        result.FontSize(size);
        result.TextWrapping(TextWrapping::Wrap);
        return result;
    }

    Button action(std::wstring const& value)
    {
        Button result;
        result.Content(box_value(value));
        result.MinHeight(48);
        result.MinWidth(240);
        result.HorizontalAlignment(HorizontalAlignment::Left);
        return result;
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
            m_board = demo::loadWorkspace(fixturePath());
            showWorkspace();
        } catch (hresult_error const& error) {
            PageContent().Children().Append(label(L"The demo workspace could not be opened.", 24));
            PageContent().Children().Append(label(std::wstring(error.message())));
        } catch (std::exception const& error) {
            PageContent().Children().Append(label(L"The demo workspace could not be opened.", 24));
            PageContent().Children().Append(label(std::wstring(to_hstring(error.what()))));
        }
    }

    void MainWindow::showWorkspace()
    {
        auto children = PageContent().Children();
        children.Clear();
        children.Append(label(L"Your workspace", 32));
        children.Append(label(L"Keep the next step clear, and the rest can wait."));
        auto button = action(m_board.title + L"  ›");
        button.Click([this](auto const&, auto const&) { showBoard(); });
        children.Append(button);
        children.Append(label(L"Sample content stays on this device. Nothing is sent or saved.", 13));
        button.Focus(FocusState::Programmatic);
    }

    void MainWindow::showBoard()
    {
        auto children = PageContent().Children();
        children.Clear();
        auto back = action(L"‹  Your workspace");
        back.Click([this](auto const&, auto const&) { showWorkspace(); });
        children.Append(back);
        children.Append(label(m_board.title, 30));
        children.Append(label(L"Your plans, gathered in one Board."));
        if (m_board.lists.empty()) {
            children.Append(label(L"This Board has no active lists."));
        }
        for (std::size_t index = 0; index < m_board.lists.size(); ++index) {
            auto button = action(m_board.lists[index].title + L"  ›");
            button.Click([this, index](auto const&, auto const&) { showList(index); });
            children.Append(button);
        }
        back.Focus(FocusState::Programmatic);
    }

    void MainWindow::showList(std::size_t listIndex)
    {
        auto const& list = m_board.lists.at(listIndex);
        auto children = PageContent().Children();
        children.Clear();
        auto back = action(L"‹  " + m_board.title);
        back.Click([this](auto const&, auto const&) { showBoard(); });
        children.Append(back);
        children.Append(label(list.title, 30));
        if (list.cards.empty()) {
            children.Append(label(L"This list has no active cards."));
        }
        for (std::size_t index = 0; index < list.cards.size(); ++index) {
            auto button = action(list.cards[index].title + L"  ›");
            button.Click([this, listIndex, index](auto const&, auto const&) {
                showCard(listIndex, index);
            });
            children.Append(button);
        }
        back.Focus(FocusState::Programmatic);
    }

    void MainWindow::showCard(std::size_t listIndex, std::size_t cardIndex)
    {
        auto const& list = m_board.lists.at(listIndex);
        auto const& card = list.cards.at(cardIndex);
        auto children = PageContent().Children();
        children.Clear();
        auto back = action(L"‹  " + list.title);
        back.Click([this, listIndex](auto const&, auto const&) { showList(listIndex); });
        children.Append(back);
        children.Append(label(card.title, 30));
        children.Append(label(L"DESCRIPTION", 12));
        children.Append(label(card.description.empty() ? L"No additional notes in this sample."
                                                       : card.description));
        children.Append(label(L"START", 12));
        children.Append(label(card.start.empty() ? L"Not scheduled" : card.start));
        children.Append(label(L"DUE", 12));
        children.Append(label(card.due.empty() ? L"No due date" : card.due));
        if (!card.location.empty()) {
            children.Append(label(L"PLACE", 12));
            children.Append(label(card.location));
        }
        if (!card.labels.empty()) {
            children.Append(label(L"LABELS", 12));
            for (auto const& name : card.labels) {
                children.Append(label(name));
            }
        }
        if (!card.checklists.empty()) {
            children.Append(label(L"CHECKLISTS", 12));
            for (auto const& checklist : card.checklists) {
                children.Append(label(checklist.title, 18));
                for (auto const& item : checklist.items) {
                    children.Append(label((item.completed ? L"✓  " : L"○  ")
                                          + item.title + L"  [" + item.kind + L"]"));
                }
            }
            back.Focus(FocusState::Programmatic);
        }
    }
}
