# TS Reborn, the JUCE app (Plan 4): Standalone and VST3 (and AU on the Mac, Plan 8) around ens::app::Engine.
# JUCE is fetched into the build directory (<build>/_deps), never into the source tree; configure with
# -DFETCHCONTENT_SOURCE_DIR_JUCE=<a JUCE 8.0.16-security checkout> to build without a download.
enable_language(C)  # JUCE compiles C sources; the default builds stay C++ only
include(FetchContent)
FetchContent_Declare(juce
  GIT_REPOSITORY https://github.com/juce-framework/JUCE
  GIT_TAG 8.0.16-security  # as KS-32 Reborn: the security release of 8.0.15
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(juce)

# DECISION A132: Prism (MPL-2.0, unmodified) speaks the display through the running screen reader, else a system
# voice. Built static and linked whole into the Standalone and each plugin, so a plugin is still one file
# (Windows: the screen readers' own DLLs are delay-loaded, as Prism's build sets up). Its own code is C++23
# behind a C API; ours stays C++17. -DENS_PRISM=OFF builds without speech (Speech.cpp's no-op).
option(ENS_PRISM "Speak the display through Prism (A132)" ON)
if(ENS_PRISM)
  set(BUILD_SHARED_LIBS OFF)  # a normal variable: Prism's cache default (ON) does not override it (CMP0126)
  set(PRISM_ENABLE_POWER_MANAGEMENT OFF CACHE BOOL "" FORCE)
  # Never "speak" by overwriting the user's clipboard, which Prism picks when nothing else can speak.
  set(PRISM_ENABLE_CLIPBOARD_BACKEND OFF CACHE STRING "" FORCE)
  FetchContent_Declare(prism
    GIT_REPOSITORY https://github.com/ethindp/prism
    GIT_TAG v0.18.4
    GIT_SHALLOW TRUE
    GIT_SUBMODULES "")  # its one submodule is the Godot binding, not used
  FetchContent_MakeAvailable(prism)
endif()

# DECISION A134: AU on the Mac only (Logic, GarageBand); Standalone and VST3 everywhere.
set(TSR_FORMATS Standalone VST3)
if(APPLE)
  list(APPEND TSR_FORMATS AU)
endif()

juce_add_plugin(TSReborn
  PRODUCT_NAME "TS Reborn"
  VERSION 0.1.0  # DECISION A150: this fork's own numbering; a v0.1 (or v0.1.0) tag releases it (.github/workflows)
  BUNDLE_ID com.tsreborn.tsreborn
  COMPANY_NAME "TS Reborn"
  PLUGIN_MANUFACTURER_CODE Tsre
  PLUGIN_CODE Tsrb
  FORMATS ${TSR_FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE)

# The panel's logos (A122): TsArt::ts10_logo_svg, TsArt::ensoniq_logo_svg.
juce_add_binary_data(TSReborn_Art HEADER_NAME TsArt.h NAMESPACE TsArt
  SOURCES resources/ts10_logo.svg resources/ensoniq_logo.svg)

set(TSR_SOURCES source/Processor.cpp source/PanelEditor.cpp source/AppSettings.cpp source/RomFolder.cpp
  source/MemoryFile.cpp source/SettingsPage.cpp source/DiskDrive.cpp source/CdDrive.cpp source/KeyMap.cpp source/AudioMidiSettings.cpp source/PresetExport.cpp
  source/Speech.cpp)

# Speech.cpp talks to Prism; the rest of the app sees only Speech.h.
set(TSR_SPEECH_DEFS TSR_PRISM=$<BOOL:${ENS_PRISM}>)
set(TSR_SPEECH_LIBS "")
if(ENS_PRISM)
  set(TSR_SPEECH_LIBS prism::prism)
endif()

# DECISION A140: ASIO in the Windows Standalone (as the user's HS2 Port does). Steinberg's ASIO SDK, under its GPLv3
# option (this project is AGPL-3.0), is not in the repository: TSR_ASIO_SDK_DIR points at a local copy (the folder with
# common/asio.h); when there is none, the configure downloads ASIO SDK 2.3.4 from Steinberg, pinned by its SHA-256.
# TSR_REQUIRE_ASIO=ON (tools\dist.ps1) stops the configure when ASIO cannot be enabled, so a release never loses it.
set(TSR_ASIO_DEFS "")
set(TSR_ASIO_INCLUDE "")
if(WIN32)
  option(TSR_ASIO "ASIO in the Windows Standalone (the SDK is downloaded when TSR_ASIO_SDK_DIR has none)" ON)
  option(TSR_REQUIRE_ASIO "Stop the configure when ASIO cannot be enabled" OFF)
  set(TSR_ASIO_SDK_DIR "C:/programs/asiosdk/ASIOSDK" CACHE PATH "Steinberg ASIO SDK folder (contains common/asio.h)")
  set(tsr_asio_dir "")
  if(TSR_ASIO)
    if(EXISTS "${TSR_ASIO_SDK_DIR}/common/asio.h")
      set(tsr_asio_dir "${TSR_ASIO_SDK_DIR}")
    else()
      FetchContent_Declare(asiosdk
        URL https://download.steinberg.net/sdk_downloads/ASIO-SDK_2.3.4_2025-10-15.zip
        URL_HASH SHA256=D5EBF0C20DD2C5F43771FD0C1418F4B361BF52434EE670097CFA6B3A335E2ECA
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
      FetchContent_MakeAvailable(asiosdk)  # no CMakeLists.txt in the SDK: download and unpack only
      if(EXISTS "${asiosdk_SOURCE_DIR}/common/asio.h")
        set(tsr_asio_dir "${asiosdk_SOURCE_DIR}")
      endif()
    endif()
  endif()
  if(tsr_asio_dir)
    set(TSR_ASIO_DEFS JUCE_ASIO=1)
    set(TSR_ASIO_INCLUDE "${tsr_asio_dir}/common")
    message(STATUS "TS Reborn: ASIO enabled (${tsr_asio_dir})")
  elseif(TSR_REQUIRE_ASIO)
    message(FATAL_ERROR "TS Reborn: ASIO is required (TSR_REQUIRE_ASIO) but the ASIO SDK is not available")
  else()
    message(STATUS "TS Reborn: ASIO off; the Standalone has the Windows Audio drivers only")
  endif()
endif()

# DECISION A141: Windows 7 SP1. JUCE 8, Prism and the MSVC runtime call some Windows 8 and 10 functions; YY-Thunks
# (MIT, https://github.com/Chuyu-Team/YY-Thunks, as the user's FastChat links it) stands in for them, calling the real
# function wherever Windows has it, and source/Win7Compat.cpp covers the ones it lacks. Both are objects on each
# binary's link line, ahead of the system's import libraries. tools\check_win7.ps1 checks a built binary's imports
# against Windows 7's own export lists. -DTSR_WIN7=OFF leaves them out.
set(TSR_WIN7_OBJS "")
if(WIN32 AND MSVC)
  option(TSR_WIN7 "Link YY-Thunks so the Windows builds run on Windows 7 SP1" ON)
  if(TSR_WIN7)
    FetchContent_Declare(yythunks
      URL https://github.com/Chuyu-Team/YY-Thunks/releases/download/v1.2.3/YY-Thunks-Objs.zip
      URL_HASH SHA256=4DC68EC8784E0AFED7284E4393AEC672873608161C3A5AE52FAF618875D95B81)
    FetchContent_MakeAvailable(yythunks)  # objects only: download and unpack
    set(TSR_WIN7_OBJS "${yythunks_SOURCE_DIR}/objs/x64/YY_Thunks_for_Win7.obj"
      "${CMAKE_CURRENT_SOURCE_DIR}/source/Win7Compat.cpp")
  endif()
endif()

# StandaloneApp.cpp is the Standalone's application (A120): the wrapper takes it instead of JUCE's own.
target_sources(TSReborn PRIVATE ${TSR_SOURCES} source/StandaloneApp.cpp)
target_compile_definitions(TSReborn PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 ${TSR_SPEECH_DEFS} ${TSR_ASIO_DEFS})
if(TSR_ASIO_INCLUDE)
  target_include_directories(TSReborn PRIVATE "${TSR_ASIO_INCLUDE}")
endif()
if(TSR_WIN7_OBJS)
  # On each binary, not the shared static library: an object on the link line wins over the import libraries.
  target_sources(TSReborn_Standalone PRIVATE ${TSR_WIN7_OBJS})
  target_sources(TSReborn_VST3 PRIVATE ${TSR_WIN7_OBJS})
endif()
target_link_libraries(TSReborn
  PRIVATE ens_app TSReborn_Art juce::juce_audio_utils ${TSR_SPEECH_LIBS}
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# The checks that need JUCE but no window of their own: the ROM folder, the memory file, the
# processor's memory-file guards (dummy files only), its two buses, the panel editor painted offscreen and
# the built VST3 loaded through JUCE's VST3 host (the last three need the ROMs, but for the editor's no-ROM
# case). The processor is compiled in as a plain class (no wrapper).
juce_add_console_app(TSReborn_AppTests PRODUCT_NAME "TSReborn_AppTests" VERSION 1.0.0)
target_sources(TSReborn_AppTests PRIVATE tests/app_tests.cpp ${TSR_SOURCES})
target_compile_definitions(TSReborn_AppTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1
  JucePlugin_Name="TS Reborn" JucePlugin_Build_Standalone=0 ${TSR_SPEECH_DEFS}
  TSR_ROM_DIR="${ENS_ROM_DIR}" TSR_DISK_DIR="${ENS_DISK_DIR}"
  TSR_VST3_PATH="$<GENEX_EVAL:$<TARGET_PROPERTY:TSReborn_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
add_dependencies(TSReborn_AppTests TSReborn_VST3)
if(APPLE)
  # The built AU, loaded through AudioToolbox as a Mac host does, for the .aupreset check (A144).
  target_sources(TSReborn_AppTests PRIVATE tests/au_host_mac.cpp)
  target_compile_definitions(TSReborn_AppTests PRIVATE
    TSR_AU_PATH="$<GENEX_EVAL:$<TARGET_PROPERTY:TSReborn_AU,JUCE_PLUGIN_ARTEFACT_FILE>>")
  target_link_libraries(TSReborn_AppTests PRIVATE "-framework AudioToolbox" "-framework CoreFoundation")
  add_dependencies(TSReborn_AppTests TSReborn_AU)
endif()
if(TSR_WIN7_OBJS)
  target_sources(TSReborn_AppTests PRIVATE ${TSR_WIN7_OBJS})  # checked as it ships (A141)
endif()
target_link_libraries(TSReborn_AppTests
  PRIVATE ens_app TSReborn_Art juce::juce_audio_utils ${TSR_SPEECH_LIBS}
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
add_test(NAME app_tests COMMAND TSReborn_AppTests)

# tsrpresets (A143, A144): the preset files from the command line, as Settings > Presets > Install presets.
juce_add_console_app(TSReborn_Presets PRODUCT_NAME "tsrpresets" VERSION 1.0.0)
target_sources(TSReborn_Presets PRIVATE tools/tsrpresets.cpp source/PresetExport.cpp source/RomFolder.cpp)
set_target_properties(TSReborn_Presets PROPERTIES OUTPUT_NAME tsrpresets)  # juce_add_console_app keeps the target's name
target_compile_definitions(TSReborn_Presets PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(TSReborn_Presets
  PRIVATE ens_app juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(TSR_WIN7_OBJS)
  target_sources(TSReborn_Presets PRIVATE ${TSR_WIN7_OBJS})
endif()
