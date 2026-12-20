# Puts an app on every Android phone and tablet that is connected:
#
#   cmake -DAPP=<name.apk> -P PutOnPhones.cmake
cmake_minimum_required(VERSION 3.30)
include(${CMAKE_CURRENT_LIST_DIR}/AndroidTools.cmake)

# The computer's own adb, where there is one: two of them get in each
# other's way.
cmake_path(SET home NORMALIZE "$ENV{HOME}")
cmake_path(SET local NORMALIZE "$ENV{LOCALAPPDATA}")
find_program(adb adb NO_CACHE PATHS
  $ENV{ANDROID_HOME}/platform-tools
  ${home}/Library/Android/sdk/platform-tools
  ${home}/Android/Sdk/platform-tools
  ${local}/Android/Sdk/platform-tools
)
set(isOurs FALSE)
if(NOT adb)
  ace_get_android_tool(${ACE_ANDROID_PLATFORM_TOOLS} ${platformTools})
  set(adb ${ACE_ANDROID_PLATFORM_TOOLS}/adb)
  set(isOurs TRUE)
endif()

# It goes on by itself, so nothing may wait for what it says.
execute_process(COMMAND ${adb} start-server)
# Right after its start it knows of no phone yet, or hasn't greeted it.
foreach(second RANGE 5)
  execute_process(COMMAND ${adb} devices OUTPUT_VARIABLE list)
  # What is wrong with a phone can have a semicolon in it.
  string(REPLACE ";" "," list "${list}")
  string(REGEX MATCHALL "[^\r\n]+\t[^\r\n]+" phones "${list}")
  if(phones AND NOT phones MATCHES "\t(offline|authorizing|connecting)")
    break()
  endif()
  execute_process(COMMAND ${CMAKE_COMMAND} -E sleep 1)
endforeach()

set(failed FALSE)
set(isAlone TRUE)
foreach(phone IN LISTS phones)
  string(REGEX MATCH "^([^\t]+)\t(.+)$" phone "${phone}")
  set(id ${CMAKE_MATCH_1})
  set(state ${CMAKE_MATCH_2})
  set(isAlone FALSE)
  if(NOT state STREQUAL "device")
    set(failed TRUE)
    if(state STREQUAL "unauthorized")
      set(state "unlock it, allow this computer and run this again")
    endif()
    message(NOTICE "build: the phone ${id} can't be reached: ${state}")
    continue()
  endif()
  execute_process(COMMAND ${adb} -s ${id} shell getprop ro.product.model
    OUTPUT_VARIABLE name OUTPUT_STRIP_TRAILING_WHITESPACE
  )
  execute_process(COMMAND ${adb} -s ${id} install -r ${APP}
    RESULT_VARIABLE result OUTPUT_VARIABLE said ERROR_VARIABLE said
  )
  if(result EQUAL 0)
    message(NOTICE "Done: AceSpeeder is on ${name}.")
    continue()
  endif()
  set(failed TRUE)
  if(said MATCHES "INSTALL_FAILED_UPDATE_INCOMPATIBLE")
    string(CONCAT said "it has the game from another computer. Delete that "
      "one first; its saved game goes with it"
    )
  elseif(said MATCHES "INSTALL_FAILED_OLDER_SDK")
    set(said "the game needs Android 10 or newer")
  elseif(said MATCHES "INSTALL_FAILED_NO_MATCHING_ABIS")
    set(said "the game needs a 64-bit ARM processor")
  elseif(said MATCHES "INSTALL_FAILED_USER_RESTRICTED")
    set(said "allow installing over USB in its developer options")
  endif()
  string(STRIP "${said}" said)
  message(NOTICE "build: ${name} did not take the game: ${said}")
endforeach()

if(isOurs)
  # Nothing of ours stays running.
  execute_process(COMMAND ${adb} kill-server)
endif()
if(isAlone)
  message(NOTICE "No phone or tablet is connected: connect one with USB "
    "debugging on and run this again (README.md)."
  )
endif()
if(failed)
  message(FATAL_ERROR "not every phone has the game")
endif()
