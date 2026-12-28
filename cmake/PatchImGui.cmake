# What we change in Dear ImGui's source, after it is unpacked: its pipeline
# asks for depth that isn't clipped, which only some graphics processors can
# do, so our Gpu doesn't ask for it and SDL refuses the pipeline. Everything
# ImGui draws lies at depth 0, where nothing is ever clipped. The line must be
# there exactly once, or changed already: with another ImGui this stops the
# build, and somebody has to look whether the change is still needed.
#
#   cmake -P PatchImGui.cmake    in ImGui's folder
cmake_minimum_required(VERSION 3.28)

set(file backends/imgui_impl_sdlgpu3.cpp)
set(old "rasterizer_state.enable_depth_clip = false")
set(new "rasterizer_state.enable_depth_clip = true")
file(READ ${file} text)
string(REGEX MATCHALL "${old}" places "${text}")
list(LENGTH places count)
if(count EQUAL 1)
  string(REPLACE "${old}" "${new}" text "${text}")
  file(WRITE ${file} "${text}")
elseif(NOT count EQUAL 0 OR NOT text MATCHES "${new}")
  message(FATAL_ERROR
    "Dear ImGui has changed: ${file} has ${count} times, not once:\n${old}"
  )
endif()
