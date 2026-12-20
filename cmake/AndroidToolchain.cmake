# Builds for Android with Google's NDK: Clang with all it needs. With what
# makes an app out of the programs it is downloaded once, pinned to a release
# and its hash, into .cache, the same on a Mac, Linux and Windows.
#
# Google wants a yes to its license first: build.sh --android and
# build.cmd -Android ask for it.
include(${CMAKE_CURRENT_LIST_DIR}/AndroidTools.cmake)

set(ANDROID_ABI arm64-v8a)
# Android 10: what the game needs is there from then on.
set(ANDROID_PLATFORM android-29)
set(ANDROID_STL c++_static)
include(${ACE_ANDROID_NDK}/build/cmake/android.toolchain.cmake)
