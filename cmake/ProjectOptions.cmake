# Compiler settings for our own targets, never for the fetched libraries.
add_library(ace_options INTERFACE)

target_compile_options(ace_options INTERFACE
  -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
  # No fused multiply-add: the same float results on every platform.
  -ffp-contract=off
)

# LLVM's Clang also names the fields that are left to their defaults on
# purpose; Apple's doesn't. Before version 19 that is one warning with those
# that are forgotten.
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 19)
    target_compile_options(ace_options INTERFACE
      -Wno-missing-field-initializers
    )
  else()
    target_compile_options(ace_options INTERFACE
      -Wno-missing-designated-field-initializers
    )
  endif()
endif()

if(ACE_WERROR)
  target_compile_options(ace_options INTERFACE -Werror)
endif()

if(ACE_SANITIZE)
  target_compile_options(ace_options INTERFACE
    -fsanitize=address,undefined
    -fno-sanitize-recover=undefined
    -fno-omit-frame-pointer
  )
  target_link_options(ace_options INTERFACE -fsanitize=address,undefined)
endif()
