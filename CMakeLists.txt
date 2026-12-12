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
  # The zip holds one glm/ folder and CMake strips it when extracting, so extract into
  # .../glm/glm ourselves; then #include <glm/glm.hpp> works with .../glm on the include path.
  SOURCE_DIR ${FETCHCONTENT_BASE_DIR}/glm/glm
)
FetchContent_MakeAvailable(glm)
add_library(glm_headers INTERFACE)
target_include_directories(glm_headers INTERFACE ${FETCHCONTENT_BASE_DIR}/glm)

# ---- Assimp: loads .obj / .fbx / .gltf models (Member C) ----
# Built as a static library with only the importers we use, so the first build stays
# reasonably quick (it still takes a few minutes, once). The zip is big: drop it in deps-cache/.
dep_url(ASSIMP_URL assimp-6.0.2.zip https://github.com/assimp/assimp/archive/refs/tags/v6.0.2.zip)
FetchContent_Declare(
  assimp
  URL ${ASSIMP_URL}
  URL_HASH SHA256=699b455b92ce2b6b39aa06a957e59f9d83e8652c8b51364e811660a4acb9ee49
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
set(ASSIMP_NO_EXPORT ON CACHE BOOL "" FORCE)
set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INJECT_DEBUG_POSTFIX OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)   # bundled zlib, no system dependency
set(ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
foreach(fmt OBJ FBX GLTF)
  set(ASSIMP_BUILD_${fmt}_IMPORTER ON CACHE BOOL "" FORCE)
endforeach()
FetchContent_MakeAvailable(assimp)

# ---- Member B sandbox: test shaders and lights without waiting for main.cpp ----
add_executable(b_sandbox
  sandbox/b_main.cpp
  external/glad/src/glad.c
  external/miniaudio/miniaudio.c   # sound (MP3 playback)
)

target_include_directories(b_sandbox PRIVATE
  src
  external/glad/include
  external/miniaudio
  external/stb
)

# model_loader: Scene 1's lab4 loader takes stb_image from it (compiled once, in Texture.cpp).
target_link_libraries(b_sandbox PRIVATE glfw glm_headers assimp::assimp model_loader)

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

# ---- Model + texture loader (Member C) ----
# Any target that draws models links this: target_link_libraries(<target> PRIVATE model_loader)
# It uses OpenGL through glad, so that target must also compile external/glad/src/glad.c.
add_library(model_loader STATIC
  src/model/Mesh.cpp
  src/model/Model.cpp
  src/model/Texture.cpp
)
target_include_directories(model_loader PUBLIC src external/glad/include external/stb)
target_link_libraries(model_loader PUBLIC glm_headers PRIVATE assimp::assimp)

# ---- Member C sandbox: test model loading without waiting for main.cpp ----
add_executable(c_sandbox
  sandbox/c_main.cpp
  external/glad/src/glad.c
)

target_include_directories(c_sandbox PRIVATE
  src
  external/glad/include
  external/stb
)

target_link_libraries(c_sandbox PRIVATE glfw glm_headers model_loader)

target_compile_definitions(c_sandbox PRIVATE PROJECT_ROOT="${CMAKE_SOURCE_DIR}")

if(MINGW)
  target_link_options(c_sandbox PRIVATE -static)
endif()

if(WIN32)
  target_link_libraries(c_sandbox PRIVATE opengl32)
elseif(APPLE)
  target_link_libraries(c_sandbox PRIVATE "-framework OpenGL")
else()
  target_link_libraries(c_sandbox PRIVATE GL dl pthread)
endif()

# ---- Scene 2: the Morgue (Member C) ----
# The game links this: target_link_libraries(<target> PRIVATE scene2)
add_library(scene2 STATIC
  src/scenes/scene2/Scene2Morgue.cpp
  src/scenes/scene2/MorgueObjects.cpp
)
target_include_directories(scene2 PUBLIC src)
target_link_libraries(scene2 PUBLIC model_loader)
target_compile_definitions(scene2 PRIVATE PROJECT_ROOT="${CMAKE_SOURCE_DIR}")

# ---- Member C scene sandbox: walk through the Morgue and try its interactions ----
add_executable(c_scene
  sandbox/c_scene.cpp
  external/glad/src/glad.c
  external/miniaudio/miniaudio.c   # sound (Scene2Sounds)
)
target_include_directories(c_scene PRIVATE external/miniaudio)
target_link_libraries(c_scene PRIVATE glfw glm_headers scene2)
target_compile_definitions(c_scene PRIVATE PROJECT_ROOT="${CMAKE_SOURCE_DIR}")
if(MINGW)
  target_link_options(c_scene PRIVATE -static)
endif()
if(WIN32)
  target_link_libraries(c_scene PRIVATE opengl32)
elseif(APPLE)
  target_link_libraries(c_scene PRIVATE "-framework OpenGL")
else()
  target_link_libraries(c_scene PRIVATE GL dl pthread)
endif()

# ---- The game (Member A): both scenes, player, cameras, interactions ----
add_executable(hospital
  src/main.cpp
  external/glad/src/glad.c
  external/miniaudio/miniaudio.c   # sound
)
target_include_directories(hospital PRIVATE src external/glad/include external/miniaudio external/stb)
target_link_libraries(hospital PRIVATE glfw glm_headers scene2 model_loader assimp::assimp)
target_compile_definitions(hospital PRIVATE PROJECT_ROOT="${CMAKE_SOURCE_DIR}")
if(MINGW)
  target_link_options(hospital PRIVATE -static)
endif()
if(WIN32)
  target_link_libraries(hospital PRIVATE opengl32)
elseif(APPLE)
  target_link_libraries(hospital PRIVATE "-framework OpenGL")
else()
  target_link_libraries(hospital PRIVATE GL dl pthread)
endif()

# Optional recording tool (tools/record/): not part of the game; skipped if the folder is absent.
include(${CMAKE_SOURCE_DIR}/tools/record/record.cmake OPTIONAL)
