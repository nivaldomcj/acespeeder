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

set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)
set(SDL_TESTS OFF)
set(SDL_EXAMPLES OFF)
set(SDL_INSTALL OFF)
# The simulator says it has an older graphics processor than SDL asks for,
# yet draws all we draw: there SDL doesn't ask.
set(ACE_SDL_PATCH)
if(ACE_SIMULATOR)
  set(ACE_SDL_PATCH PATCH_COMMAND /usr/bin/sed -i.before
    "s/= .device supportsFamily:MTLGPUFamilyApple3./= true/"
    src/gpu/metal/SDL_gpu_metal.m
  )
endif()
ace_declare_archive(SDL3 SDL3-3.4.22.tar.gz
  https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
  60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
  ${ACE_SDL_PATCH}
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
