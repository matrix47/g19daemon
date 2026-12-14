cmake_minimum_required(VERSION 3.24)

project(g19daemon)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX /usr CACHE PATH "Install prefix" FORCE)
endif()

include(FetchContent)

set(CPACK_RPM_PACKAGE_SUMMARY "G19daemon provides multiple virtual screens for the LCD on the Logitech G19 Keyboard")
set(CPACK_RPM_PACKAGE_NAME "g19deamon")
set(CPACK_RPM_PACKAGE_DESCRIPTION "G19daemon provides multiple virtual screens for the LCD on the Logitech G19 Keyboard")
set(CPACK_PACKAGE_VERSION_MAJOR 0)
set(CPACK_PACKAGE_VERSION_MINOR 6)
set(CPACK_PACKAGE_VERSION_PATCH 1)
include(CPack)

#set(VERSION_MAJOR 0 CACHE STRING "Major version" FORCE)
#set(VERSION_MINOR 1 CACHE STRING "Minor version" FORCE)
#set(VERSION_REVISION 2 CACHE STRING "Revison" FORCE)

set(PLUGINS_DIR lib/g19daemon/plugins CACHE PATH "Path to installed plugins")
set(THEMES_DIR lib/g19daemon/themes CACHE PATH "Path to installed themes")

# Forbid in-tree building
if (${CMAKE_SOURCE_DIR} MATCHES ${CMAKE_BINARY_DIR})
    message(STATUS "Please do an out-of-tree build:")
    message(STATUS "rm -f CMakeCache.txt && mkdir build && cd build; cmake .. && make")
    message(FATAL_ERROR "In-tree-build detected!")
endif (${CMAKE_SOURCE_DIR} MATCHES ${CMAKE_BINARY_DIR})

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_CURRENT_SOURCE_DIR}/CMakeModules/")

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets DBus)
qt_standard_project_setup()

find_package(libusb-1.0 REQUIRED)
find_package(PulseAudio REQUIRED)

include_directories(${Qt6Core_INCLUDE_DIRS} ${Qt6Gui_INCLUDE_DIRS} ${Qt6Widgets_INCLUDE_DIRS} ${LIBUSB_1_INCLUDE_DIRS})

# Find includes in corresponding build directories
set(CMAKE_INCLUDE_CURRENT_DIR ON)
# Instruct CMake to run moc automatically when needed.
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)

set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -Wall -ggdb")

configure_file(src/config.h.in config.h)

set(g19daemon_SRC
        src/main.cpp
        src/g19daemon.cpp
        src/g19device.cpp
        src/gscreen.cpp
)

qt_add_resources(g19daemon_QRC src/g19daemon.qrc)

# If using Qt6, override DEFAULT_MAJOR_VERSION
set(QT_DEFAULT_MAJOR_VERSION 6 CACHE STRING "Qt version to use, defaults to 6")

add_executable(g19daemon ${g19daemon_SRC} ${g19daemon_QRC})
target_compile_options(g19daemon PRIVATE $<$<NOT:$<CONFIG:Debug>>:-O2>)
target_link_libraries(g19daemon ${Qt6Core_LIBRARIES} ${Qt6Gui_LIBRARIES} ${Qt6Widgets_LIBRARIES} ${LIBUSB_1_LIBRARIES} ${PULSEAUDIO_LIBRARY} ${PULSEAUDIO_MAINLOOP_LIBRARY})

install(TARGETS g19daemon RUNTIME DESTINATION bin)
install(PROGRAMS src/g19daemon.desktop DESTINATION share/applications)
install(FILES helper/80-hid-g19.rules DESTINATION /etc/udev/rules.d)
install(FILES src/images/g19daemon.png DESTINATION /usr/share/icons)

# Plugin SDK: lets plugins be built out of tree with
#   find_package(G19Daemon REQUIRED)
#   target_link_libraries(myplugin PRIVATE G19Daemon::sdk)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(G19DAEMON_SDK_VERSION
    "${CPACK_PACKAGE_VERSION_MAJOR}.${CPACK_PACKAGE_VERSION_MINOR}.${CPACK_PACKAGE_VERSION_PATCH}")
set(G19DAEMON_SDK_HEADERS
    src/gscreen.hpp
    src/plugininterface.hpp
    src/g19keys.hpp
)
set(G19DAEMON_CMAKE_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/G19Daemon)

add_library(g19daemon_sdk STATIC src/gscreen.cpp ${G19DAEMON_SDK_HEADERS})
add_library(G19Daemon::sdk ALIAS g19daemon_sdk)
set_target_properties(g19daemon_sdk PROPERTIES
    OUTPUT_NAME g19daemon-sdk
    EXPORT_NAME sdk
    POSITION_INDEPENDENT_CODE ON
)
target_compile_options(g19daemon_sdk PRIVATE $<$<NOT:$<CONFIG:Debug>>:-O2>)
# The archive is installed, and packagers strip it: with distro LTO flags
# (makepkg's -flto=auto) its objects would hold only LTO bytecode, which strip
# removes, leaving an empty library. Plain objects survive stripping.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(g19daemon_sdk PRIVATE -fno-lto)
endif()
# Plugins linking the SDK must resolve everything at link time, so a missing
# symbol fails their build instead of g19daemon's plugin loader.
target_link_options(g19daemon_sdk INTERFACE "LINKER:--no-undefined")
target_include_directories(g19daemon_sdk PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/g19daemon>
)
target_link_libraries(g19daemon_sdk PUBLIC Qt6::Core Qt6::Gui)

install(TARGETS g19daemon_sdk EXPORT G19DaemonTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES ${G19DAEMON_SDK_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/g19daemon)
install(EXPORT G19DaemonTargets
    NAMESPACE G19Daemon::
    DESTINATION ${G19DAEMON_CMAKE_DIR})
configure_package_config_file(cmake/G19DaemonConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/G19DaemonConfig.cmake
    INSTALL_DESTINATION ${G19DAEMON_CMAKE_DIR})
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/G19DaemonConfigVersion.cmake
    VERSION ${G19DAEMON_SDK_VERSION}
    COMPATIBILITY SameMinorVersion)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/G19DaemonConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/G19DaemonConfigVersion.cmake
    DESTINATION ${G19DAEMON_CMAKE_DIR})

#add_subdirectory(src/plugins/helloworld)
add_subdirectory(src/plugins/keybacklight)
add_subdirectory(src/plugins/backlight)
add_subdirectory(src/plugins/pavolume)
add_subdirectory(src/plugins/mpris)
add_subdirectory(src/plugins/clock)
add_subdirectory(src/plugins/hardwaremonitor)

