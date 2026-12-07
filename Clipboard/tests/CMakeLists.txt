qt_add_executable(tst_bluetooth_startup
    tst_bluetooth_startup.cpp
    ../backend/ble/bluetooth_reconnect.cpp
    ../backend/ble/bluetooth_client.cpp
    ../backend/ble/bluetooth.cpp
    ../backend/ble/bluetooth_transfer.cpp
    ../backend/ble/switch.cpp
    ../backend/ble/socket.cpp
    ../backend/ble/server.h
    ../backend/input/remote_input.cpp
    ../resources.qrc
)
target_include_directories(tst_bluetooth_startup PRIVATE ../backend ../backend/ble)
target_compile_definitions(tst_bluetooth_startup PRIVATE CLIPBOARD_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_link_libraries(tst_bluetooth_startup PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Bluetooth Qt6::Network Qt6::Test
)
add_test(NAME bluetooth_startup COMMAND tst_bluetooth_startup)
set_tests_properties(bluetooth_startup PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic"
)

qt_add_executable(tst_bluetooth_transfer
    tst_bluetooth_transfer.cpp
    ../backend/backend.cpp
    ../backend/clipboard_files.cpp
    ../backend/ble/bluetooth_transfer.cpp
    ../backend/ble/bluetooth_reconnect.cpp
    ../backend/ble/bluetooth_client.cpp
    ../backend/ble/bluetooth.cpp
    ../backend/ble/switch.cpp
    ../backend/ble/socket.cpp
    ../backend/ble/server.h
    ../backend/input/remote_input.cpp
    ${INPUT_INJECTOR_SOURCES}
)
target_include_directories(tst_bluetooth_transfer PRIVATE ../backend ../backend/ble)
target_link_libraries(tst_bluetooth_transfer PRIVATE
    Qt6::Core Qt6::Gui Qt6::Quick Qt6::Bluetooth Qt6::Network Qt6::Test ${INPUT_INJECTOR_LIBS}
)
if(APPLE)
    target_sources(tst_bluetooth_transfer PRIVATE ../backend/backend.mm)
    target_link_libraries(tst_bluetooth_transfer PRIVATE "-framework AppKit")
endif()
add_test(NAME bluetooth_transfer COMMAND tst_bluetooth_transfer)
set_tests_properties(bluetooth_transfer PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

qt_add_executable(tst_remote_input
    tst_remote_input.cpp
    ../backend/input/remote_input.cpp
    ../backend/ble/bluetooth_transfer.cpp
    ../backend/ble/socket.cpp
    ../backend/ble/server.h
)
target_include_directories(tst_remote_input PRIVATE ../backend ../backend/ble)
target_link_libraries(tst_remote_input PRIVATE Qt6::Core Qt6::Network Qt6::Test)
add_test(NAME remote_input COMMAND tst_remote_input)
set_tests_properties(remote_input PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

set_target_properties(tst_bluetooth_startup tst_bluetooth_transfer tst_remote_input PROPERTIES WIN32_EXECUTABLE FALSE)

# Types into a real window: X11 only (skips without a display), e.g. "xvfb-run ctest"
if(INPUT_INJECTOR_SOURCES MATCHES "input_injector_x11")
    find_package(Qt6 REQUIRED COMPONENTS Widgets)
    qt_add_executable(tst_input_injector
        tst_input_injector.cpp
        ../backend/input/remote_input.cpp
        ${INPUT_INJECTOR_SOURCES}
    )
    target_include_directories(tst_input_injector PRIVATE ../backend)
    target_link_libraries(tst_input_injector PRIVATE Qt6::Widgets Qt6::Test ${INPUT_INJECTOR_LIBS})
    add_test(NAME input_injector COMMAND tst_input_injector)
endif()
