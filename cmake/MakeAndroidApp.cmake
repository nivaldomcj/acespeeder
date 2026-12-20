# Makes an app for Android out of a library, with Google's tools and Java
# alone, the same on a Mac, Linux and Windows:
#
#   cmake -DLIBRARY=<libmain.so> -DSTRIP=<llvm-strip> -DSDL_JAVA=<folder>
#     -DJAVA=<our .java> -DMANIFEST=<AndroidManifest.xml> [-DRESOURCES=<res>]
#     [-DICON=<res with the icon>] [-DDATA=<the game's data>]
#     -DWORK=<folder> -DAPP=<name.apk>
#     -P MakeAndroidApp.cmake
cmake_minimum_required(VERSION 3.30)
include(${CMAKE_CURRENT_LIST_DIR}/AndroidTools.cmake)
ace_find_java(java javac jar keytool)

# Android 10 and newer, made for 17.
set(OLDEST 29)
set(NEWEST 37)
set(platform ${ACE_ANDROID_PLATFORM}/android.jar)
set(tools ${ACE_ANDROID_BUILD_TOOLS})

# Runs a program; what it says is shown only when it fails.
function(run what)
  execute_process(COMMAND ${ARGN} WORKING_DIRECTORY ${WORK}
    RESULT_VARIABLE result OUTPUT_VARIABLE said ERROR_VARIABLE said
  )
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "${what} failed:\n${said}")
  endif()
endfunction()

file(REMOVE_RECURSE ${WORK})
file(MAKE_DIRECTORY ${WORK}/classes ${WORK}/app/lib/arm64-v8a)

file(GLOB_RECURSE sources ${SDL_JAVA}/*.java)
run("Compiling the Java part" ${javac} -nowarn --release 11 -encoding UTF-8
  -classpath ${platform} -d classes ${sources} ${JAVA}
)
run("Packing the Java part" ${jar} --create --file classes.jar -C classes .)
run("Making the Java part fit for Android"
  ${java} -cp ${tools}/lib/d8.jar com.android.tools.r8.D8 --release
  --min-api ${OLDEST} --lib ${platform} --output app classes.jar
)

set(link ${tools}/aapt2 link -o app.zip -I ${platform} --manifest ${MANIFEST}
  --min-sdk-version ${OLDEST} --target-sdk-version ${NEWEST}
)
if(RESOURCES)
  run("Reading the resources"
    ${tools}/aapt2 compile --dir ${RESOURCES} -o resources.zip
  )
  list(APPEND link resources.zip)
endif()
if(ICON)
  run("Reading the icon" ${tools}/aapt2 compile --dir ${ICON} -o icon.zip)
  # Over what the app has for the same names.
  list(APPEND link --auto-add-overlay -R icon.zip)
endif()
run("Putting the app together" ${link})

run("Making the library small"
  ${STRIP} --strip-unneeded -o app/lib/arm64-v8a/libmain.so ${LIBRARY}
)
if(DATA)
  file(MAKE_DIRECTORY ${WORK}/assets)
  file(COPY ${DATA}/ DESTINATION ${WORK}/assets/data)
  # Not by aapt2: on Windows it writes paths that Android doesn't find.
  run("Adding the game's data" ${jar} --update --file app.zip --no-manifest
    assets
  )
endif()
# Not compressed and on pages of 16 KB, as newer phones have them: so Android
# uses the library where it lies.
run("Adding the programs" ${jar} --update --file app.zip --no-compress
  --no-manifest -C app classes.dex -C app lib
)
run("Placing the files" ${tools}/zipalign -f -P 16 4 app.zip aligned.apk)

# The key every Android developer's computer has, made when it is missing.
# A phone takes a new version of the game only with the same key, so it has
# to outlive this folder.
cmake_path(SET home "$ENV{HOME}")
if(CMAKE_HOST_WIN32)
  cmake_path(SET home "$ENV{USERPROFILE}")
endif()
set(key ${home}/.android/debug.keystore)
if(NOT EXISTS ${key})
  file(MAKE_DIRECTORY ${home}/.android)
  run("Making a key" ${keytool} -genkeypair -keystore ${key} -storepass android
    -keypass android -alias androiddebugkey -keyalg RSA -keysize 2048
    -validity 10950 -dname "CN=Android Debug,O=Android,C=US"
  )
endif()
run("Signing the app" ${java} -jar ${tools}/lib/apksigner.jar sign
  --ks ${key} --ks-pass pass:android --out signed.apk aligned.apk
)
file(RENAME ${WORK}/signed.apk ${APP})
