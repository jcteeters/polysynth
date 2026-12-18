# The desktop app and plugin: the core wrapped in a JUCE AudioProcessor.
# Built when POLYSYNTH_JUCE is on (the windows and macos presets).

FetchContent_Declare(
  juce
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 9.0.7  # ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(juce)

set(polysynth_formats VST3 Standalone)
if(APPLE)
  list(APPEND polysynth_formats AU)
endif()

juce_add_plugin(PolySynth
  COMPANY_NAME "Jacob Teeters"
  PLUGIN_MANUFACTURER_CODE Jcte
  PLUGIN_CODE Psyn
  FORMATS ${polysynth_formats}
  PRODUCT_NAME "PolySynth"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "PolySynth listens to audio input to detect notes and chords."
  COPY_PLUGIN_AFTER_BUILD FALSE
  NEEDS_WEB_BROWSER FALSE
  NEEDS_CURL FALSE
)

target_sources(PolySynth PRIVATE
  processor/analysis_thread.cpp
  processor/parameters.cpp
  processor/synth_processor.cpp
  ui/card.cpp
  ui/chord_readout.cpp
  ui/chroma_view.cpp
  ui/editor.cpp
  ui/knob.cpp
  ui/keyboard_view.cpp
  ui/look_and_feel.cpp
  ui/note_list.cpp
  ui/patch_panel.cpp
  ui/scope_view.cpp
  ui/segmented.cpp
  ui/spectrum_view.cpp
  ui/wave_picker.cpp
)

target_include_directories(PolySynth PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(PolySynth PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(PolySynth
  PRIVATE
    polysynth_core
    juce::juce_audio_utils
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
