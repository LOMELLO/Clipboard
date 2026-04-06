cmake_minimum_required(VERSION 3.16)
project(ClipboardApp)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick Network Widgets Concurrent)

set(SOURCES
    main.cpp
    backend/backend.cpp
    backend/window_effects/WindowEffects.cpp
    backend/serv.cpp
    backend/ip.cpp
    backend/socket.cpp
    backend/examplethreads.cpp
    backend/reciver.cpp
)

set(HEADERS
    backend/backend.h
    backend/server.h
    backend/window_effects/WindowEffects.h
    backend/ip.h
    backend/examplethreads.h
    backend/reciver.h
)

add_executable(ClipboardApp ${SOURCES} ${HEADERS})

if(WIN32)
    target_sources(ClipboardApp PRIVATE windoweffects win.cpp)
    target_link_libraries(ClipboardApp PRIVATE dwmapi)
endif()

if(APPLE)
    enable_language(OBJCXX)
    target_sources(ClipboardApp PRIVATE windoweffects_mac.mm)
    target_link_libraries(ClipboardApp PRIVATE "-framework AppKit")
    set_target_properties(ClipboardApp PROPERTIES
        MACOSX_BUNDLE BUNDLE_IDENTIFIER "com.clipboard.app"
    )
endif()

qt_add_qml_module(ClipboardApp
    URI Clipboard
    VERSION 1.0
    NO_PLUGIN
    QML_FILES
        ui/main.qml
        ui/settings.qml
        ui/components/MyButton.qml
)

# Исправлено: все target_link_libraries с PRIVATE
target_link_libraries(ClipboardApp
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::Widgets
        Qt6::Network
        Qt6::Concurrent
)

target_include_directories(ClipboardApp PRIVATE     
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/backend
    ${CMAKE_CURRENT_SOURCE_DIR}/backend/window_effects)


