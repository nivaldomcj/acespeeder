# Compiler settings for our own targets, never for the fetched libraries.
add_library(ace_options INTERFACE)

target_compile_options(ace_options INTERFACE
  -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
  # No fused multiply-add: the same float results on every platform.
  -ffp-contract=off
)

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
