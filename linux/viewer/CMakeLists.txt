find_package(Qt6 6.9 REQUIRED COMPONENTS GuiPrivate WebEngineWidgets Svg)

set(xml "${WAYLAND_PROTOCOLS_DIR}/unstable/keyboard-shortcuts-inhibit/keyboard-shortcuts-inhibit-unstable-v1.xml")
add_custom_command(
  OUTPUT inhibit.h inhibit.c
  COMMAND "${WAYLAND_SCANNER}" client-header "${xml}" inhibit.h
  COMMAND "${WAYLAND_SCANNER}" private-code "${xml}" inhibit.c
  DEPENDS "${xml}" VERBATIM)

add_library(viewer_core STATIC viewer.cpp shortcuts.cpp inhibit.c inhibit.h)
target_compile_features(viewer_core PUBLIC cxx_std_17)
target_compile_options(viewer_core PRIVATE -Wall -Wextra)
target_include_directories(viewer_core PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(viewer_core PUBLIC Qt6::WebEngineWidgets
                      PRIVATE Qt6::GuiPrivate PkgConfig::WAYLAND_CLIENT)

qt_add_resources(viewer_core viewer_icons PREFIX "/viewer" FILES
  icons/monitor.svg icons/keyboard.svg icons/expand.svg icons/collapse.svg icons/close.svg)

add_executable(tailremote-viewer main.cpp)
set_target_properties(tailremote-viewer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
target_link_libraries(tailremote-viewer PRIVATE viewer_core)

if(BUILD_TESTING)
  find_package(Qt6 REQUIRED COMPONENTS Test)
  add_executable(test_viewer test_viewer.cpp)
  target_link_libraries(test_viewer PRIVATE viewer_core Qt6::Test)
  add_test(NAME viewer_policy COMMAND test_viewer)
  # The interactive test needs a focused Wayland window. Run it explicitly.
endif()
