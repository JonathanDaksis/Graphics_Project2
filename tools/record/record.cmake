# Recording tool (not the game): hospital_record plays a demo script through the game and
# records it. Included from CMakeLists.txt with OPTIONAL, so the game builds without this folder.
add_executable(hospital_record
  ${CMAKE_SOURCE_DIR}/tools/record/record_main.cpp
  ${CMAKE_SOURCE_DIR}/external/glad/src/glad.c
  ${CMAKE_SOURCE_DIR}/external/miniaudio/miniaudio.c
)
target_include_directories(hospital_record PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/tools/record
  ${CMAKE_SOURCE_DIR}/external/glad/include ${CMAKE_SOURCE_DIR}/external/miniaudio ${CMAKE_SOURCE_DIR}/external/stb)
target_link_libraries(hospital_record PRIVATE glfw glm_headers scene2 model_loader assimp::assimp)
target_compile_definitions(hospital_record PRIVATE PROJECT_ROOT="${CMAKE_SOURCE_DIR}")
if(MINGW)
  target_link_options(hospital_record PRIVATE -static)
endif()
if(WIN32)
  target_link_libraries(hospital_record PRIVATE opengl32)
endif()
