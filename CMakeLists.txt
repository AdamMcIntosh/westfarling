cmake_minimum_required(VERSION 3.21)
project(westfarthing LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Qml Quick QuickControls2 DBus Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB westfarthing_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM westfarthing_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(westfarthing_core STATIC ${westfarthing_sources})
target_include_directories(westfarthing_core PUBLIC src)
target_link_libraries(westfarthing_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(westfarthing_core PUBLIC -Wall -Wextra)

add_executable(westfarthing src/main.cpp src/resources.qrc)
target_link_libraries(westfarthing PRIVATE westfarthing_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(westfarthing_tests tests/westfarthing_tests.cpp src/resources.qrc)
target_link_libraries(westfarthing_tests PRIVATE westfarthing_core Qt6::Test)
find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)
add_test(NAME westfarthing_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:westfarthing_tests>)
set_tests_properties(westfarthing_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS westfarthing RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/westfarthing.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/westfarthing.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/westfarthing)

# Individual tools are discoverable; the suite entry is retained but hidden.
install(DIRECTORY share/applications/ DESTINATION ${CMAKE_INSTALL_DATADIR}/applications FILES_MATCHING PATTERN "*.desktop")
# Ship an opt-in login template without changing a user's configuration at install time.
install(FILES share/autostart/westfarthing.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/westfarthing/autostart)
# Import this optional action in Strata; installation never changes desktop defaults.
install(DIRECTORY share/strata/ DESTINATION ${CMAKE_INSTALL_DATADIR}/westfarthing/strata)
# Exercise the source bootstrap with fake managers; never install packages in CI.
add_test(NAME setup_dependencies COMMAND bash ${CMAKE_SOURCE_DIR}/tests/setup-dependencies.sh ${CMAKE_SOURCE_DIR}/bin/setup-dependencies)
# Source explicitly in interactive Bash; installing never changes shell startup files.
install(FILES share/shell/fox.bash DESTINATION ${CMAKE_INSTALL_DATADIR}/westfarthing/shell)
add_test(NAME command_helper COMMAND bash ${CMAKE_SOURCE_DIR}/tests/command-helper.sh $<TARGET_FILE:westfarthing> ${CMAKE_SOURCE_DIR}/share/shell/fox.bash)
add_executable(desktopsettings_tests tests/desktopsettings_tests.cpp src/resources.qrc)
target_link_libraries(desktopsettings_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME desktopsettings_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:desktopsettings_tests>)
set_tests_properties(desktopsettings_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")

# System packages must not write root's desktop. GUI startup handles each user;
# a direct ~/.local installation can set up the installing user's dock now.
install(DIRECTORY share/plugins/ DESTINATION ${CMAKE_INSTALL_DATADIR}/westfarthing/plugins)
install(PROGRAMS bin/setup-desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/westfarthing)
install(CODE [[
  if("$ENV{DESTDIR}" STREQUAL "" AND CMAKE_INSTALL_PREFIX STREQUAL "$ENV{HOME}/.local")
    execute_process(COMMAND "${CMAKE_INSTALL_PREFIX}/share/westfarthing/setup-desktop"
      RESULT_VARIABLE desktop_setup_result)
    if(NOT desktop_setup_result EQUAL 0)
      message(WARNING "Firefly dock setup will be retried when Westfarthing starts")
    endif()
  endif()
]])
add_test(NAME setup_desktop COMMAND bash ${CMAKE_SOURCE_DIR}/tests/setup-desktop.sh ${CMAKE_SOURCE_DIR}/bin/setup-desktop)
add_executable(environmentprofiles_tests tests/environmentprofiles_tests.cpp src/resources.qrc)
target_link_libraries(environmentprofiles_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME environmentprofiles_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:environmentprofiles_tests>)
set_tests_properties(environmentprofiles_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
# A small fixed-target helper; it never accepts arbitrary privileged file paths.
add_executable(westfarthing-hosts-save helpers/hosts-save.cpp src/hostsfile.cpp)
target_include_directories(westfarthing-hosts-save PRIVATE src)
target_link_libraries(westfarthing-hosts-save PRIVATE Qt6::Core)
target_compile_options(westfarthing-hosts-save PRIVATE -Wall -Wextra)
install(TARGETS westfarthing-hosts-save RUNTIME DESTINATION libexec)
add_executable(hosts_tests tests/hosts_tests.cpp src/resources.qrc)
target_link_libraries(hosts_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME hosts_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:hosts_tests>)
set_tests_properties(hosts_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
add_executable(themescheduler_tests tests/themescheduler_tests.cpp src/resources.qrc)
target_link_libraries(themescheduler_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME themescheduler_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:themescheduler_tests>)
set_tests_properties(themescheduler_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
add_executable(registry_tests tests/registry_tests.cpp src/resources.qrc)
target_link_libraries(registry_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME registry_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:registry_tests>)
set_tests_properties(registry_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
add_executable(monitorprofiles_tests tests/monitorprofiles_tests.cpp src/resources.qrc)
target_link_libraries(monitorprofiles_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME monitorprofiles_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:monitorprofiles_tests>)
set_tests_properties(monitorprofiles_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
add_executable(workspaceprofiles_tests tests/workspaceprofiles_tests.cpp src/resources.qrc)
target_link_libraries(workspaceprofiles_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME workspaceprofiles_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:workspaceprofiles_tests>)
set_tests_properties(workspaceprofiles_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
add_executable(windowlayouts_tests tests/windowlayouts_tests.cpp src/resources.qrc)
target_link_libraries(windowlayouts_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME windowlayouts_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:windowlayouts_tests>)
set_tests_properties(windowlayouts_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
add_executable(windowswitcher_tests tests/windowswitcher_tests.cpp src/resources.qrc)
target_link_libraries(windowswitcher_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME windowswitcher_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:windowswitcher_tests>)
set_tests_properties(windowswitcher_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
add_executable(windowpinning_tests tests/windowpinning_tests.cpp src/resources.qrc)
target_link_libraries(windowpinning_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME windowpinning_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:windowpinning_tests>)
set_tests_properties(windowpinning_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
add_executable(keyboardmanager_tests tests/keyboardmanager_tests.cpp src/resources.qrc)
target_link_libraries(keyboardmanager_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME keyboardmanager_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:keyboardmanager_tests>)
set_tests_properties(keyboardmanager_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
add_executable(accentpicker_tests tests/accentpicker_tests.cpp src/resources.qrc)
target_link_libraries(accentpicker_tests PRIVATE westfarthing_core Qt6::Test)
add_test(NAME accentpicker_tests COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:accentpicker_tests>)
set_tests_properties(accentpicker_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
