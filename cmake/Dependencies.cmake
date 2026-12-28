# Third-party libraries, each pinned to a release and its SHA-256.
include(FetchContent)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON)

# Downloads a pinned archive into .cache/downloads, shared by every build
# folder, and declares it. A cached file with the right hash is not fetched
# again, so builds work offline; a partial or damaged one is replaced. What
# follows the hash goes to FetchContent as it is.
function(ace_declare_archive name file url sha256)
  set(archive ${CMAKE_SOURCE_DIR}/.cache/downloads/${file})
  file(DOWNLOAD ${url} ${archive} EXPECTED_HASH SHA256=${sha256})
  FetchContent_Declare(${name}
    URL ${archive}
    URL_HASH SHA256=${sha256}
    SYSTEM
    EXCLUDE_FROM_ALL
    ${ARGN}
  )
endfunction()

# SDL would keep its headers ready compiled. They fit only the system and the
# compiler they were made with: after an update of either, a build that went
# well before would stop.
set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)
set(SDL_TESTS OFF)
set(SDL_EXAMPLES OFF)
set(SDL_INSTALL OFF)
ace_declare_archive(SDL3 SDL3-3.4.22.tar.gz
  https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
  60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
  PATCH_COMMAND ${CMAKE_COMMAND} -DSIMULATOR=${ACE_SIMULATOR}
    -P ${CMAKE_CURRENT_LIST_DIR}/PatchSdl.cmake
)
FetchContent_MakeAvailable(SDL3)

# Draws the letters of a font: one file, taken as it was on 2026-11-12.
set(ACE_STB_COMMIT 9f755b604db3492df2cbeb39bf84b81e3e3932e3)
set(ACE_STB_FOLDER ${CMAKE_SOURCE_DIR}/.cache/downloads/stb-${ACE_STB_COMMIT})
file(DOWNLOAD
  https://raw.githubusercontent.com/nothings/stb/${ACE_STB_COMMIT}/stb_truetype.h
  ${ACE_STB_FOLDER}/stb_truetype.h
  EXPECTED_HASH SHA256=428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f
)
add_library(stb_truetype INTERFACE)
target_include_directories(stb_truetype SYSTEM INTERFACE ${ACE_STB_FOLDER})

# Fonts the program carries, each as the table of its bytes in
# build/<preset>/fonts/<name>.inc. A table is written again only when it
# changes, so nothing is compiled again for it.
set(ACE_FONTS ${CMAKE_BINARY_DIR}/fonts)
function(ace_carry_font file name table)
  file(READ "${file}" bytes HEX)
  string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
  # Sixteen to a line.
  string(REPEAT "0x..," 16 line)
  string(REGEX REPLACE "(${line})" "\n    \\1" bytes "${bytes}")
  get_filename_component(source "${file}" NAME)
  file(CONFIGURE OUTPUT ${ACE_FONTS}/${name}.inc @ONLY CONTENT
"// Made by cmake/Dependencies.cmake from ${source}. Do not edit.
constexpr auto ${table} = std::to_array<std::uint8_t>({${bytes}
});
")
endfunction()

# The letters of the start message: VileR's Px437 IBM VGA 8x16, from his
# Ultimate Oldschool PC Font Pack 2.2 (int10h.org), under CC BY-SA 4.0, as
# it is.
set(ACE_VGA_PACK
  ${CMAKE_SOURCE_DIR}/.cache/downloads/oldschool_pc_font_pack_v2.2_win.zip
)
file(DOWNLOAD
  https://int10h.org/oldschool-pc-fonts/download/oldschool_pc_font_pack_v2.2_win.zip
  ${ACE_VGA_PACK}
  EXPECTED_HASH SHA256=ec0aad90d3eed2d468009bd0b9baa89f8ff5e68c3d1346db7de8528ec2fa2933
)
set(ACE_VGA_FONT "ttf - Px (pixel outline)/Px437_IBM_VGA_8x16.ttf")
set(ACE_VGA_FOLDER ${CMAKE_BINARY_DIR}/vga-font)
file(ARCHIVE_EXTRACT INPUT ${ACE_VGA_PACK} DESTINATION ${ACE_VGA_FOLDER}
  PATTERNS ${ACE_VGA_FONT}
)
file(SHA256 "${ACE_VGA_FOLDER}/${ACE_VGA_FONT}" ACE_VGA_SHA256)
if(NOT ACE_VGA_SHA256 STREQUAL
    56ccd98628e0539e4d8086d3ff4ecd6dbf513635558ceef0692e4277169ec2cc)
  message(FATAL_ERROR "${ACE_VGA_PACK} holds another ${ACE_VGA_FONT}")
endif()
ace_carry_font("${ACE_VGA_FOLDER}/${ACE_VGA_FONT}" VgaFont VGA_FONT)

# The game's words: Tektur SemiBold, by Adam Jagosz, under the SIL Open Font
# License 1.1, as it is in his repository on 2025-09-28.
set(ACE_TEKTUR_COMMIT aa45c4b0c85d971d9df103337e37d6ed47b6f3d0)
set(ACE_TEKTUR
  ${CMAKE_SOURCE_DIR}/.cache/downloads/tektur-${ACE_TEKTUR_COMMIT}/Tektur-SBold.ttf
)
file(DOWNLOAD
  https://raw.githubusercontent.com/hyvyys/Tektur/${ACE_TEKTUR_COMMIT}/fonts/ttf/Tektur-SBold.ttf
  ${ACE_TEKTUR}
  EXPECTED_HASH SHA256=dd77016d958442e477e7fdbbf0be7faaebb8e87b2fd0cda16ec8534418be7f89
)
ace_carry_font(${ACE_TEKTUR} TekturFont TEKTUR_FONT)

add_library(carried_fonts INTERFACE)
target_include_directories(carried_fonts SYSTEM INTERFACE ${ACE_FONTS})

# The instruments of the music: GeneralUser GS 2.0.3, by S. Christian Collins,
# whose license allows its use in software, as it is. The build scripts copy
# it into the game's data. Another version needs its own numbers in
# src/sound/music/InstrumentLoudness.cpp (docs/dev.md).
set(ACE_BANK ${CMAKE_SOURCE_DIR}/.cache/downloads/GeneralUser-GS-2.0.3.sf2)
file(DOWNLOAD
  https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/97049183643d5fc5a9322a69c5b09efb667c6c3a/GeneralUser-GS.sf2
  ${ACE_BANK}
  EXPECTED_HASH SHA256=9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe
)

# Plays the music from a sound bank. Only the synthesizer itself: no sound
# devices, no files but the bank, and neither its tests nor its manual. gcem
# is the one thing it is built with.
ace_declare_archive(gcem gcem-012ae73c.zip
  https://github.com/kthohr/gcem/archive/012ae73c6d0a2cb09ffe86475f5c6fba3926e200.zip
  28159274c54e9640354852e172d10d88eb159f4e7f2fea42edbcd20105ed3526
  SOURCE_SUBDIR no-cmake-project-of-its-own
)
FetchContent_MakeAvailable(gcem)
set(GCEM_INCLUDE_DIR ${gcem_SOURCE_DIR}/include CACHE PATH "" FORCE)
ace_declare_archive(fluidsynth fluidsynth-2.6.4.tar.gz
  https://github.com/FluidSynth/fluidsynth/archive/refs/tags/v2.6.4.tar.gz
  ee31ce876b17ab2d0e65f8f53269e99994e9b0621bf870dfdd1d2da750a10f9f
  PATCH_COMMAND ${CMAKE_COMMAND} -E rm -rf test doc
  COMMAND ${CMAKE_COMMAND} -E make_directory test doc
  COMMAND ${CMAKE_COMMAND} -E touch test/CMakeLists.txt doc/CMakeLists.txt
)
function(ace_make_fluidsynth)
  set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
  set(BUILD_SHARED_LIBS OFF)
  # The other kind of bank, which the game doesn't use.
  set(enable-native-dls OFF)
  # Its own program, which we don't build, can't be an iOS app.
  set(CMAKE_MACOSX_BUNDLE OFF)
  foreach(part alsa aufile coreaudio coremidi dbus dsound framework ipv6 jack
      ladspa libsndfile midishare network openmp oss pipewire portaudio
      pulseaudio readline sdl3 signalsmith systemd wasapi waveout winmidi)
    set(enable-${part} OFF)
  endforeach()
  FetchContent_MakeAvailable(fluidsynth)
  # Xcode makes no library out of another target's objects alone.
  set(source ${CMAKE_BINARY_DIR}/fluidsynth-for-xcode.c)
  file(CONFIGURE OUTPUT ${source} CONTENT "void aceFluidSynth(void) {}\n")
  target_sources(libfluidsynth PRIVATE ${source})
  # Fast enough for the sound's thread in a debug build too, and its warnings
  # are not ours.
  target_compile_options(libfluidsynth-OBJ PRIVATE
    -w $<$<CONFIG:Debug>:-O2>
  )
endfunction()
ace_make_fluidsynth()

if(ACE_TESTS)
  ace_declare_archive(Catch2 Catch2-3.16.1.tar.gz
    https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.tar.gz
    d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d
  )
  FetchContent_MakeAvailable(Catch2)
  list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif()

# The panel of ace_viewer, and of nothing else: not of the game. It comes
# without a CMake project of its own.
if(ACE_VIEWER)
  ace_declare_archive(imgui imgui-1.93.1.tar.gz
    https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz
    ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af
    PATCH_COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_LIST_DIR}/PatchImGui.cmake
  )
  FetchContent_MakeAvailable(imgui)
  add_library(imgui STATIC EXCLUDE_FROM_ALL
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlgpu3.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
  )
  target_include_directories(imgui SYSTEM PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${imgui_SOURCE_DIR}/misc/cpp
  )
  target_compile_definitions(imgui PUBLIC
    IMGUI_DISABLE_DEMO_WINDOWS
    IMGUI_DISABLE_OBSOLETE_FUNCTIONS
  )
  # Its warnings are not ours.
  target_compile_options(imgui PRIVATE -w)
  target_link_libraries(imgui PUBLIC SDL3::SDL3)
endif()
