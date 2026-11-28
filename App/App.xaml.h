/**************************************************************************************************/
/** @file       App.xaml.h
 *  @brief      App.xaml.cpp interface API
 *  @details    Application class declaration over the generated AppT projection base
 */
/**************************************************************************************************/
#pragma once

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

//Project Includes
#include "App.xaml.g.h"


//************************************************************************************************//
//                                       CLASS DECLARATIONS                                       //
//************************************************************************************************//

namespace winrt::Plenact::implementation
{

    /********************************************************************************************/
    /** @struct        App
     *  @brief      Owns application startup and the main desktop window
     */
    /********************************************************************************************/
    struct App : AppT<App>
    {

        //Constructors
        App();

        //Event Handlers
        void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&);

    private:
        //Private Variables
        winrt::Microsoft::UI::Xaml::Window window{nullptr}; /* main Plenact window, created in OnLaunched */
    };


}
