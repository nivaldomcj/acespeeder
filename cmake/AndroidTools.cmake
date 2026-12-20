# What it takes to build for Android, each pinned by its hash, the same on a
# Mac, Linux and Windows, in a folder with its version in its name. Java is
# brought in only where the computer has none of its own.
#
#   cmake -P cmake/AndroidTools.cmake     gets what is missing and lets
#                                         builds with an older compiler go
get_filename_component(cache ${CMAKE_CURRENT_LIST_DIR}/../.cache ABSOLUTE)
set(androidTools ${cache}/tools/android)
set(ACE_ANDROID_NDK ${androidTools}/ndk-r30)
set(ACE_ANDROID_BUILD_TOOLS ${androidTools}/build-tools-37)
set(ACE_ANDROID_PLATFORM ${androidTools}/platform-37.2)
set(ACE_ANDROID_PLATFORM_TOOLS ${androidTools}/platform-tools-37.0.3)
set(ACE_ANDROID_JAVA ${androidTools}/java-21.0.13.1)

# Puts the one folder in an archive in its place under another name, when it
# is whole.
function(ace_get_android_tool folder url hash megabytes)
  if(EXISTS ${folder})
    return()
  endif()
  if(NOT EXISTS ${androidTools}/license-accepted)
    message(FATAL_ERROR
      "Building for Android needs your yes to Google's license first: "
      "run ./build.sh --android (on Windows build.cmd -Android)"
    )
  endif()
  cmake_path(GET url FILENAME file)
  message(STATUS "Getting ${file} (${megabytes} MB)")
  file(DOWNLOAD ${url} ${cache}/downloads/${file}
    EXPECTED_HASH ${hash} INACTIVITY_TIMEOUT 60 STATUS status
  )
  list(POP_FRONT status code)
  if(NOT code EQUAL 0)
    file(REMOVE ${cache}/downloads/${file})
    message(FATAL_ERROR "${file} could not be downloaded (${status}); "
      "run this again later"
    )
  endif()
  set(new ${folder}.new)
  file(REMOVE_RECURSE ${new})
  file(ARCHIVE_EXTRACT INPUT ${cache}/downloads/${file} DESTINATION ${new})
  file(GLOB unpacked ${new}/*)
  file(RENAME ${unpacked} ${folder})
  file(REMOVE_RECURSE ${new})
  # The download is not needed again.
  file(REMOVE ${cache}/downloads/${file})
endfunction()

cmake_host_system_information(RESULT processor QUERY OS_PLATFORM)
set(google https://dl.google.com/android/repository)
# Phones are reached with platform-tools, which only PutOnPhones.cmake gets.
if(CMAKE_HOST_WIN32)
  ace_get_android_tool(${ACE_ANDROID_NDK}
    ${google}/android-ndk-r30-windows.zip
    SHA1=9bf167a1985fa7d4a036186b78f702eab9179408 728)
  ace_get_android_tool(${ACE_ANDROID_BUILD_TOOLS}
    ${google}/build-tools_r37_windows.zip
    SHA1=e9c97e26b5b5678002e9d3fed632c841ae62d99f 63)
  set(platformTools ${google}/platform-tools_r37.0.3-win.zip
    SHA1=7fea85bc18d0480bc81d3603952d666f49496e5a 8)
  set(java x64_windows_hotspot_21.0.13.1_2.zip
    SHA256=bbebea1469996b276683c9299c227b294f85c847039c82633218186a4ad4fbf2)
elseif(CMAKE_HOST_APPLE)
  ace_get_android_tool(${ACE_ANDROID_NDK}
    ${google}/android-ndk-r30-darwin.zip
    SHA1=c060be96767eefbb8e0a27796d6f43115fc1a0c4 975)
  ace_get_android_tool(${ACE_ANDROID_BUILD_TOOLS}
    ${google}/build-tools_r37_macosx.zip
    SHA1=eb080751b2b2028eb3604f571027d6f7b3c46321 78)
  set(platformTools ${google}/platform-tools_r37.0.3-darwin.zip
    SHA1=d48920e2650321710b4d15d3acd9e277d59cd55b 16)
  if(processor STREQUAL "arm64")
    set(java aarch64_mac_hotspot_21.0.13.1_2.tar.gz
      SHA256=48067f2b7c958ed104a9d8a5749be7d25220b0a356b4d2d1bcfaab3e16ad0b14)
  else()
    set(java x64_mac_hotspot_21.0.13.1_2.tar.gz
      SHA256=1b5eff1741bb83d32e2e19aade71452bb42e40f047c01d3e178d438304c9a26d)
  endif()
elseif(processor STREQUAL "x86_64")
  ace_get_android_tool(${ACE_ANDROID_NDK}
    ${google}/android-ndk-r30-linux.zip
    SHA1=5107f898313790e449e87eee2183d9a20602dee9 739)
  ace_get_android_tool(${ACE_ANDROID_BUILD_TOOLS}
    ${google}/build-tools_r37_linux.zip
    SHA1=70954e99f4c3d9d46ee70fa32624672fe7cd6ebe 66)
  set(platformTools ${google}/platform-tools_r37.0.3-linux.zip
    SHA1=e1579b288a7ae4e9bc28dedec6a154d78b3c04ed 10)
  set(java x64_linux_hotspot_21.0.13.1_2.tar.gz
    SHA256=bb8a93f9ae6e7a693b2b721e85dbeff26ae1a77447985a8d7afcdd9c7cf6222e)
else()
  message(FATAL_ERROR "Google has its tools for Android only for Linux PCs "
    "with an Intel or AMD processor, not for this one (${processor})"
  )
endif()
ace_get_android_tool(${ACE_ANDROID_PLATFORM}
  ${google}/platform-37.2_r02.zip
  SHA1=d52b3062af96f7c4dfdca5a479cd1db33ae83762 68)

# Java's programs, 17 or newer: java, javac and so on, each in a variable of
# its name. They are the computer's own, or else Eclipse Temurin's.
function(ace_find_java)
  # As CMake writes paths: a backslash at its end would take in what follows.
  cmake_path(SET homes NORMALIZE "$ENV{JAVA_HOME}")
  if(CMAKE_HOST_APPLE)
    execute_process(COMMAND /usr/libexec/java_home -v 17+
      OUTPUT_VARIABLE home OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET
    )
    list(APPEND homes ${home})
  endif()
  find_program(compiler javac NO_CACHE)
  if(compiler)
    file(REAL_PATH ${compiler} compiler)
    cmake_path(GET compiler PARENT_PATH home)
    cmake_path(GET home PARENT_PATH home)
    list(APPEND homes ${home})
  endif()
  list(APPEND homes ${ACE_ANDROID_JAVA} ${ACE_ANDROID_JAVA}/Contents/Home)
  foreach(home IN LISTS homes)
    execute_process(COMMAND ${home}/bin/javac -version
      OUTPUT_VARIABLE version ERROR_QUIET RESULT_VARIABLE result
    )
    if(result EQUAL 0 AND version MATCHES "javac ([0-9]+)"
        AND CMAKE_MATCH_1 GREATER_EQUAL 17)
      foreach(name ${ARGN})
        set(${name} ${home}/bin/${name} PARENT_SCOPE)
      endforeach()
      return()
    endif()
  endforeach()
  if(EXISTS ${ACE_ANDROID_JAVA})
    message(FATAL_ERROR "The Java in ${ACE_ANDROID_JAVA} doesn't run: delete the folder "
      "and run this again"
    )
  endif()
  list(GET java 0 file)
  list(GET java 1 hash)
  string(CONCAT url https://github.com/adoptium/temurin21-binaries/releases/
    download/jdk-21.0.13.1%2B2/OpenJDK21U-jdk_ ${file}
  )
  ace_get_android_tool(${ACE_ANDROID_JAVA} ${url} ${hash} 200)
  ace_find_java(${ARGN})
  foreach(name ${ARGN})
    set(${name} ${${name}} PARENT_SCOPE)
  endforeach()
endfunction()

# Run by itself: everything there is to get.
if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
  ace_find_java(javac)
  # A build can't go on with another version's compiler: it starts anew.
  foreach(preset android android-release)
    get_filename_component(build ${CMAKE_CURRENT_LIST_DIR}/../build/${preset}
      ABSOLUTE
    )
    if(EXISTS ${build}/CMakeCache.txt)
      file(STRINGS ${build}/CMakeCache.txt strip REGEX "^CMAKE_STRIP:")
      string(FIND "${strip}" "${ACE_ANDROID_NDK}/" at)
      if(at EQUAL -1)
        file(REMOVE_RECURSE ${build}/CMakeCache.txt ${build}/CMakeFiles)
      endif()
    endif()
  endforeach()
endif()
