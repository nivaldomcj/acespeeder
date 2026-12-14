# Third-party libraries, each pinned to a release and its SHA-256.
include(FetchContent)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON)

# Downloads a pinned archive into .cache/downloads, shared by every build
# folder, and declares it. A cached file with the right hash is not fetched
# again, so builds work offline; a partial or damaged one is replaced.
function(ace_declare_archive name file url sha256)
  set(archive ${CMAKE_SOURCE_DIR}/.cache/downloads/${file})
  file(DOWNLOAD ${url} ${archive} EXPECTED_HASH SHA256=${sha256})
  FetchContent_Declare(${name}
    URL ${archive}
    URL_HASH SHA256=${sha256}
    SYSTEM
    EXCLUDE_FROM_ALL
  )
endfunction()

set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)
set(SDL_TESTS OFF)
set(SDL_EXAMPLES OFF)
set(SDL_INSTALL OFF)
ace_declare_archive(SDL3 SDL3-3.4.22.tar.gz
  https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
  60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
)
FetchContent_MakeAvailable(SDL3)

if(ACE_TESTS)
  ace_declare_archive(Catch2 Catch2-3.16.1.tar.gz
    https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.tar.gz
    d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d
  )
  FetchContent_MakeAvailable(Catch2)
  list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif()
