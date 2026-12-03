cmake_minimum_required(VERSION 3.22)

# ----------------------------------------------------------------------------
#  VOXSHIMMER - Ethereal Vocal Designer
#  "Turn a human voice into an infinite atmosphere."
#  VST3 / AU / Standalone  ·  JUCE + C++20
# ----------------------------------------------------------------------------

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
endif()

project(VOXSHIMMER VERSION 1.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(MSVC)
    # Static runtime: the plug-in has no dependency on the VC++ redistributable.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(VOX_BUILD_TESTS      "Build the headless DSP/preset test runner and the UI snapshot tool" ON)
option(VOX_ENABLE_LTO       "Link-time optimisation for release builds"                          OFF)
option(VOX_COPY_PLUGIN      "Copy built plug-ins into the user's plug-in folders after building" OFF)
option(VOX_BUILD_HOST_CHECK "Build the host-side validator that loads the built VST3 like a DAW would" OFF)

# The VBEATS website. When a window of the plug-in opens, it asks <site>/api/plugins/voxshimmer/latest
# which version is the newest (Source/Update), and its Update button opens <site>/plugins/voxshimmer.
set(VOX_SITE_URL "https://beat-website-q7eq.vercel.app" CACHE STRING "The VBEATS website, asked for updates")

set(VOX_JUCE_TAG  "9.0.5" CACHE STRING "JUCE git tag to fetch")
set(VOX_JUCE_PATH ""      CACHE PATH   "Use a local JUCE checkout instead of fetching one")

# ---------------------------------------------------------------- JUCE ------
if(VOX_JUCE_PATH)
    add_subdirectory("${VOX_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${VOX_JUCE_TAG}
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# -------------------------------------------------------------- plugin ------
set(VOX_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND VOX_FORMATS AU)
endif()

juce_add_plugin(VOXSHIMMER
    PRODUCT_NAME                "VOXSHIMMER"
    COMPANY_NAME                "VBEATS"
    BUNDLE_ID                   "com.vbeats.voxshimmer"
    PLUGIN_MANUFACTURER_CODE    Vbts
    PLUGIN_CODE                 Vxsh
    FORMATS                     ${VOX_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     ${VOX_COPY_PLUGIN}
    VST3_CATEGORIES             Fx Reverb
    AU_MAIN_TYPE                kAudioUnitType_Effect
    DESCRIPTION                 "VOXSHIMMER - ethereal vocal designer"
    NEEDS_WEB_BROWSER           FALSE
    NEEDS_CURL                  FALSE)

# Fonts, and the interface art rendered in Blender (see Assets/Blender).
file(GLOB VOX_UI_ASSETS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Assets/UI/*.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Assets/UI/*.jpg")

juce_add_binary_data(VOX_Assets
    HEADER_NAME VoxAssets.h
    NAMESPACE   VoxAssets
    SOURCES
        Assets/Fonts/Geist-Medium.ttf
        Assets/Fonts/Geist-SemiBold.ttf
        Assets/Fonts/Geist-Bold.ttf
        Assets/Fonts/Geist-ExtraBold.ttf
        Assets/Fonts/GeistMono-Medium.ttf
        ${VOX_UI_ASSETS})

file(GLOB_RECURSE VOX_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h")

target_sources(VOXSHIMMER PRIVATE ${VOX_SOURCES})

# The DSP code tests floats against exact zero on purpose and uses 'default:' in switches
# over enums; silence just those diagnostics for our own sources.
set(VOX_OWN_OPTIONS "-Wno-switch-enum;-Wno-float-equal")

# GCC may contract a*b+c into one operation where the others do not. That makes results
# differ from system to system for no gain here, and GCC 15 turned one loop of the
# spectral engines into wrong code on that path. Our own sources are compiled without it.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    list(APPEND VOX_OWN_OPTIONS "-ffp-contract=off")
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${VOX_SOURCES} PROPERTIES COMPILE_OPTIONS "${VOX_OWN_OPTIONS}")
endif()

target_include_directories(VOXSHIMMER PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/Source")

target_compile_definitions(VOXSHIMMER PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    # MIDI learn works where controllers reach the plug-in as MIDI (standalone, AU hosts).
    # In VST3 this would cost two thousand extra host parameters, and every VST3 host links
    # its own controllers to plug-in parameters anyway.
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
    VOX_VERSION_STRING="${PROJECT_VERSION}"
    VOX_SITE_URL="${VOX_SITE_URL}")

target_link_libraries(VOXSHIMMER
    PRIVATE
        VOX_Assets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(VOX_ENABLE_LTO)
    target_link_libraries(VOXSHIMMER PUBLIC juce::juce_recommended_lto_flags)
endif()

# --------------------------------------------------------------- tests ------
# The tools link against the plug-in's shared-code library, so JUCE is only compiled once.
if(VOX_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Tests/VoxTests.cpp")
    function(vox_add_tool name source)
        add_executable(${name} "${source}")
        target_link_libraries(${name} PRIVATE VOXSHIMMER)
        target_include_directories(${name} PRIVATE
            $<TARGET_PROPERTY:VOXSHIMMER,INCLUDE_DIRECTORIES>
            "${CMAKE_CURRENT_SOURCE_DIR}/Tests")
        target_compile_definitions(${name} PRIVATE $<TARGET_PROPERTY:VOXSHIMMER,COMPILE_DEFINITIONS>)
        # (the tools compile the engines' headers too: the same options as the plug-in's own files)
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            set_source_files_properties("${source}" PROPERTIES COMPILE_OPTIONS "${VOX_OWN_OPTIONS}")
        endif()
    endfunction()

    vox_add_tool(VOX_Tests "Tests/VoxTests.cpp")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Tests/UiSnapshot.cpp")
        vox_add_tool(VOX_UiSnapshot "Tests/UiSnapshot.cpp")
    endif()

    enable_testing()
    add_test(NAME VOX_Tests COMMAND VOX_Tests)
    # (it leaps every parameter and steps through every preset: minutes on a studio computer,
    #  more on a small build machine - ctest would stop it after 25)
    set_tests_properties(VOX_Tests PROPERTIES TIMEOUT 5400)
endif()

# ---------------------------------------------------- host-side validator ------
# A tiny VST3 host built on JUCE's own hosting code. It needs JUCE compiled with plug-in
# hosting enabled, so it is a separate target with its own copy of the modules.
if(VOX_BUILD_HOST_CHECK AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Tests/HostCheck.cpp")
    juce_add_console_app(VOX_HostCheck PRODUCT_NAME "VOX_HostCheck")
    target_sources(VOX_HostCheck PRIVATE Tests/HostCheck.cpp)
    target_compile_definitions(VOX_HostCheck PRIVATE
        JUCE_PLUGINHOST_VST3=1
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(VOX_HostCheck
        PRIVATE juce::juce_audio_utils
        PUBLIC  juce::juce_recommended_config_flags)
    add_dependencies(VOX_HostCheck VOXSHIMMER_VST3)

    if(VOX_BUILD_TESTS)
        # JUCE stores the artefact path as a generator expression, so it has to be
        # evaluated a second time before it is a path.
        set(VOX_VST3_ARTEFACT "$<GENEX_EVAL:$<TARGET_PROPERTY:VOXSHIMMER_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")

        if(UNIX AND NOT APPLE)
            find_program(VOX_XVFB_RUN xvfb-run)
        endif()

        if(VOX_XVFB_RUN)
            add_test(NAME VOX_HostCheck
                     COMMAND "${VOX_XVFB_RUN}" -a $<TARGET_FILE:VOX_HostCheck> "${VOX_VST3_ARTEFACT}")
        else()
            add_test(NAME VOX_HostCheck COMMAND VOX_HostCheck "${VOX_VST3_ARTEFACT}")
        endif()
    endif()
endif()
