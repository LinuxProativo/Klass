cmake_minimum_required(VERSION 3.27)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build." FORCE)
endif ()

if ("${CMAKE_BUILD_TYPE}" MATCHES "Debug")
    set(DEBUG "#define DEBUG")
    string(TIMESTAMP VERSION "%Y.%m.%d")
else ()
    if ("${CMAKE_BUILD_TYPE}" MATCHES "Release")
        set(CMAKE_INSTALL_PREFIX /usr)
    endif ()
    set(DEBUG "//#define DEBUG")
    file(READ "${CMAKE_SOURCE_DIR}/src/Version.hpp" VERSION_FILE_CONTENT)
    string(REGEX MATCH "define VERSION \"([^\"]+)" VERSION_MATCH "${VERSION_FILE_CONTENT}")
    set(VERSION ${CMAKE_MATCH_1})
endif ()

set(PRG_NAME Klass)
project(${PRG_NAME} LANGUAGES CXX VERSION ${VERSION})

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_OPTIMIZE_DEPENDENCIES TRUE)

configure_file("${CMAKE_SOURCE_DIR}/src/Version.hpp.in" "${CMAKE_SOURCE_DIR}/src/Version.hpp" @ONLY)

find_package(Qt6 REQUIRED COMPONENTS
        Concurrent
        Core
        Gui
        Network
        Svg
        Widgets
        LinguistTools
)

set(TS_FILES lang/klass_pt_BR.ts)

set_source_files_properties(${TS_FILES} PROPERTIES
        OUTPUT_LOCATION "${CMAKE_SOURCE_DIR}/lang"
)

qt6_add_translation(QM_FILES ${TS_FILES})

find_package(ZLIB REQUIRED)
find_package(LibArchive REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBNOTIFY REQUIRED libnotify)
pkg_check_modules(GPGME REQUIRED gpgme)

include_directories(
        src
        src/ConfigManager
        src/Controllers
        src/CustomWidgets
        src/Delegates
        src/Helper
        src/Icons
        src/InstallPackage
        src/Models
        src/PackageUtils
        src/RepositoryTab
        src/Style
        src/UI
        src/UI/MirrorManager
        src/UI/NewConfigDialog
        src/UI/RulesDialog
        src/UI/Terminal
        src/Utils
)

file(GLOB_RECURSE SRC_FILES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/src/*.cpp"
        "${CMAKE_SOURCE_DIR}/src/*.hpp"
)

add_executable(${PRG_NAME} ${SRC_FILES})

set_target_properties(${PRG_NAME} PROPERTIES
        OUTPUT_NAME "klass"
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
)

target_compile_options(${PRG_NAME} PRIVATE
        -pipe
        $<$<NOT:$<CONFIG:Debug>>:-O2 -ffunction-sections -fdata-sections -fno-plt>
)

target_compile_definitions(${PRG_NAME} PRIVATE
        $<$<NOT:$<CONFIG:Debug>>:QT_NO_DEBUG_OUTPUT>
)

target_link_options(${PRG_NAME} PRIVATE
        $<$<NOT:$<CONFIG:Debug>>:-Wl,-s,--gc-sections,-O1,--as-needed>
)

include(CheckIPOSupported)
check_ipo_supported(RESULT supported OUTPUT error)

if (supported)
    message(STATUS "IPO / LTO enabled (non-Debug)")
    set_target_properties(${PRG_NAME} PROPERTIES
            INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE
            INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO TRUE
            INTERPROCEDURAL_OPTIMIZATION_MINSIZEREL TRUE
    )
else ()
    message(STATUS "IPO / LTO not supported: <${error}>")
endif ()

target_link_libraries(${PRG_NAME} PRIVATE
        Qt6::Concurrent
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Svg
        Qt6::Widgets
        ZLIB::ZLIB
        LibArchive::LibArchive
        util
        ${LIBNOTIFY_LIBRARIES}
        ${GPGME_LIBRARIES}
)

target_include_directories(${PRG_NAME} SYSTEM PRIVATE
        ${LIBNOTIFY_INCLUDE_DIRS}
        ${GPGME_INCLUDE_DIRS}
)

add_custom_target(lang DEPENDS ${QM_FILES})
add_dependencies(${PRG_NAME} lang)

set(SHARE_DIR "share/klass")
install(TARGETS ${PRG_NAME} RUNTIME DESTINATION bin)
install(FILES ${QM_FILES} DESTINATION "${SHARE_DIR}/lang")
install(DIRECTORY "${CMAKE_SOURCE_DIR}/mirrors" DESTINATION "${SHARE_DIR}")
install(FILES "${CMAKE_SOURCE_DIR}/klass.svg" DESTINATION "${SHARE_DIR}")
install(FILES "${CMAKE_SOURCE_DIR}/klass.svg" DESTINATION "share/pixmaps")
install(FILES "${CMAKE_SOURCE_DIR}/appdata/klass.desktop" DESTINATION "share/applications")
install(FILES "${CMAKE_SOURCE_DIR}/appdata/klass-installer.desktop" DESTINATION "share/applications")
install(FILES "${CMAKE_SOURCE_DIR}/appdata/application-x-slackware.svg" DESTINATION "share/icons/hicolor/scalable/mimetypes")
install(FILES "${CMAKE_SOURCE_DIR}/appdata/x-slackware-package.xml" DESTINATION "share/mime/packages")

install(DIRECTORY "${CMAKE_SOURCE_DIR}/icons"
        DESTINATION "${SHARE_DIR}"
        FILES_MATCHING PATTERN "*.svg" PATTERN "*.png"
)
