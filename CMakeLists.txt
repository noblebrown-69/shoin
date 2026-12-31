cmake_minimum_required(VERSION 3.16)

project(Shoin VERSION 2.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

option(SHOIN_USE_KATSUJI "Use Katsuji native Qt editor backend instead of QtWebEngine" ON)
set(KATSUJI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../Katsuji" CACHE PATH "Path to Katsuji source tree")

if(NOT SHOIN_USE_KATSUJI AND NOT WIN32 AND DEFINED ENV{HOME})
    list(PREPEND CMAKE_PREFIX_PATH
        "$ENV{HOME}/.local/opt/qt6-webengine/usr"
        "$ENV{HOME}/.local/opt/qt6-webengine/usr/lib/x86_64-linux-gnu")
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Widgets PrintSupport)

if(SHOIN_USE_KATSUJI)
    set(KATSUJI_BUILD_APP OFF CACHE BOOL "" FORCE)
    add_subdirectory("${KATSUJI_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/katsuji_build" EXCLUDE_FROM_ALL)
else()
    find_package(Qt6WebEngineWidgets QUIET)
    if(NOT Qt6WebEngineWidgets_FOUND)
        find_package(Qt6 REQUIRED COMPONENTS WebEngineWidgets)
    endif()
endif()

find_path(HUNSPELL_INCLUDE_DIR hunspell/hunspell.h)
find_library(HUNSPELL_LIBRARY NAMES hunspell-1.7 libhunspell hunspell)

include_directories(${HUNSPELL_INCLUDE_DIR})

qt_standard_project_setup()

if(SHOIN_USE_KATSUJI)
    set(SHOIN_EDITOR_SRC KatsujiMonasteryEditor.cpp)
else()
    set(SHOIN_EDITOR_SRC MonasteryEditor.cpp)
endif()

qt_add_executable(Shoin
    main.cpp
    ShoinFrame.cpp
    MonasteryEditor.h
    ${SHOIN_EDITOR_SRC}
    Theme.cpp
    DocumentIo.cpp
)

target_sources(Shoin PRIVATE resources.qrc)
if(WIN32)
    target_sources(Shoin PRIVATE Shoin.rc)
endif()
target_compile_definitions(Shoin PRIVATE SHOIN_VERSION="${PROJECT_VERSION}")
if(SHOIN_USE_KATSUJI)
    target_compile_definitions(Shoin PRIVATE SHOIN_USE_KATSUJI=1)
endif()

if(WIN32)
    find_path(MINIZIP_INCLUDE_DIR minizip/zip.h REQUIRED)
    find_library(MINIZIP_LIBRARY NAMES minizip libminizip REQUIRED)
    find_library(ZLIB_LIBRARY NAMES zlib z libz zlib1 REQUIRED)
    target_include_directories(Shoin PRIVATE ${MINIZIP_INCLUDE_DIR})
    target_compile_definitions(Shoin PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    find_library(MINIZIP_LIBRARY minizip HINTS "$ENV{HOME}/.local/opt/qt6-webengine/usr/lib/x86_64-linux-gnu")
    find_library(ZLIB_LIBRARY z)
    link_directories("$ENV{HOME}/.local/opt/qt6-webengine/usr/lib/x86_64-linux-gnu")
    target_include_directories(Shoin PRIVATE "$ENV{HOME}/.local/opt/qt6-webengine/usr/include")
endif()

if(SHOIN_USE_KATSUJI)
    target_link_libraries(Shoin PRIVATE katsuji_core Qt6::Core Qt6::Widgets Qt6::PrintSupport ${HUNSPELL_LIBRARY} ${MINIZIP_LIBRARY} ${ZLIB_LIBRARY})
else()
    target_link_libraries(Shoin PRIVATE Qt6::Core Qt6::Widgets Qt6::PrintSupport Qt6::WebEngineWidgets ${HUNSPELL_LIBRARY} ${MINIZIP_LIBRARY} ${ZLIB_LIBRARY})
    if(NOT WIN32)
        target_link_options(Shoin PRIVATE
            "-Wl,-rpath-link,$ENV{HOME}/.local/opt/qt6-webengine/usr/lib/x86_64-linux-gnu"
            "-Wl,-rpath,$ENV{HOME}/.local/opt/qt6-webengine/usr/lib/x86_64-linux-gnu")
    endif()
endif()

set_target_properties(Shoin PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)
