cmake_minimum_required(VERSION 3.30)
project(AceSpeeder LANGUAGES C CXX)

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "AceSpeeder builds with Clang only")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ACE_WERROR "Treat compiler warnings as errors" OFF)
option(ACE_SANITIZE "Build with AddressSanitizer and UBSan" OFF)
option(ACE_TESTS "Build the tests" ON)

include(cmake/ProjectOptions.cmake)
include(cmake/Dependencies.cmake)

# The game itself: simulation, states and rules. It never sees SDL.
add_library(ace_game STATIC
  src/game/FixedTimestep.cpp
)
target_include_directories(ace_game PUBLIC src)
target_link_libraries(ace_game PRIVATE ace_options)

# The application: window, GPU, input and the main loop, on SDL3.
add_executable(acespeeder
  src/app/App.cpp
  src/app/Main.cpp
)
target_compile_definitions(acespeeder PRIVATE SDL_MAIN_USE_CALLBACKS)
target_link_libraries(acespeeder PRIVATE ace_game ace_options SDL3::SDL3)

if(IOS)
  # Your Apple team ID, to run on an iPhone or iPad. Set it in your
  # git-ignored CMakeUserPresets.json (docs/dev.md), never in the repository.
  set(ACE_DEVELOPMENT_TEAM "" CACHE STRING "Apple team ID for device builds")
  set(ACE_BUNDLE_ID com.nivaldomcj.acespeeder)
  set_target_properties(acespeeder PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/cmake/Info-iOS.plist.in
    MACOSX_BUNDLE_GUI_IDENTIFIER ${ACE_BUNDLE_ID}
    MACOSX_BUNDLE_BUNDLE_NAME AceSpeeder
    MACOSX_BUNDLE_BUNDLE_VERSION 1
    MACOSX_BUNDLE_SHORT_VERSION_STRING 0.1
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER ${ACE_BUNDLE_ID}
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
  )
  if(ACE_DEVELOPMENT_TEAM)
    set_target_properties(acespeeder PROPERTIES
      XCODE_ATTRIBUTE_DEVELOPMENT_TEAM ${ACE_DEVELOPMENT_TEAM}
      XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
    )
  endif()
endif()

if(ACE_TESTS)
  enable_testing()
  add_executable(ace_tests
    tests/game/FixedTimestepTest.cpp
  )
  target_link_libraries(ace_tests
    PRIVATE ace_game ace_options Catch2::Catch2WithMain
  )
  include(Catch)
  catch_discover_tests(ace_tests)
endif()
