# Single-compile JUCE 9.0.6 static library optimization.
# Transfers INTERFACE_SOURCES from every transitive JUCE module (except
# juce_audio_plugin_client*) into toys_juce_shared and clears INTERFACE_SOURCES
# on those module targets so JUCE compiles ONCE across all 23 VST3/AU/CLAP plugins!

function(toys_transfer_juce_module_sources mod_target visited_var)
    set(real_mod "${mod_target}")
    if(NOT TARGET "${real_mod}")
        return()
    endif()

    get_target_property(_alias "${real_mod}" ALIASED_TARGET)
    if(_alias)
        set(real_mod "${_alias}")
    endif()

    set(visited "${${visited_var}}")
    if(real_mod IN_LIST visited)
        return()
    endif()
    list(APPEND visited "${real_mod}")
    set(${visited_var} "${visited}" PARENT_SCOPE)

    # Never touch juce_audio_plugin_client or its format wrapper targets
    if(real_mod MATCHES "^juce_audio_plugin_client")
        return()
    endif()

    get_target_property(_srcs "${real_mod}" INTERFACE_SOURCES)
    if(_srcs)
        target_sources(toys_juce_shared PRIVATE ${_srcs})
        set_target_properties("${real_mod}" PROPERTIES INTERFACE_SOURCES "")
    endif()

    get_target_property(_links "${real_mod}" INTERFACE_LINK_LIBRARIES)
    if(_links)
        foreach(lnk IN LISTS _links)
            # Strip simple alias prefix check when matching JUCE module names
            if(lnk MATCHES "^(juce::)?juce_" AND NOT lnk MATCHES "recommended_" AND NOT lnk MATCHES "pkgconfig_" AND NOT lnk MATCHES "juce_audio_plugin_client")
                toys_transfer_juce_module_sources("${lnk}" visited)
            endif()
        endforeach()
    endif()

    set(${visited_var} "${visited}" PARENT_SCOPE)
endfunction()

function(toys_setup_precompiled_juce)
    add_library(toys_juce_shared STATIC
        ${CMAKE_SOURCE_DIR}/plugins/shared/ToysPluginProcessor.cpp
        ${CMAKE_SOURCE_DIR}/plugins/shared/ToysLookAndFeel.cpp
        ${CMAKE_SOURCE_DIR}/plugins/shared/ToysPluginEditor.cpp
        ${CMAKE_SOURCE_DIR}/plugins/shared/ToyBoxRackEditor.cpp
        ${CMAKE_SOURCE_DIR}/plugins/shared/ToysCrashReports.cpp
        ${CMAKE_SOURCE_DIR}/plugins/shared/ToysReportSender.cpp
    )

    set_target_properties(toys_juce_shared PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        POSITION_INDEPENDENT_CODE ON
        VISIBILITY_INLINES_HIDDEN ON
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
    )

    target_include_directories(toys_juce_shared PUBLIC
        ${CMAKE_SOURCE_DIR}/plugins/shared
        ${CMAKE_SOURCE_DIR}/dsp/include
    )

    set(TOYS_VERSION_STR "${PROJECT_VERSION}" CACHE STRING "TOYS version string")
    set(TOYS_BUILD_NUMBER "local" CACHE STRING "TOYS build number or 'local'")
    set(TOYS_GIT_HASH "dev" CACHE STRING "TOYS short git hash")
    set(TOYS_REPORT_SERVER "" CACHE STRING "TOYS report relay base URL")
    set(TOYS_AUTO_CRASH_REPORT "0" CACHE STRING "Enable automatic crash report submission (0 or 1)")

    if(TOYS_AUTO_CRASH_REPORT)
        set(_toys_auto_crash_flag 1)
    else()
        set(_toys_auto_crash_flag 0)
    endif()

    set(TOYS_JUCE_SHARED_DEFS
        JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_MODAL_LOOPS_PERMITTED=0
        TOYS_VERSION_STR="${TOYS_VERSION_STR}"
        TOYS_BUILD_NUMBER="${TOYS_BUILD_NUMBER}"
        TOYS_GIT_HASH="${TOYS_GIT_HASH}"
        TOYS_REPORT_SERVER="${TOYS_REPORT_SERVER}"
        TOYS_AUTO_CRASH_REPORT=${_toys_auto_crash_flag}
    )

    target_compile_definitions(toys_juce_shared PUBLIC ${TOYS_JUCE_SHARED_DEFS})

    # Move all transitive JUCE module sources into toys_juce_shared ONCE,
    # leaving include dirs, compile definitions, features, and OS libs intact.
    set(_visited "")
    toys_transfer_juce_module_sources(juce::juce_audio_utils _visited)

    target_link_libraries(toys_juce_shared PUBLIC
        toys_dsp
        juce::juce_audio_utils
    )

    juce_add_binary_data(toys_ui_assets
        NAMESPACE ToysUiAssets
        HEADER_NAME ToysUiAssets.h
        SOURCES
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/knob_bakelite.png
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/knob_collet.png
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/knob_fluted.png
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/knob_chickenhead.png
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/switch_toggle.png
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/vu_frame.png
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/tex_walnut.jpg
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/tex_wrinkle.jpg
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/tex_brushed_dark.jpg
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/tex_brushed_silver.jpg
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/tex_hammered_olive.jpg
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/tex_hammertone_slate.jpg
            ${CMAKE_SOURCE_DIR}/plugins/shared/assets/tex_putty_bronze.jpg
    )
    set_target_properties(toys_ui_assets PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
    )
    target_link_libraries(toys_juce_shared PUBLIC toys_ui_assets)

    if(TARGET juce::pkgconfig_JUCE_CURL_LINUX_DEPS)
        target_link_libraries(toys_juce_shared PUBLIC juce::pkgconfig_JUCE_CURL_LINUX_DEPS)
    endif()

    message(STATUS "toys_juce_shared configured: transferred JUCE module sources once (${CMAKE_SYSTEM_NAME})")
endfunction()

function(toys_add_plugin)
    set(options NEEDS_MIDI_INPUT)
    set(oneValueArgs TARGET ENUM_NAME PRODUCT_NAME SLUG PLUGIN_CODE VST3_CAT)
    set(multiValueArgs CLAP_FEATURES)
    cmake_parse_arguments(TP "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    set(TOY_ENUM_NAME "${TP_ENUM_NAME}")
    set(entry_cpp "${CMAKE_BINARY_DIR}/generated_entries/${TP_TARGET}_Entry.cpp")
    configure_file(
        ${CMAKE_SOURCE_DIR}/plugins/entry/PluginEntry.cpp.in
        ${entry_cpp}
        @ONLY
    )

    if(APPLE)
        set(_formats AU VST3)
    else()
        set(_formats VST3)
    endif()

    set(_midi_in FALSE)
    if(TP_NEEDS_MIDI_INPUT)
        set(_midi_in TRUE)
    endif()

    juce_add_plugin(${TP_TARGET}
        COMPANY_NAME "Toys"
        COMPANY_WEBSITE "https://toys.simonlowes.cloud"
        COMPANY_EMAIL ""
        BUNDLE_ID "com.toysaudio.${TP_SLUG}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT ${_midi_in}
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        NEEDS_CURL TRUE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        PLUGIN_MANUFACTURER_CODE TyAu
        PLUGIN_CODE ${TP_PLUGIN_CODE}
        FORMATS ${_formats}
        PRODUCT_NAME "${TP_PRODUCT_NAME}"
        VST3_CATEGORIES "${TP_VST3_CAT}"
    )

    target_sources(${TP_TARGET} PRIVATE "${entry_cpp}")
    set_target_properties(${TP_TARGET} PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        POSITION_INDEPENDENT_CODE ON
        VISIBILITY_INLINES_HIDDEN ON
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
    )

    # Link PUBLIC so VST3/AU/CLAP wrapper targets all link libtoys_juce_shared.a
    # and inherit JUCE_MODULE_AVAILABLE_* definitions without recompiling JUCE.
    target_link_libraries(${TP_TARGET} PUBLIC
        toys_juce_shared
        juce::juce_recommended_config_flags
    )

    # Build CLAP format via clap-juce-extensions
    if(NOT TP_CLAP_FEATURES)
        set(TP_CLAP_FEATURES audio-effect)
    endif()
    clap_juce_extensions_plugin(
        TARGET ${TP_TARGET}
        CLAP_ID "com.toysaudio.${TP_SLUG}"
        CLAP_FEATURES ${TP_CLAP_FEATURES}
    )
endfunction()
