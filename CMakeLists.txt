cmake_minimum_required(VERSION 3.30)
project(AceSpeeder LANGUAGES C CXX)
if(IOS)
  # The iPhone's motor speaks no other language.
  enable_language(OBJCXX)
endif()

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "AceSpeeder builds with Clang only")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# We have no C++ modules, and looking for them takes a tool of its own.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ACE_WERROR "Treat compiler warnings as errors" OFF)
option(ACE_SANITIZE "Build with AddressSanitizer and UBSan" OFF)
option(ACE_TESTS "Build the tests" ON)
option(ACE_FILL_APP "Put the player's data and icon into the iOS app" OFF)
set(ACE_ICON "" CACHE FILEPATH
  "The player's icon for the Windows program, made by ace_extract"
)
option(ACE_SIMULATOR "Build for the iOS simulator, for tests only" OFF)

include(cmake/ProjectOptions.cmake)
include(cmake/Dependencies.cmake)

# Math that gives the same bits on every platform.
add_library(ace_math STATIC
  src/math/Orientation.cpp
  src/math/Pose.cpp
  src/math/Trigonometry.cpp
)
target_include_directories(ace_math PUBLIC src)
target_link_libraries(ace_math PRIVATE ace_options)

# The game itself: simulation, states and rules. It never sees SDL.
add_library(ace_game STATIC
  src/game/AttractMode.cpp
  src/game/CameraMarks.cpp
  src/game/Car.cpp
  src/game/CarLook.cpp
  src/game/CarState.cpp
  src/game/ClosingScreen.cpp
  src/game/CourseDemoScreen.cpp
  src/game/CourseDressing.cpp
  src/game/DemoCameras.cpp
  src/game/Doors.cpp
  src/game/Easing.cpp
  src/game/FixedTimestep.cpp
  src/game/Grid.cpp
  src/game/Game.cpp
  src/game/GameRunner.cpp
  src/game/MenuScreen.cpp
  src/game/OpeningScene.cpp
  src/game/OpeningScreen.cpp
  src/game/Particles.cpp
  src/game/PlayersCamera.cpp
  src/game/Props.cpp
  src/game/RaceCamera.cpp
  src/game/RaceCameras.cpp
  src/game/RaceClock.cpp
  src/game/RaceScreen.cpp
  src/game/ReplayCamera.cpp
  src/game/Road.cpp
  src/game/SaveData.cpp
  src/game/Sounds.cpp
  src/game/Vibration.cpp
  src/game/Walls.cpp
  src/game/Zones.cpp
)
target_include_directories(ace_game PUBLIC src)
target_link_libraries(ace_game PUBLIC ace_math PRIVATE ace_options)

# The data folder the game reads: models, pictures, courses, texts and its
# manifest.
add_library(ace_assets STATIC
  src/assets/ByteReader.cpp
  src/assets/CourseFile.cpp
  src/assets/DataFolder.cpp
  src/assets/Files.cpp
  src/assets/GameText.cpp
  src/assets/MidiFile.cpp
  src/assets/Model.cpp
  src/assets/Picture.cpp
  src/assets/ReplayFile.cpp
  src/assets/ReplayFolders.cpp
  src/assets/SaveFile.cpp
  src/assets/SaveFiles.cpp
  src/assets/SettingsFile.cpp
  src/assets/TextLines.cpp
  src/assets/TextureFiles.cpp
  src/assets/WaveFile.cpp
)
target_link_libraries(ace_assets PUBLIC ace_game PRIVATE ace_options)

# What differs from device to device: the keys, where the files are.
add_library(ace_platform STATIC
  src/platform/DataPlace.cpp
  src/platform/Device.cpp
  src/platform/Gamepads.cpp
  src/platform/Keyboard.cpp
  $<IF:$<PLATFORM_ID:iOS>,src/platform/PhoneMotor.mm,src/platform/PhoneMotor.cpp>
  src/platform/SavePlace.cpp
  src/platform/ScreenGpu.cpp
  src/platform/ScreenWatch.cpp
  src/platform/Touches.cpp
  src/platform/TouchLayout.cpp
  src/platform/WindowIcon.cpp
)
target_link_libraries(ace_platform
  PUBLIC ace_game SDL3::SDL3
  PRIVATE ace_assets ace_options
)
if(IOS)
  set_source_files_properties(src/platform/PhoneMotor.mm PROPERTIES
    COMPILE_OPTIONS -fobjc-arc
  )
  target_link_libraries(ace_platform
    PRIVATE "-framework CoreHaptics" "-framework Foundation"
  )
elseif(WIN32)
  # Says when the screen is locked; and which graphics processor drives it.
  target_link_libraries(ace_platform PRIVATE wtsapi32 dxgi)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # The same there.
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(dbus REQUIRED IMPORTED_TARGET dbus-1)
  target_link_libraries(ace_platform PUBLIC PkgConfig::dbus)
endif()

# Draws the game's models, courses and effects on the graphics processor.
add_library(ace_render STATIC
  src/render/CourseMesh.cpp
  src/render/DrawnCourse.cpp
  src/render/DrawnModel.cpp
  src/render/Effects.cpp
  src/render/Font.cpp
  src/render/Gpu.cpp
  src/render/ModelCache.cpp
  src/render/ModelLook.cpp
  src/render/ParticleCloud.cpp
  src/render/PropModels.cpp
  src/render/Renderer.cpp
  src/render/Scenery.cpp
  src/render/TekturFont.cpp
  src/render/Text.cpp
  src/render/VgaFont.cpp
)
target_link_libraries(ace_render
  PUBLIC ace_assets SDL3::SDL3
  PRIVATE ace_options stb_truetype carried_fonts
)

# The sound effects and the music.
add_library(ace_sound STATIC
  src/sound/BankSynth.cpp
  src/sound/EffectMixer.cpp
  src/sound/InstrumentLoudness.cpp
  src/sound/SongPlayer.cpp
  src/sound/SoundOutput.cpp
)
target_link_libraries(ace_sound
  PUBLIC ace_assets SDL3::SDL3
  PRIVATE ace_options libfluidsynth
)

# Makes the data folder from the player's installer, while the game is
# built. It runs on the machine that builds: on a phone only the tests have a
# use for it.
if(IOS OR ANDROID)
  set(ACE_PHONE ON)
endif()
if(ACE_TESTS OR NOT ACE_PHONE)
  add_library(ace_extractor STATIC
    src/assets/extractor/Cabinet.cpp
    src/assets/extractor/CourseReader.cpp
    src/assets/extractor/IconReader.cpp
    src/assets/extractor/Installer.cpp
    src/assets/extractor/LzxDecoder.cpp
    src/assets/extractor/ProgramMemory.cpp
    src/assets/extractor/Sha256.cpp
    src/assets/extractor/TextReader.cpp
    src/assets/extractor/X86Interpreter.cpp
  )
  target_link_libraries(ace_extractor PUBLIC ace_assets PRIVATE ace_options)
endif()
if(NOT ACE_PHONE)
  add_executable(ace_extract src/assets/extractor/Main.cpp)
  target_link_libraries(ace_extract PRIVATE ace_extractor ace_options)
  if(WIN32)
    target_sources(ace_extract PRIVATE src/app/windows/Tool.rc)
  endif()

  # cmake --build --preset dev --target data: the data folder next to the
  # game, from the player's copy in originals/, with the remix's stages when
  # its installer is there too.
  file(GLOB remixInstaller CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/originals/acespeederremix.exe)
  add_custom_target(data
    COMMAND ace_extract ${CMAKE_SOURCE_DIR}/originals/acespeeder.exe
      ${remixInstaller} $<TARGET_FILE_DIR:acespeeder>/data
    COMMAND ${CMAKE_COMMAND} -E copy ${ACE_BANK}
      $<TARGET_FILE_DIR:acespeeder>/data/bank.sf2
    VERBATIM
  )
endif()

# The application: window, GPU, input and the main loop, on SDL3.
set(appSources
  src/app/App.cpp
  src/app/GlowingWords.cpp
  src/app/InputUse.cpp
  src/app/Main.cpp
  src/app/OverlayPainter.cpp
  src/app/PictureFrame.cpp
  src/app/PlayersWindow.cpp
  src/app/RaceOverlay.cpp
  src/app/Room.cpp
  src/app/ScreenOverlays.cpp
  src/app/ScreenPictures.cpp
  src/app/StartMessage.cpp
  src/app/TouchButtons.cpp
  src/app/WindowControl.cpp
  src/app/WindowSize.cpp
)
if(ANDROID)
  # Android starts a game through Java, which loads it.
  add_library(acespeeder SHARED ${appSources})
  set_target_properties(acespeeder PROPERTIES OUTPUT_NAME main)
else()
  add_executable(acespeeder ${appSources})
endif()
target_compile_definitions(acespeeder PRIVATE SDL_MAIN_USE_CALLBACKS)
target_link_libraries(acespeeder
  PRIVATE ace_platform ace_render ace_sound ace_options
)

if(WIN32)
  # A program with windows of its own, not one that runs in a console.
  set_target_properties(acespeeder PROPERTIES
    OUTPUT_NAME AceSpeeder
    WIN32_EXECUTABLE TRUE
  )
  # Without the player's copy there is no icon, as in a development build.
  if(ACE_ICON)
    get_filename_component(icon ${ACE_ICON} ABSOLUTE
      BASE_DIR ${CMAKE_SOURCE_DIR}
    )
    set(ACE_ICON_LINE "1 ICON \"${icon}\"")
  endif()
  set(resources ${CMAKE_BINARY_DIR}/AceSpeeder.rc)
  configure_file(src/app/windows/AceSpeeder.rc.in ${resources})
  set_source_files_properties(${resources} PROPERTIES OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/app/windows/AceSpeeder.manifest;${icon}"
  )
  target_sources(acespeeder PRIVATE ${resources})
endif()

# For development: shows the game's models and courses. Not part of what
# the player builds (docs/dev.md).
if(NOT ACE_PHONE)
  add_executable(ace_viewer
    src/viewer/CourseView.cpp
    src/viewer/Main.cpp
    src/viewer/ModelView.cpp
    src/viewer/Options.cpp
  )
  target_link_libraries(ace_viewer
    PRIVATE ace_platform ace_render ace_options
  )
endif()

if(IOS)
  # Your Apple team ID, to run on an iPhone or iPad: build.sh --ios finds it.
  # It stays in the build folder, never in the repository.
  set(ACE_DEVELOPMENT_TEAM "" CACHE STRING "Apple team ID for device builds")
  # An ID belongs to one team for good, so each gets one of its own.
  set(ACE_BUNDLE_ID com.nivaldomcj.acespeeder)
  if(ACE_DEVELOPMENT_TEAM)
    string(APPEND ACE_BUNDLE_ID .${ACE_DEVELOPMENT_TEAM})
  endif()
  # That it is made for iPhones (1) and iPads (2): Xcode writes it itself.
  if(NOT XCODE)
    set(ACE_DEVICE_FAMILY "<key>UIDeviceFamily</key>
  <array>
    <integer>1</integer>
    <integer>2</integer>
  </array>")
  endif()
  set_target_properties(acespeeder PROPERTIES
    OUTPUT_NAME AceSpeeder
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
  if(ACE_FILL_APP)
    # One folder for the app, with a name that is known here: this build is
    # only for devices or only for the simulator.
    set_property(GLOBAL PROPERTY XCODE_EMIT_EFFECTIVE_PLATFORM_NAME OFF)
    # Xcode signs the app after this.
    add_custom_command(TARGET acespeeder POST_BUILD
      COMMAND ${CMAKE_SOURCE_DIR}/scripts/fill-app.sh
        $<TARGET_BUNDLE_CONTENT_DIR:acespeeder>
        $<IF:$<BOOL:${ACE_SIMULATOR}>,iphonesimulator,iphoneos>
      VERBATIM
    )
  endif()
endif()

if(ANDROID)
  # Makes <name>.apk, an app signed for this computer, out of a library, a
  # manifest and a Java file, and folders where there are any: RESOURCES,
  # ICON (resources with the player's icon) and DATA.
  function(ace_add_android_app name library manifest java)
    cmake_parse_arguments(PARSE_ARGV 4 app "" "RESOURCES;ICON;DATA" "")
    set(app ${CMAKE_BINARY_DIR}/${name}.apk)
    set(content ${manifest} ${java})
    foreach(folder IN LISTS app_RESOURCES app_ICON app_DATA)
      file(GLOB_RECURSE files CONFIGURE_DEPENDS ${folder}/*)
      list(APPEND content ${files})
    endforeach()
    add_custom_command(OUTPUT ${app}
      COMMAND ${CMAKE_COMMAND}
        -DLIBRARY=$<TARGET_FILE:${library}> -DSTRIP=${CMAKE_STRIP}
        -DSDL_JAVA=${SDL3_SOURCE_DIR}/android-project/app/src/main/java
        -DJAVA=${java} -DMANIFEST=${manifest}
        -DRESOURCES=${app_RESOURCES} -DICON=${app_ICON} -DDATA=${app_DATA}
        -DWORK=${CMAKE_BINARY_DIR}/${name} -DAPP=${app}
        -P ${CMAKE_SOURCE_DIR}/cmake/MakeAndroidApp.cmake
      DEPENDS ${library} ${content} cmake/MakeAndroidApp.cmake
        cmake/AndroidTools.cmake
      VERBATIM
    )
    add_custom_target(${name} ALL DEPENDS ${app})
  endfunction()

  # The player's data and icon, which build.sh makes; without the data the
  # app says so.
  set(fromPlayer "")
  if(EXISTS ${CMAKE_SOURCE_DIR}/build/data/manifest.txt)
    list(APPEND fromPlayer DATA ${CMAKE_SOURCE_DIR}/build/data)
  endif()
  if(EXISTS ${CMAKE_SOURCE_DIR}/build/AndroidIcon/res)
    list(APPEND fromPlayer ICON ${CMAKE_SOURCE_DIR}/build/AndroidIcon/res)
  endif()
  ace_add_android_app(AceSpeeder acespeeder
    ${CMAKE_SOURCE_DIR}/src/app/android/AndroidManifest.xml
    ${CMAKE_SOURCE_DIR}/src/app/android/GameActivity.java
    RESOURCES ${CMAKE_SOURCE_DIR}/src/app/android/res
    ${fromPlayer}
  )
endif()

if(ACE_TESTS)
  enable_testing()
  # The simulation's tests, without SDL: scripts/compare-builds.sh builds
  # them for another processor and for the iOS simulator too.
  set(testPrograms ace_game_tests)
  add_executable(ace_game_tests
    tests/game/AttractModeTest.cpp
    tests/game/CameraReferenceTest.cpp
    tests/game/CarLookTest.cpp
    tests/game/CarReferenceTest.cpp
    tests/game/CarTest.cpp
    tests/game/ControlsTest.cpp
    tests/game/CourseDemoScreenTest.cpp
    tests/game/CourseDressingTest.cpp
    tests/game/DoorsTest.cpp
    tests/game/FeelTest.cpp
    tests/game/FixedTimestepTest.cpp
    tests/game/GameRunnerTest.cpp
    tests/game/GameTest.cpp
    tests/game/GridTest.cpp
    tests/game/MenuScreenTest.cpp
    tests/game/MotionTest.cpp
    tests/game/OpponentReferenceTest.cpp
    tests/game/ParticlesTest.cpp
    tests/game/PlayedGameTest.cpp
    tests/game/PlayersCameraTest.cpp
    tests/game/PropsTest.cpp
    tests/game/RaceCameraTest.cpp
    tests/game/RaceScreenTest.cpp
    tests/game/ReplayTest.cpp
    tests/game/RandomTest.cpp
    tests/game/RoadTest.cpp
    tests/game/SaveDataTest.cpp
    tests/game/ScreenLengthTest.cpp
    tests/game/ScreenReferenceTest.cpp
    tests/game/SoundReferenceTest.cpp
    tests/game/SoundsTest.cpp
    tests/game/SparkReferenceTest.cpp
    tests/game/StageTest.cpp
    tests/game/VibrationTest.cpp
    tests/game/WallsTest.cpp
    tests/game/ZonesTest.cpp
    tests/math/OrientationTest.cpp
    tests/math/PoseTest.cpp
    tests/math/TrigonometryTest.cpp
    tests/math/Vector3Test.cpp
  )
  if(NOT IOS)
    set(testSources
      tests/app/GlowingWordsTest.cpp
      tests/app/InputUseTest.cpp
      tests/app/OverlayTest.cpp
      tests/app/PictureFrameTest.cpp
      tests/app/RoomTest.cpp
      tests/app/ScreenPicturesTest.cpp
      tests/app/StartMessageTest.cpp
      tests/app/TouchButtonsTest.cpp
      tests/app/WindowControlTest.cpp
      tests/app/WindowSizeTest.cpp
      tests/assets/CourseFileTest.cpp
      tests/assets/DataFolderTest.cpp
      tests/assets/FilesTest.cpp
      tests/assets/GameTextTest.cpp
      tests/assets/MidiFileTest.cpp
      tests/assets/ModelTest.cpp
      tests/assets/PictureTest.cpp
      tests/assets/ReplayFileTest.cpp
      tests/assets/ReplayFoldersTest.cpp
      tests/assets/SaveFileTest.cpp
      tests/assets/SaveFilesTest.cpp
      tests/assets/SettingsFileTest.cpp
      tests/assets/TextureFilesTest.cpp
      tests/assets/WaveFileTest.cpp
      tests/assets/extractor/CabinetTest.cpp
      tests/assets/extractor/CourseReaderTest.cpp
      tests/assets/extractor/IconReaderTest.cpp
      tests/assets/extractor/InstallerTest.cpp
      tests/assets/extractor/Sha256Test.cpp
      tests/assets/extractor/X86InterpreterTest.cpp
      tests/DifferencesTest.cpp
      tests/platform/GamepadsTest.cpp
      tests/platform/KeyboardTest.cpp
      tests/platform/ScreenGpuTest.cpp
      tests/platform/ScreenWatchTest.cpp
      tests/platform/TouchesTest.cpp
      tests/platform/TouchLayoutTest.cpp
      tests/render/CourseMeshTest.cpp
      tests/render/DrawnCourseTest.cpp
      tests/render/DrawnModelTest.cpp
      tests/render/EffectsTest.cpp
      tests/render/ModelLookTest.cpp
      tests/render/PropModelsTest.cpp
      tests/render/RendererTest.cpp
      tests/render/SceneryTest.cpp
      tests/render/TekturFontTest.cpp
      tests/render/TextTest.cpp
      tests/render/VgaFontTest.cpp
      tests/sound/BankSynthTest.cpp
      tests/sound/EffectMixerTest.cpp
      tests/sound/InstrumentLoudnessTest.cpp
      tests/sound/SongPlayerTest.cpp
      tests/sound/SoundOutputTest.cpp
      tests/viewer/OptionsTest.cpp
      src/app/GlowingWords.cpp
      src/app/InputUse.cpp
      src/app/OverlayPainter.cpp
      src/app/PictureFrame.cpp
      src/app/RaceOverlay.cpp
      src/app/Room.cpp
      src/app/ScreenOverlays.cpp
      src/app/ScreenPictures.cpp
      src/app/StartMessage.cpp
      src/app/TouchButtons.cpp
      src/app/WindowControl.cpp
      src/app/WindowSize.cpp
      src/viewer/Options.cpp
    )
    if(ANDROID)
      # Twice the same: a plain program, and an app, which alone can draw.
      add_library(ace_tests_code OBJECT ${testSources})
      set(testSources $<TARGET_OBJECTS:ace_tests_code>)
      add_library(ace_tests_app SHARED ${testSources})
      # Java starts it by the name of its main.
      set_target_properties(ace_tests_app PROPERTIES OUTPUT_NAME tests)
      target_link_options(ace_tests_app PRIVATE -u main)
      list(APPEND testPrograms ace_tests_code ace_tests_app)
    endif()
    add_executable(ace_tests ${testSources})
    list(APPEND testPrograms ace_tests)
  endif()
  include(Catch)
  # Where the tests look for the player's copy; they skip without it.
  set(ACE_TEST_FILES ${CMAKE_SOURCE_DIR})
  if(ANDROID)
    # scripts/android.sh puts it there.
    set(ACE_TEST_FILES /data/local/tmp/acespeeder)
  endif()
  foreach(tests ${testPrograms})
    target_include_directories(${tests} PRIVATE tests)
    target_compile_definitions(${tests}
      PRIVATE ACE_SOURCE_DIR="${ACE_TEST_FILES}"
    )
    target_link_libraries(${tests}
      PRIVATE ace_extractor ace_options Catch2::Catch2WithMain
    )
    if(NOT tests STREQUAL "ace_game_tests")
      target_link_libraries(${tests}
        PRIVATE ace_platform ace_render ace_sound
      )
    endif()
    # A plain program, also for a phone.
    set_target_properties(${tests} PROPERTIES MACOSX_BUNDLE FALSE)
    # This computer may not be able to run it: compare-builds.sh can.
    if(NOT CMAKE_CROSSCOMPILING)
      catch_discover_tests(${tests})
    endif()
  endforeach()
  if(ANDROID)
    ace_add_android_app(AceSpeederTests ace_tests_app
      ${CMAKE_SOURCE_DIR}/tests/android/AndroidManifest.xml
      ${CMAKE_SOURCE_DIR}/tests/android/TestActivity.java
    )
  endif()
  # The command line itself, on the player's copy when it is there.
  if(NOT CMAKE_CROSSCOMPILING
      AND EXISTS ${CMAKE_SOURCE_DIR}/originals/acespeeder.exe)
    add_test(NAME "ace_extract lists the installer's files"
      COMMAND ace_extract --list ${CMAKE_SOURCE_DIR}/originals/acespeeder.exe
    )
    set_tests_properties("ace_extract lists the installer's files" PROPERTIES
      PASS_REGULAR_EXPRESSION "331776  AceSpeeder_window.exe"
    )
  endif()
endif()
