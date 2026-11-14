cmake_minimum_required(VERSION 3.24)

project(PlenactWin VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(Plenact WIN32
    Application/main.cpp
)

set_source_files_properties(Interface/Main.qml PROPERTIES
    QT_RESOURCE_ALIAS Main.qml
)
qt_add_qml_module(Plenact
    URI Plenact
    VERSION 1.0
    QML_FILES Interface/Main.qml
)

target_link_libraries(Plenact PRIVATE Qt6::Quick Qt6::QuickControls2)
set_target_properties(Plenact PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    qt_add_executable(PlenactInterfaceTests
        Test/Interface/WelcomeWindowTest.cpp
    )
    target_link_libraries(PlenactInterfaceTests PRIVATE
        Qt6::Quick Qt6::QuickControls2 Qt6::Test
    )
    target_compile_definitions(PlenactInterfaceTests PRIVATE
        PLENACT_MAIN_QML_PATH="${CMAKE_CURRENT_SOURCE_DIR}/Interface/Main.qml"
    )
    add_test(NAME Plenact.WelcomeWindow COMMAND PlenactInterfaceTests -platform offscreen)
    set_tests_properties(Plenact.WelcomeWindow PROPERTIES
        ENVIRONMENT "QSG_RHI_BACKEND=software"
        TIMEOUT 30
    )
endif()

if(WIN32)
    foreach(runtime_target IN ITEMS Plenact PlenactInterfaceTests)
        if(TARGET ${runtime_target})
            set(extra_plugins)
            if(runtime_target STREQUAL "PlenactInterfaceTests")
                set(extra_plugins --include-plugins qoffscreen)
            endif()
            add_custom_command(TARGET ${runtime_target} POST_BUILD
                COMMAND Qt6::windeployqt
                    "$<IF:$<CONFIG:Debug>,--debug,--release>"
                    --qmldir "${CMAKE_CURRENT_SOURCE_DIR}/Interface"
                    --no-translations
                    --no-compiler-runtime
                    ${extra_plugins}
                    "$<TARGET_FILE:${runtime_target}>"
                COMMENT "Deploying Qt runtime for ${runtime_target}"
                VERBATIM
            )
        endif()
    endforeach()
endif()
