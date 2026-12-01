cmake_minimum_required(VERSION 3.20)
project(NexusPCControlLinux VERSION 0.7.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(Qt6 COMPONENTS Widgets QUIET)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBCURL REQUIRED libcurl)
# Secret Service is required for secure token storage at runtime. Keep a
# build-time stub so source audits and non-secret local commands still build
# in minimal CI containers; the installer requires libsecret development files.
pkg_check_modules(LIBSECRET QUIET IMPORTED_TARGET libsecret-1)
option(NEXUS_REQUIRE_LIBSECRET "Fail configuration if Secret Service support is unavailable" OFF)
if(NEXUS_REQUIRE_LIBSECRET AND NOT LIBSECRET_FOUND)
    message(FATAL_ERROR "NEXUS_REQUIRE_LIBSECRET=ON, but libsecret-1 development files were not found")
endif()
# Prefer the distro's shared libcurl when available. Some developer environments
# expose a custom static libcurl.pc under /usr/local with extra transitive deps.
find_library(NEXUS_SHARED_CURL NAMES curl
    PATHS
        "/usr/lib/${CMAKE_LIBRARY_ARCHITECTURE}"
        "/lib/${CMAKE_LIBRARY_ARCHITECTURE}"
        /usr/lib64
        /lib64
    NO_DEFAULT_PATH
)

add_executable(nexus-pc-control
    src/main.cpp
    src/config.cpp
    src/secret_store.cpp
    src/system_info.cpp
    src/telegram.cpp
    src/json.cpp
)

target_include_directories(nexus-pc-control PRIVATE src)
if(NEXUS_SHARED_CURL)
    target_include_directories(nexus-pc-control PRIVATE ${LIBCURL_INCLUDE_DIRS})
    target_link_libraries(nexus-pc-control PRIVATE ${NEXUS_SHARED_CURL} Threads::Threads)
else()
    pkg_check_modules(LIBCURL_LINK REQUIRED IMPORTED_TARGET libcurl)
    target_link_libraries(nexus-pc-control PRIVATE PkgConfig::LIBCURL_LINK Threads::Threads)
endif()
target_compile_definitions(nexus-pc-control PRIVATE
    NEXUS_VERSION="${PROJECT_VERSION}"
    _FILE_OFFSET_BITS=64
)
if(LIBSECRET_FOUND)
    target_link_libraries(nexus-pc-control PRIVATE PkgConfig::LIBSECRET)
    target_compile_definitions(nexus-pc-control PRIVATE NEXUS_HAVE_LIBSECRET=1)
    message(STATUS "Secret Service support enabled (libsecret ${LIBSECRET_VERSION})")
else()
    message(WARNING "libsecret-1 development files not found: binary will refuse token storage; install libsecret-1-dev/libsecret and rebuild")
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(nexus-pc-control PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow
        -Wformat=2 -Wnull-dereference
    )
endif()

include(GNUInstallDirs)
include(CTest)
if(BUILD_TESTING)
    add_executable(nexuspc-json-tests
        tests/json_roundtrip.cpp
        src/json.cpp
    )
    target_include_directories(nexuspc-json-tests PRIVATE src)
    target_compile_options(nexuspc-json-tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME json-roundtrip COMMAND nexuspc-json-tests)

    add_executable(nexuspc-system-info-tests
        tests/system_info_tests.cpp
        src/system_info.cpp
    )
    target_include_directories(nexuspc-system-info-tests PRIVATE src)
    target_compile_options(nexuspc-system-info-tests PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(nexuspc-system-info-tests PRIVATE Threads::Threads)
    add_test(NAME system-info-snapshot COMMAND nexuspc-system-info-tests)
endif()

if(Qt6Widgets_FOUND)
    add_executable(nexus-pc-control-gui src/gui_main.cpp src/config.cpp src/secret_store.cpp src/json.cpp src/system_info.cpp)
    target_include_directories(nexus-pc-control-gui PRIVATE src)
    target_link_libraries(nexus-pc-control-gui PRIVATE Qt6::Widgets Threads::Threads)
    if(LIBSECRET_FOUND)
        target_link_libraries(nexus-pc-control-gui PRIVATE PkgConfig::LIBSECRET)
        target_compile_definitions(nexus-pc-control-gui PRIVATE NEXUS_HAVE_LIBSECRET=1)
    endif()
    target_compile_definitions(nexus-pc-control-gui PRIVATE NEXUS_VERSION="${PROJECT_VERSION}" _FILE_OFFSET_BITS=64)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(nexus-pc-control-gui PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wformat=2)
    endif()
    install(TARGETS nexus-pc-control-gui RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES ../share/applications/nexus-pc-control.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES ../share/icons/hicolor/scalable/apps/nexus-pc-control.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
else()
    message(STATUS "Qt 6 Widgets not found: GUI target disabled; CLI agent remains available")
endif()

install(TARGETS nexus-pc-control RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ../LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/nexus-pc-control)

install(FILES
    ../README.md
    ../README_RU.md
    ../CHANGELOG.md
    ../SECURITY.md
    ../PRIVACY.md
    DESTINATION ${CMAKE_INSTALL_DOCDIR}
)
