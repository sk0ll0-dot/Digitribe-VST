# SPDX-License-Identifier: AGPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
project(digitribe VERSION 1.0.0 LANGUAGES C CXX)
option(DIGITRIBE_PLUGIN "Build the VST3 plugin (downloads JUCE)" ON)

set(CMAKE_C_STANDARD 11)  # GNU extensions stay on: the firmware needs them
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)  # the core ends up in a shared library
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# The firmware relies on signed integers wrapping on overflow.
if(CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")  # clang-cl
  add_compile_options(/clang:-fwrapv)
else()
  add_compile_options(-fwrapv)
endif()

set(FW ${CMAKE_CURRENT_SOURCE_DIR}/firmware)
set(DSP_INCLUDES
  ${FW} ${FW}/dsp/src/kernel ${FW}/dsp/src/modules/monosynth)

set(CPU ${FW}/cpu)
set(CPU_INCLUDES
  ${CPU}/src/api ${CPU}/src/common ${CPU}/src/kernel ${CPU}/src/kernel/device
  ${CPU}/src/kernel/peripheral ${CPU}/src/kernel/service ${CPU}/src/user
  ${CPU}/lib ${CPU}/lib/UGUI ${CPU}/src/apps/monosynth)

add_library(dtcore STATIC
  core/dsp.c core/native_app.c core/arm_app.c core/dt.c hal/hal.c
  ${CPU}/src/apps/monosynth/gui_task.c ${CPU}/lib/UGUI/Fonts/font_6x8.c)
target_include_directories(dtcore PUBLIC core PRIVATE hal ${DSP_INCLUDES} ${CPU_INCLUDES})
if(APPLE)  # Mach-O rejects the firmware's section(".dtbank"), an ARM memory placement
  target_compile_options(dtcore PRIVATE "-Dsection(x)=")
endif()

enable_testing()
# The reference is its own program: render96.c contains a second copy of the engine.
add_executable(ref96 tests/ref96.c)
target_include_directories(ref96 PRIVATE ${DSP_INCLUDES})

add_executable(test_dsp tests/test_dsp.c)
target_include_directories(test_dsp PRIVATE ${DSP_INCLUDES})
target_link_libraries(test_dsp PRIVATE dtcore)

add_executable(test_boot tests/test_boot.c)
target_include_directories(test_boot PRIVATE hal ${CPU_INCLUDES})
target_link_libraries(test_boot PRIVATE dtcore)
if(UNIX)
  target_link_libraries(test_boot PRIVATE m)
endif()

add_executable(test_controls tests/test_controls.c)
target_include_directories(test_controls PRIVATE hal ${CPU_INCLUDES})
target_link_libraries(test_controls PRIVATE dtcore)
if(UNIX)
  target_link_libraries(test_controls PRIVATE m)
endif()

add_executable(test_sync tests/test_sync.c)
target_include_directories(test_sync PRIVATE hal ${CPU_INCLUDES})
target_link_libraries(test_sync PRIVATE dtcore)
if(UNIX)
  target_link_libraries(test_sync PRIVATE m)
endif()

add_executable(test_state tests/test_state.c)
target_include_directories(test_state PRIVATE hal ${CPU_INCLUDES})
target_link_libraries(test_state PRIVATE dtcore)
if(UNIX)
  target_link_libraries(test_state PRIVATE m)
endif()

add_executable(test_extra tests/test_extra.c)
target_include_directories(test_extra PRIVATE hal ${CPU_INCLUDES})
target_link_libraries(test_extra PRIVATE dtcore)
if(UNIX)
  target_link_libraries(test_extra PRIVATE m)
endif()

add_test(NAME test_boot COMMAND test_boot)
add_test(NAME test_sync COMMAND test_sync)
add_test(NAME test_controls COMMAND test_controls)
add_test(NAME ref_render COMMAND ref96 ref96.pcm)
add_test(NAME test_dsp COMMAND test_dsp ref96.pcm)
set_tests_properties(ref_render PROPERTIES FIXTURES_SETUP reference)
set_tests_properties(test_dsp PROPERTIES FIXTURES_REQUIRED reference)
# The second run is a DAW opening a project: a new process that loads the first
# run's file before it has rendered anything.
add_test(NAME test_state COMMAND test_state save state.dgt)
add_test(NAME test_extra COMMAND test_extra)
add_test(NAME test_state_reopen COMMAND test_state load state.dgt)
set_tests_properties(test_state PROPERTIES FIXTURES_SETUP state)
set_tests_properties(test_state_reopen PROPERTIES FIXTURES_REQUIRED state)

if(DIGITRIBE_PLUGIN)
  include(FetchContent)
  FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG e929d107f59a7d14d826236bbe66fcc4ee46fdc8)  # 8.0.18-security
  FetchContent_MakeAvailable(juce)

  set(JUCE_SETTINGS JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_VST3_CAN_REPLACE_VST2=0)

  if(CMAKE_CROSSCOMPILING)  # the manifest helper would have to run on Windows
    set(DIGITRIBE_MANIFEST FALSE)
  else()
    set(DIGITRIBE_MANIFEST TRUE)
  endif()
  juce_add_plugin(Digitribe
    PRODUCT_NAME "Digitribe"
    VST3_AUTO_MANIFEST ${DIGITRIBE_MANIFEST}
    COMPANY_NAME "Sk0ll0 Tek"
    BUNDLE_ID com.sk0ll0tek.digitribe
    PLUGIN_MANUFACTURER_CODE Sk0T
    PLUGIN_CODE Dgtb
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument Drum
    COPY_PLUGIN_AFTER_BUILD FALSE)
  set(PLUGIN_SOURCES plugin/PluginProcessor.cpp plugin/PluginEditor.cpp plugin/Panel.cpp plugin/BootMenu.cpp)
  target_sources(Digitribe PRIVATE ${PLUGIN_SOURCES})
  target_compile_definitions(Digitribe PUBLIC ${JUCE_SETTINGS})
  if(MINGW)  # JUCE names these with #pragma comment, which only MSVC-style builds read
    target_link_libraries(Digitribe PUBLIC version ws2_32 shlwapi winmm wininet oleaut32 ole32 uuid
      imm32 comdlg32 shell32 rpcrt4 advapi32 user32 gdi32 dwmapi d2d1 d3d11 dxgi dwrite dcomp uxtheme
      shcore windowscodecs dxguid sapi dbghelp comctl32)
    enable_language(RC)
    target_sources(Digitribe_VST3 PRIVATE plugin/windows.rc)
  endif()
  target_link_libraries(Digitribe
    PRIVATE dtcore juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags)

  juce_add_console_app(test_processor)
  target_sources(test_processor PRIVATE tests/test_processor.cpp ${PLUGIN_SOURCES})
  target_include_directories(test_processor PRIVATE plugin)
  target_compile_definitions(test_processor PRIVATE ${JUCE_SETTINGS})
  target_link_libraries(test_processor
    PRIVATE dtcore juce::juce_audio_processors juce::juce_recommended_config_flags)
  add_test(NAME test_processor COMMAND test_processor)

  juce_add_console_app(test_editor)
  target_sources(test_editor PRIVATE tests/test_editor.cpp ${PLUGIN_SOURCES})
  target_include_directories(test_editor PRIVATE plugin)
  target_compile_definitions(test_editor PRIVATE ${JUCE_SETTINGS})
  target_link_libraries(test_editor
    PRIVATE dtcore juce::juce_audio_processors juce::juce_recommended_config_flags)
  add_test(NAME test_editor COMMAND test_editor)
endif()
