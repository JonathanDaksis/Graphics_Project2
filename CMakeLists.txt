cmake_minimum_required(VERSION 3.16)
project(AbandonedHospital LANGUAGES C CXX)   # C because glad.c is a C file

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# Dependencies come as small release zips (much faster than a git clone).
# If the zip is already in deps-cache/ (not in git), it is used instead of downloading.
# Handy on a slow connection: download the zip once by hand and drop it there.
function(dep_url out file web)
  if(EXISTS "${CMAKE_SOURCE_DIR}/deps-cache/${file}")
    set(${out} "${CMAKE_SOURCE_DIR}/deps-cache/${file}" PARENT_SCOPE)
  else()
    set(${out} "${web}" PARENT_SCOPE)
  endif()
endfunction()

# ---- GLFW: window + keyboard/mouse input ----
dep_url(GLFW_URL glfw-3.4.zip https://github.com/glfw/glfw/releases/download/3.4/glfw-3.4.zip)
FetchContent_Declare(
  glfw
  URL ${GLFW_URL}
  URL_HASH SHA256=b5ec004b2712fd08e8861dc271428f048775200a2df719ccf575143ba749a3e9
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glfw)

# ---- GLM: vectors and matrices (header only, so we just point at the folder) ----
dep_url(GLM_URL glm-1.0.1-light.zip https://github.com/g-truc/glm/releases/download/1.0.1/glm-1.0.1-light.zip)
FetchContent_Declare(
  glm
  URL ${GLM_URL}
  URL_HASH SHA256=9a995de4da09723bd33ef194e6b79818950e5a8f2e154792f02e4615277cfb8d
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  # Unpack into .../glm-src/glm so that #include <glm/glm.hpp> works.
  SOURCE_DIR ${CMAKE_BINARY_DIR}/_deps/glm-src/glm
  # Headers only: don't build GLM's own CMake project.
  SOURCE_SUBDIR do-not-build
)
FetchContent_MakeAvailable(glm)
add_library(glm_headers INTERFACE)
target_include_directories(glm_headers INTERFACE ${CMAKE_BINARY_DIR}/_deps/glm-src)

# ---- Assimp: loads .obj / .fbx / .gltf models ----
# Static library with only the importers we use, so it builds faster
# (settings follow the CameraTransformVisualization CMakeLists).
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
set(ASSIMP_NO_EXPORT ON CACHE BOOL "" FORCE)
set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INJECT_DEBUG_POSTFIX OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
foreach(fmt OBJ FBX GLTF)
  set(ASSIMP_BUILD_${fmt}_IMPORTER ON CACHE BOOL "" FORCE)
endforeach()
dep_url(ASSIMP_URL assimp-6.0.2.zip https://github.com/assimp/assimp/archive/refs/tags/v6.0.2.zip)
FetchContent_Declare(
  assimp
  URL ${ASSIMP_URL}
  URL_HASH SHA256=699b455b92ce2b6b39aa06a957e59f9d83e8652c8b51364e811660a4acb9ee49
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(assimp)

# ---- Member B sandbox: test shaders and lights without waiting for main.cpp ----
add_executable(b_sandbox
  sandbox/b_main.cpp
  external/glad/src/glad.c
)

target_include_directories(b_sandbox PRIVATE
  src
  sandbox   # for lab4/model.h, the stand-in model loader
  external/glad/include
  external/stb
)

target_link_libraries(b_sandbox PRIVATE glfw glm_headers assimp::assimp)

# Lets the code find shaders/ and assets/ no matter which folder it runs from.
target_compile_definitions(b_sandbox PRIVATE PROJECT_ROOT="${CMAKE_SOURCE_DIR}")

# MinGW/GCC: put the C++ runtime inside the .exe so it runs without extra DLLs.
if(MINGW)
  target_link_options(b_sandbox PRIVATE -static)
endif()

if(WIN32)
  target_link_libraries(b_sandbox PRIVATE opengl32)
elseif(APPLE)
  target_link_libraries(b_sandbox PRIVATE "-framework OpenGL")
else()
  target_link_libraries(b_sandbox PRIVATE GL dl pthread)
endif()
