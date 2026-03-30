# cmake_minimum_required(VERSION 3.16)
# project(ClipboardProject)

# set(CMAKE_CXX_STANDARD 17)
# set(CMAKE_AUTOMOC ON)
# set(CMAKE_AUTOUIC ON) 

# set(PROJECT_SOURCES 
#     main.cpp 
#     backend.cpp 
#     backend.h 
#     WindowEffects.h
# )

# qt_add_executable(ClipboardApp MACOSX_BUNDLE ${PROJECT_SOURCES})

# if(WIN32)
#     target_sources(ClipboardApp PRIVATE windoweffects_win.cpp)
#     target_link_libraries(ClipboardApp PRIVATE dwmapi)
# endif()

# if(APPLE)
#     enable_language(OBJCXX)
#     target_sources(ClipboardApp PRIVATE windoweffects_mac.mm)
#     target_link_libraries(ClipboardApp PRIVATE "-framework AppKit")
#     set_target_properties(ClipboardApp PROPERTIES
#         MACOSX_BUNDLE_BUNDLE_IDENTIFIER "com.clipboard.app"
#     )
# endif()


# qt_add_qml_module(ClipboardApp
#     URI Clipboard
#     VERSION 1.0
#     NO_PLUGIN
#     QML_FILES 
#         main.qml
#         Button.qml
#         settings.qml
# )

# target_link_libraries(ClipboardApp PRIVATE 
#     Qt6::Core 
#     Qt6::Gui 
#     Qt6::Qml 
#     Qt6::Quick  
#     Qt6::QuickControls2
# )

# cmake_minimum_required(VERSION 3.16)
# project(ClipboardApp VERSION 0.1 LANGUAGES CXX)

# set(CMAKE_CXX_STANDARD 17)
# set(CMAKE_CXX_STANDARD_REQUIRED ON)
# set(CMAKE_AUTOMOC ON)
# set(CMAKE_AUTORCC ON)
# set(CMAKE_AUTOUIC ON)

# # Найдите Qt6
# find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

# # Укажите все исходные файлы
# set(SOURCES
#     main.cpp
#     backend.cpp
#     WindowEffects.cpp  # Или windoweffects_linux.cpp
# )

# set(HEADERS
#     backend.h
#     WindowEffects.h
# )

# # Создайте исполняемый файл
# add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

# # Подключите библиотеки Qt
# target_link_libraries(${PROJECT_NAME} 
#     Qt6::Core
#     Qt6::Gui
#     Qt6::Qml
#     Qt6::Quick
# )

# # Добавьте текущую директорию в пути поиска
# target_include_directories(${PROJECT_NAME} PRIVATE 
#     ${CMAKE_CURRENT_SOURCE_DIR}
# )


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
    backend.cpp
    WindowEffects.cpp
    serv.cpp
    ip.cpp
    socket.cpp
    examplethreads.cpp
    reciver.cpp
)

set(HEADERS
    backend.h
    server.h
    WindowEffects.h
    ip.h
    examplethreads.h
    reciver.h
)

add_executable(ClipboardApp ${SOURCES} ${HEADERS})

if(WIN32)
    target_sources(ClipboardApp PRIVATE windoweffects win.cpp)
    target_link_libraries(ClipboardApp PRIVATE dwmapi)
endif()

if(APPLE)
    enable_language(OBJCXX)
    target_sources(ClipboardApp PRIVATE windoweffects mac.mm)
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
        main.qml
        settings.qml
        MyButton.qml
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

target_include_directories(ClipboardApp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})


