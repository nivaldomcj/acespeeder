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

if(IOS OR ANDROID)
  set(ACE_PHONE ON)
endif()
# ace_viewer is for development, as the tests are: without them, as in the
# player's build, there is none, nor the library that only it needs.
if(ACE_TESTS AND NOT ACE_PHONE)
  set(ACE_VIEWER ON)
endif()

include(cmake/ProjectOptions.cmake)
include(cmake/Dependencies.cmake)

# Math that gives the same bits on every platform.
add_library(ace_math STATIC
  src/math/numbers/Trigonometry.cpp
  src/math/space/Orientation.cpp
  src/math/space/Pose.cpp
)
target_include_directories(ace_math PUBLIC src)
target_link_libraries(ace_math PRIVATE ace_options)

# The game itself: simulation, states and rules. It never sees SDL.
add_library(ace_game STATIC
  src/game/Game.cpp
  src/game/GameRunner.cpp
  src/game/base/FixedTimestep.cpp
  src/game/camera/CameraMarks.cpp
  src/game/camera/DemoCameras.cpp
  src/game/camera/PlayersCamera.cpp
  src/game/camera/RaceCamera.cpp
  src/game/camera/RaceCameras.cpp
  src/game/camera/ReplayCamera.cpp
  src/game/car/Car.cpp
  src/game/car/CarLook.cpp
  src/game/car/CarState.cpp
  src/game/car/Grid.cpp
  src/game/car/Machines.cpp
  src/game/car/Walls.cpp
  src/game/car/Zones.cpp
  src/game/course/CourseDressing.cpp
  src/game/course/Road.cpp
  src/game/player/Quality.cpp
  src/game/player/SaveData.cpp
  src/game/race/Particles.cpp
  src/game/race/RaceClock.cpp
  src/game/race/Rush.cpp
  src/game/race/Sounds.cpp
  src/game/race/Vibration.cpp
  src/game/screens/AttractMode.cpp
  src/game/screens/ClosingScreen.cpp
  src/game/screens/CourseDemoScreen.cpp
  src/game/screens/Doors.cpp
  src/game/screens/Easing.cpp
  src/game/screens/MenuScreen.cpp
  src/game/screens/OpeningScene.cpp
  src/game/screens/OpeningScreen.cpp
  src/game/screens/Props.cpp
  src/game/screens/RaceScreen.cpp
)
target_include_directories(ace_game PUBLIC src)
target_link_libraries(ace_game PUBLIC ace_math PRIVATE ace_options)

# The data folder the game reads: models, pictures, courses, texts and its
# manifest.
add_library(ace_assets STATIC
  src/assets/files/ByteReader.cpp
  src/assets/files/DataFolder.cpp
  src/assets/files/Files.cpp
  src/assets/files/TextLines.cpp
  src/assets/formats/CourseFile.cpp
  src/assets/formats/GameText.cpp
  src/assets/formats/MidiFile.cpp
  src/assets/formats/Model.cpp
  src/assets/formats/Picture.cpp
  src/assets/formats/TextureFiles.cpp
  src/assets/formats/WaveFile.cpp
  src/assets/player/ReplayFile.cpp
  src/assets/player/ReplayFolders.cpp
  src/assets/player/SaveFile.cpp
  src/assets/player/SaveFiles.cpp
  src/assets/player/SettingsFile.cpp
)
target_link_libraries(ace_assets PUBLIC ace_game PRIVATE ace_options)

# What differs from device to device: the keys, where the files are.
add_library(ace_platform STATIC
  src/platform/input/Gamepads.cpp
  src/platform/input/Keyboard.cpp
  src/platform/input/PhoneMotor$<IF:$<PLATFORM_ID:iOS>,.mm,.cpp>
  src/platform/input/TouchLayout.cpp
  src/platform/input/Touches.cpp
  src/platform/screen/ScreenGpu.cpp
  src/platform/screen/ScreenWatch.cpp
  src/platform/screen/WindowIcon.cpp
  src/platform/system/DataPlace.cpp
  src/platform/system/Device.cpp
  src/platform/system/SavePlace.cpp
)
target_link_libraries(ace_platform
  PUBLIC ace_game SDL3::SDL3
  PRIVATE ace_assets ace_options
)
if(IOS)
  set_source_files_properties(src/platform/input/PhoneMotor.mm PROPERTIES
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
  src/render/course/CourseMesh.cpp
  src/render/course/DrawnCourse.cpp
  src/render/course/Effects.cpp
  src/render/course/Horizon.cpp
  src/render/course/RoadSheet.cpp
  src/render/course/Scenery.cpp
  src/render/course/Searchlights.cpp
  src/render/course/SkyLight.cpp
  src/render/course/SkyMirror.cpp
  src/render/course/SkyShadows.cpp
  src/render/course/SkyTop.cpp
  src/render/gpu/Glow.cpp
  src/render/gpu/Gpu.cpp
  src/render/gpu/GpuParts.cpp
  src/render/gpu/Renderer.cpp
  src/render/gpu/Scene.cpp
  src/render/gpu/ScreenCells.cpp
  src/render/gpu/ShadowMap.cpp
  src/render/models/DrawnModel.cpp
  src/render/models/ModelCache.cpp
  src/render/models/ModelLook.cpp
  src/render/models/ParticleCloud.cpp
  src/render/models/PropModels.cpp
  src/render/models/SoftShadow.cpp
  src/render/text/Font.cpp
  src/render/text/Rim.cpp
  src/render/text/TekturFont.cpp
  src/render/text/Text.cpp
  src/render/text/VgaFont.cpp
)
target_link_libraries(ace_render
  PUBLIC ace_assets SDL3::SDL3
  PRIVATE ace_options stb_truetype carried_fonts
)

# The sound effects and the music.
add_library(ace_sound STATIC
  src/sound/SoundOutput.cpp
  src/sound/effects/EffectMixer.cpp
  src/sound/music/BankSynth.cpp
  src/sound/music/InstrumentLoudness.cpp
  src/sound/music/SongPlayer.cpp
)
target_link_libraries(ace_sound
  PUBLIC ace_assets SDL3::SDL3
  PRIVATE ace_options libfluidsynth
)

# Makes the data folder from the player's installer, while the game is
# built. It runs on the machine that builds: on a phone only the tests have a
# use for it.
if(ACE_TESTS OR NOT ACE_PHONE)
  add_library(ace_extractor STATIC
    src/assets/extractor/Installer.cpp
    src/assets/extractor/archive/Cabinet.cpp
    src/assets/extractor/archive/LzxDecoder.cpp
    src/assets/extractor/archive/Sha256.cpp
    src/assets/extractor/program/CourseReader.cpp
    src/assets/extractor/program/IconReader.cpp
    src/assets/extractor/program/ProgramMemory.cpp
    src/assets/extractor/program/TextReader.cpp
    src/assets/extractor/program/X86Interpreter.cpp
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
  if(NOT CMAKE_HOST_WIN32)
    add_custom_command(TARGET data POST_BUILD
      COMMAND ${CMAKE_SOURCE_DIR}/scripts/build/enlarged.sh
        $<TARGET_FILE_DIR:acespeeder>/data
      VERBATIM
    )
  endif()
endif()

# The application: window, GPU, input and the main loop, on SDL3.
set(appSources
  src/app/App.cpp
  src/app/Main.cpp
  src/app/ScreenPictures.cpp
  src/app/display/FrameRate.cpp
  src/app/display/PictureFrame.cpp
  src/app/display/PlayersWindow.cpp
  src/app/display/Room.cpp
  src/app/display/Strokes.cpp
  src/app/display/WindowControl.cpp
  src/app/display/WindowSize.cpp
  src/app/input/CounterSwitch.cpp
  src/app/input/InputUse.cpp
  src/app/input/TouchButtons.cpp
  src/app/overlay/CounterText.cpp
  src/app/overlay/CourseMap.cpp
  src/app/overlay/DrawnMap.cpp
  src/app/overlay/GlowingWords.cpp
  src/app/overlay/OverlayPainter.cpp
  src/app/overlay/RaceMap.cpp
  src/app/overlay/RaceOverlay.cpp
  src/app/overlay/ScreenOverlays.cpp
  src/app/overlay/StartMessage.cpp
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
# the player builds (docs/dev.md). The tests use all of it but the panel.
set(viewerSources
  tools/viewer/pictures/PictureFile.cpp
  tools/viewer/views/CameraAngles.cpp
  tools/viewer/views/Controls.cpp
  tools/viewer/views/CourseView.cpp
  tools/viewer/views/DrawnCount.cpp
  tools/viewer/views/ModelView.cpp
  tools/viewer/views/Models.cpp
  tools/viewer/views/Options.cpp
  tools/viewer/views/Subjects.cpp
  tools/viewer/views/UsedTextures.cpp
)
if(ACE_VIEWER)
  add_executable(ace_viewer
    tools/viewer/Main.cpp
    tools/viewer/panel/Interface.cpp
    tools/viewer/panel/Panel.cpp
    ${viewerSources}
  )
  target_include_directories(ace_viewer PRIVATE tools)
  target_link_libraries(ace_viewer
    PRIVATE ace_platform ace_render ace_options imgui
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
    MACOSX_BUNDLE_BUNDLE_NAME AceSpeeder!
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
    # Xcode signs the app after this, but only when it has linked or copied
    # something itself: build.sh deletes the app before each build.
    add_custom_command(TARGET acespeeder POST_BUILD
      COMMAND ${CMAKE_SOURCE_DIR}/scripts/build/fill-app.sh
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
  # The simulation's tests, without SDL: scripts/dev/compare-builds.sh builds
  # them for another processor and for the iOS simulator too.
  set(testPrograms ace_game_tests)
  add_executable(ace_game_tests
    tests/game/CameraReferenceTest.cpp
    tests/game/CarReferenceTest.cpp
    tests/game/FeelTest.cpp
    tests/game/GameRunnerTest.cpp
    tests/game/GameTest.cpp
    tests/game/OpponentReferenceTest.cpp
    tests/game/PlayedGameTest.cpp
    tests/game/ScreenLengthTest.cpp
    tests/game/ScreenReferenceTest.cpp
    tests/game/SoundReferenceTest.cpp
    tests/game/SparkReferenceTest.cpp
    tests/game/StageTest.cpp
    tests/game/base/ControlsTest.cpp
    tests/game/base/FixedTimestepTest.cpp
    tests/game/base/MotionTest.cpp
    tests/game/base/RandomTest.cpp
    tests/game/camera/PlayersCameraTest.cpp
    tests/game/camera/RaceCameraTest.cpp
    tests/game/camera/ReplayCameraTest.cpp
    tests/game/car/CarLookTest.cpp
    tests/game/car/CarTest.cpp
    tests/game/car/GridTest.cpp
    tests/game/car/MachinesTest.cpp
    tests/game/car/WallsTest.cpp
    tests/game/car/ZonesTest.cpp
    tests/game/course/CourseDressingTest.cpp
    tests/game/course/RoadTest.cpp
    tests/game/player/QualityTest.cpp
    tests/game/player/SaveDataTest.cpp
    tests/game/race/ParticlesTest.cpp
    tests/game/race/ReplayTest.cpp
    tests/game/race/RushTest.cpp
    tests/game/race/SoundsTest.cpp
    tests/game/race/VibrationTest.cpp
    tests/game/screens/AttractModeTest.cpp
    tests/game/screens/ClosingScreenTest.cpp
    tests/game/screens/CourseDemoScreenTest.cpp
    tests/game/screens/DoorsTest.cpp
    tests/game/screens/MenuScreenTest.cpp
    tests/game/screens/PropsTest.cpp
    tests/game/screens/RaceScreenTest.cpp
    tests/math/numbers/TrigonometryTest.cpp
    tests/math/space/OrientationTest.cpp
    tests/math/space/PoseTest.cpp
    tests/math/space/Vector3Test.cpp
  )
  if(NOT IOS)
    set(testSources
      src/app/ScreenPictures.cpp
      src/app/display/FrameRate.cpp
      src/app/display/PictureFrame.cpp
      src/app/display/Room.cpp
      src/app/display/Strokes.cpp
      src/app/display/WindowControl.cpp
      src/app/display/WindowSize.cpp
      src/app/input/CounterSwitch.cpp
      src/app/input/InputUse.cpp
      src/app/input/TouchButtons.cpp
      src/app/overlay/CounterText.cpp
      src/app/overlay/CourseMap.cpp
      src/app/overlay/DrawnMap.cpp
      src/app/overlay/GlowingWords.cpp
      src/app/overlay/OverlayPainter.cpp
      src/app/overlay/RaceMap.cpp
      src/app/overlay/RaceOverlay.cpp
      src/app/overlay/ScreenOverlays.cpp
      src/app/overlay/StartMessage.cpp
      tests/DifferencesTest.cpp
      tests/app/ScreenPicturesTest.cpp
      tests/app/display/FrameRateTest.cpp
      tests/app/display/PictureFrameTest.cpp
      tests/app/display/RoomTest.cpp
      tests/app/display/StrokesTest.cpp
      tests/app/display/WindowControlTest.cpp
      tests/app/display/WindowSizeTest.cpp
      tests/app/input/CounterSwitchTest.cpp
      tests/app/input/InputUseTest.cpp
      tests/app/input/TouchButtonsTest.cpp
      tests/app/overlay/CounterTextTest.cpp
      tests/app/overlay/CourseMapTest.cpp
      tests/app/overlay/DrawnMapTest.cpp
      tests/app/overlay/GlowingWordsTest.cpp
      tests/app/overlay/OverlayTest.cpp
      tests/app/overlay/RaceDisplayTest.cpp
      tests/app/overlay/RaceMapTest.cpp
      tests/app/overlay/StartMessageTest.cpp
      tests/assets/extractor/InstallerTest.cpp
      tests/assets/extractor/archive/CabinetTest.cpp
      tests/assets/extractor/archive/Sha256Test.cpp
      tests/assets/extractor/program/CourseReaderTest.cpp
      tests/assets/extractor/program/IconReaderTest.cpp
      tests/assets/extractor/program/X86InterpreterTest.cpp
      tests/assets/files/DataFolderTest.cpp
      tests/assets/files/FilesTest.cpp
      tests/assets/formats/CourseFileTest.cpp
      tests/assets/formats/GameTextTest.cpp
      tests/assets/formats/MidiFileTest.cpp
      tests/assets/formats/ModelTest.cpp
      tests/assets/formats/PictureTest.cpp
      tests/assets/formats/TextureFilesTest.cpp
      tests/assets/formats/WaveFileTest.cpp
      tests/assets/player/ReplayFileTest.cpp
      tests/assets/player/ReplayFoldersTest.cpp
      tests/assets/player/SaveFileTest.cpp
      tests/assets/player/SaveFilesTest.cpp
      tests/assets/player/SettingsFileTest.cpp
      tests/platform/input/GamepadsTest.cpp
      tests/platform/input/KeyboardTest.cpp
      tests/platform/input/TouchLayoutTest.cpp
      tests/platform/input/TouchesTest.cpp
      tests/platform/screen/ScreenGpuTest.cpp
      tests/platform/screen/ScreenWatchTest.cpp
      tests/render/course/CourseMeshTest.cpp
      tests/render/course/DrawnCourseTest.cpp
      tests/render/course/EffectsTest.cpp
      tests/render/course/HorizonTest.cpp
      tests/render/course/RoadSheetTest.cpp
      tests/render/course/SceneryTest.cpp
      tests/render/course/SearchlightsTest.cpp
      tests/render/course/SkyLightTest.cpp
      tests/render/course/SkyMirrorTest.cpp
      tests/render/course/SkyShadowsTest.cpp
      tests/render/course/SkyTopTest.cpp
      tests/render/gpu/RendererTest.cpp
      tests/render/gpu/SceneTest.cpp
      tests/render/gpu/ShadowMapTest.cpp
    tests/render/gpu/SmearTest.cpp
      tests/render/gpu/ScreenCellsTest.cpp
      tests/render/models/DrawnModelTest.cpp
      tests/render/models/ModelLookTest.cpp
      tests/render/models/ParticleCloudTest.cpp
      tests/render/models/PropModelsTest.cpp
      tests/render/models/SoftShadowTest.cpp
      tests/render/text/TekturFontTest.cpp
      tests/render/text/TextTest.cpp
      tests/render/text/VgaFontTest.cpp
      tests/sound/SoundOutputTest.cpp
      tests/sound/effects/EffectMixerTest.cpp
      tests/sound/music/BankSynthTest.cpp
      tests/sound/music/InstrumentLoudnessTest.cpp
      tests/sound/music/SongPlayerTest.cpp
      tests/viewer/pictures/PictureFileTest.cpp
      tests/viewer/views/CameraAnglesTest.cpp
      tests/viewer/views/CourseViewTest.cpp
      tests/viewer/views/DrawnCountTest.cpp
      tests/viewer/views/ModelViewTest.cpp
      tests/viewer/views/OptionsTest.cpp
      tests/viewer/views/SubjectsTest.cpp
      tests/viewer/views/UsedTexturesTest.cpp
      ${viewerSources}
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
    # scripts/run/android.sh puts it there.
    set(ACE_TEST_FILES /data/local/tmp/acespeeder)
  endif()
  foreach(tests ${testPrograms})
    target_include_directories(${tests} PRIVATE tests tools)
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
