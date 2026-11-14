#pragma once

#include "MainWindow.g.h"
#include "DemoWorkspace.h"

namespace winrt::Plenact::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        void Root_Loaded(winrt::Windows::Foundation::IInspectable const&,
                         winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        demo::Board m_board;
        bool m_loaded = false;
        void showWorkspace();
        void showBoard();
        void showList(std::size_t listIndex);
        void showCard(std::size_t listIndex, std::size_t cardIndex);
    };
}

namespace winrt::Plenact::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
