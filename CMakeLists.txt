cmake_minimum_required(VERSION 3.20)
project(VulkanPathtracer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find packages
find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)

# Find Assimp manually since homebrew puts it in a non-standard location
set(CMAKE_PREFIX_PATH "/opt/homebrew" ${CMAKE_PREFIX_PATH})
find_package(assimp REQUIRED)

# Add nlohmann/json for JSON parsing (may not be needed with Assimp)
include(FetchContent)
FetchContent_Declare(
    json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)
FetchContent_MakeAvailable(json)

# STB for image writing
FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG master
)
FetchContent_MakeAvailable(stb)

# REMOVED: Compute pipeline executable (pathtracer) - only using graphics pipeline now

add_executable(pathtracer_realtime
    src/realtime_main.cpp
    src/realtime_pathtracer.cpp
    src/vulkan_context.cpp
    src/simple_scene.cpp
    src/obj_loader.cpp
    src/glb_loader.cpp
    src/image_writer.cpp
    src/bvh.cpp
)

add_executable(pathtracer_graphics
    src/graphics_main.cpp
    src/graphics_pathtracer.cpp
    src/vulkan_context.cpp
    src/simple_scene.cpp
    src/obj_loader.cpp
    src/glb_loader.cpp
    src/image_writer.cpp
    src/bvh.cpp
)

# REMOVED: pathtracer target include directories and link libraries (compute pipeline removed)

target_include_directories(pathtracer_realtime PRIVATE
    ${Vulkan_INCLUDE_DIRS}
    ${stb_SOURCE_DIR}
    src/
)

target_link_libraries(pathtracer_realtime
    ${Vulkan_LIBRARIES}
    assimp::assimp
    glfw
    nlohmann_json::nlohmann_json
)

target_include_directories(pathtracer_graphics PRIVATE
    ${Vulkan_INCLUDE_DIRS}
    ${stb_SOURCE_DIR}
    src/
)

target_link_libraries(pathtracer_graphics
    ${Vulkan_LIBRARIES}
    assimp::assimp
    glfw
    nlohmann_json::nlohmann_json
)

# Compile shaders
find_program(GLSLC glslc HINTS ${Vulkan_INCLUDE_DIRS}/../bin)

set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(SHADER_BINARY_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)

file(MAKE_DIRECTORY ${SHADER_BINARY_DIR})

# REMOVED: Compute shader compilation - only using graphics pipeline shaders now

add_custom_command(
    OUTPUT ${SHADER_BINARY_DIR}/realtime.vert.spv
    COMMAND ${GLSLC} -fshader-stage=vertex ${SHADER_DIR}/realtime.vert -o ${SHADER_BINARY_DIR}/realtime.vert.spv
    DEPENDS ${SHADER_DIR}/realtime.vert
    COMMENT "Compiling realtime vertex shader"
)

add_custom_command(
    OUTPUT ${SHADER_BINARY_DIR}/realtime.frag.spv
    COMMAND ${GLSLC} -fshader-stage=fragment ${SHADER_DIR}/realtime.frag -o ${SHADER_BINARY_DIR}/realtime.frag.spv
    DEPENDS ${SHADER_DIR}/realtime.frag
    COMMENT "Compiling realtime fragment shader"
)

add_custom_target(compile_shaders ALL DEPENDS 
    ${SHADER_BINARY_DIR}/realtime.vert.spv
    ${SHADER_BINARY_DIR}/realtime.frag.spv
)
# REMOVED: pathtracer dependency - compute pipeline removed
add_dependencies(pathtracer_realtime compile_shaders)
add_dependencies(pathtracer_graphics compile_shaders)

# Test scene was removed 