cmake_minimum_required(VERSION 3.21)
project(suzune-simpletune VERSION 0.6.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 Network Widgets DBus LinguistTools)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PULSE REQUIRED IMPORTED_TARGET libpulse libpulse-simple)
pkg_check_modules(PIPEWIRE REQUIRED IMPORTED_TARGET libpipewire-0.3)

qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(suzune
    src/main.cpp src/cli.cpp src/controller.cpp src/backend.cpp src/pulse.cpp src/eq.cpp src/shell.cpp src/spectrum.cpp src/streams.cpp src/autoeq.cpp)
file(GLOB ICONS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} data/icons/*.svg)
qt_add_qml_module(suzune URI Suzune QML_FILES Main.qml
    RESOURCES data/suzune.svg data/fonts/Roboto.ttf CHANGELOG.md ${ICONS})
# UI translations, built into the binary (:/i18n/suzune_<lang>.qm). The CLI stays English.
qt_add_translations(suzune TS_FILES i18n/suzune_id.ts i18n/suzune_ja.ts
    i18n/suzune_zh_Hans.ts i18n/suzune_zh_Hant.ts i18n/suzune_zh_TW.ts
    LUPDATE_OPTIONS -locations none)
include(GNUInstallDirs)
# LADSPA plugin (crossfeed, balance, soft clip), loaded by the PipeWire filter-chain. The app finds it next to
# itself (build dir) or at this path relative to its own (install, AppImage).
add_library(suzune-softclip MODULE src/ladspa_softclip.cpp)
set_target_properties(suzune-softclip PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden)
file(RELATIVE_PATH SUZUNE_PLUGIN_RELDIR "/${CMAKE_INSTALL_BINDIR}" "/${CMAKE_INSTALL_LIBDIR}/suzune")
# libpipewire lives in its own module, loaded on PipeWire only (see src/pwcontrol.h).
add_library(suzune-pipewire MODULE src/pwcontrol.cpp)
set_target_properties(suzune-pipewire PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden)
target_link_libraries(suzune-pipewire PRIVATE PkgConfig::PIPEWIRE)
add_dependencies(suzune suzune-softclip suzune-pipewire)
target_compile_definitions(suzune PRIVATE SUZUNE_VERSION="${PROJECT_VERSION}" SUZUNE_CMAKE_VERSION="${CMAKE_VERSION}"
    SUZUNE_PLUGIN_RELDIR="${SUZUNE_PLUGIN_RELDIR}")
target_link_libraries(suzune PRIVATE
    Qt6::Quick Qt6::QuickControls2 Qt6::Network Qt6::Widgets Qt6::DBus PkgConfig::PULSE)

install(TARGETS suzune)
install(TARGETS suzune-softclip suzune-pipewire LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/suzune)
install(FILES data/suzune.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/io.github.anifyuli.suzune.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES data/suzune.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES data/suzune.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
install(FILES data/icons/suzune-symbolic.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/symbolic/apps)
install(FILES completions/suzune.bash DESTINATION ${CMAKE_INSTALL_DATADIR}/bash-completion/completions RENAME suzune)
install(FILES completions/_suzune DESTINATION ${CMAKE_INSTALL_DATADIR}/zsh/site-functions)
install(FILES completions/suzune.fish DESTINATION ${CMAKE_INSTALL_DATADIR}/fish/vendor_completions.d)

enable_testing()
add_executable(eq_test tests/eq_test.cpp src/eq.cpp)
target_link_libraries(eq_test PRIVATE Qt6::Core Qt6::Network) # Network: autoeq.h
target_compile_options(eq_test PRIVATE -UNDEBUG) # the test is asserts: keep them in Release builds too
add_test(NAME eq_test COMMAND eq_test)
find_program(APPSTREAMCLI appstreamcli)
if(APPSTREAMCLI)
    add_test(NAME metainfo COMMAND ${APPSTREAMCLI} validate --no-net ${CMAKE_CURRENT_SOURCE_DIR}/data/io.github.anifyuli.suzune.metainfo.xml)
endif()
