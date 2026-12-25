cmake_minimum_required(VERSION 3.21)
project(suzune-simpletune VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 Network Widgets)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PULSE REQUIRED IMPORTED_TARGET libpulse-simple)

qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(suzune
    src/main.cpp src/cli.cpp src/controller.cpp src/backend.cpp src/eq.cpp src/shell.cpp src/spectrum.cpp src/streams.cpp)
file(GLOB ICONS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} data/icons/*.svg)
qt_add_qml_module(suzune URI Suzune QML_FILES Main.qml
    RESOURCES data/suzune.svg data/fonts/Roboto.ttf ${ICONS})
target_compile_definitions(suzune PRIVATE SUZUNE_VERSION="${PROJECT_VERSION}" SUZUNE_CMAKE_VERSION="${CMAKE_VERSION}")
target_link_libraries(suzune PRIVATE
    Qt6::Quick Qt6::QuickControls2 Qt6::Network Qt6::Widgets PkgConfig::PULSE)

include(GNUInstallDirs)
install(TARGETS suzune)
install(FILES data/suzune.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/suzune.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES data/icons/suzune-symbolic.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/symbolic/apps)
install(FILES completions/suzune.bash DESTINATION ${CMAKE_INSTALL_DATADIR}/bash-completion/completions RENAME suzune)
install(FILES completions/_suzune DESTINATION ${CMAKE_INSTALL_DATADIR}/zsh/site-functions)
install(FILES completions/suzune.fish DESTINATION ${CMAKE_INSTALL_DATADIR}/fish/vendor_completions.d)

enable_testing()
add_executable(eq_test tests/eq_test.cpp src/eq.cpp)
target_link_libraries(eq_test PRIVATE Qt6::Core)
target_compile_options(eq_test PRIVATE -UNDEBUG) # the test is asserts: keep them in Release builds too
add_test(NAME eq_test COMMAND eq_test)
