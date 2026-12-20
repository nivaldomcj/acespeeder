# Shows the license of Google's tools for Android, as Google has it now:
#
#   cmake -P ShowAndroidLicense.cmake
cmake_minimum_required(VERSION 3.30)
get_filename_component(folder ${CMAKE_CURRENT_LIST_DIR}/../.cache/downloads
  ABSOLUTE
)
set(list ${folder}/android-repository.xml)
file(DOWNLOAD https://dl.google.com/android/repository/repository2-3.xml
  ${list} TLS_VERIFY ON INACTIVITY_TIMEOUT 30 STATUS status
)
list(POP_FRONT status code)
if(NOT code EQUAL 0)
  message(FATAL_ERROR "Google's license could not be downloaded (${status}); "
    "run this again later"
  )
endif()

file(READ ${list} text)
file(REMOVE ${list})
set(start "<license id=\"android-sdk-license\" type=\"text\">")
string(FIND "${text}" "${start}" at)
if(at EQUAL -1)
  message(FATAL_ERROR "Google's license is not where we know it")
endif()
string(LENGTH "${start}" length)
math(EXPR at "${at} + ${length}")
string(SUBSTRING "${text}" ${at} -1 text)
string(FIND "${text}" "</license>" end)
string(SUBSTRING "${text}" 0 ${end} text)
string(REPLACE "&lt;" "<" text "${text}")
string(REPLACE "&gt;" ">" text "${text}")
string(REPLACE "&quot;" "\"" text "${text}")
string(REPLACE "&amp;" "&" text "${text}")
file(WRITE ${folder}/android-license.txt "${text}\n")
execute_process(
  COMMAND ${CMAKE_COMMAND} -E cat ${folder}/android-license.txt
)
