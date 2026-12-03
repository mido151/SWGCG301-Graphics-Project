cmake_minimum_required(VERSION 3.10) # Define the minimum cmake version that can run this file.
project(SWGCG301-Graphics-Project VERSION 0.1.0) # Define a name & a version for our project. This is unrelated to the executable that we will define later.

# Tell cmake that we want to use C++ 20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)        # Don't build Documentation
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)       # Don't build Tests
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)    # Don't build Examples
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)           # Don't build Installation Information
set(GLFW_USE_HYBRID_HPG ON CACHE BOOL "" FORCE)     # Add variables to use High Performance Graphics Card if available
# This tells cmake to include GLFW's cmake file into our cmake project.
# By doing so, the "glfw" library target will be defined, and we will be able to link it to our executable.
add_subdirectory(vendor/glfw EXCLUDE_FROM_ALL)

# The source files of our executable (glad's gl.c is the OpenGL function loader).
set(SOURCES
    main.cpp
    ShaderLoader.cpp
    ShaderLoader.h
    vendor/glad/src/gl.c
    vendor/stb/stb_image.cpp
    vendor/tinyobjloader/tiny_obj_loader.cpp
    Rendering/Framebuffer.cpp
    Rendering/Framebuffer.h
    Rendering/FullscreenTriangle.cpp
    Rendering/FullscreenTriangle.h
    Shapes/shapes.cpp
    Shapes/shapes.h
    Shapes/TriangleShape.cpp
    Shapes/TriangleShape.h
    Shapes/HexagonShape.cpp
    Shapes/HexagonShape.h
    Shapes/StarShape.cpp
    Shapes/StarShape.h
    Shapes/HeartShape.cpp
    Shapes/HeartShape.h
    Shapes/SmileyFace.cpp
    Shapes/SmileyFace.h
)
add_executable(SWGCG301-Graphics-Project ${SOURCES})

# This tells the compiler where to find the header files for GLFW and glad.
target_include_directories(SWGCG301-Graphics-Project PRIVATE
   vendor/glfw/include
   vendor/glad/include
   vendor/stb
   vendor/tinyobjloader
   vendor/glm
)
# This tells the linker to link the GLFW library to our executable.
target_link_libraries(SWGCG301-Graphics-Project PRIVATE glfw)
# Compilers on windows don't like the fopen function, so we disable the c-runtime security warnings
# This is like adding #define _CRT_SECURE_NO_WARNINGS at the start of each file
target_compile_definitions(SWGCG301-Graphics-Project PRIVATE _CRT_SECURE_NO_WARNINGS)

# Copy the shaders next to the executable after every build, because the program loads them
# with the relative path "./shaders/...". Run the executable from the folder it is built in.
add_custom_command(TARGET SWGCG301-Graphics-Project POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/shaders"
    "$<TARGET_FILE_DIR:SWGCG301-Graphics-Project>/shaders"
)

# Phase 2 - engine library (Nour): shaders, textures, samplers, meshes, asset loader, sky, config.
add_library(engine STATIC
    vendor/glad/src/gl.c
    vendor/stb/stb_image.cpp                    # Hesham's: compiles stb_image once
    vendor/tinyobjloader/tiny_obj_loader.cpp    # Hesham's: compiles tinyobjloader once
    engine/common/errors.cpp
    engine/diagnostics/gl-debug.cpp
    engine/app/app-config.cpp
    engine/shader/shader.cpp
    engine/texture/texture-utils.cpp
    engine/texture/sampler.cpp
    engine/mesh/mesh-utils.cpp
    engine/sky/sky.cpp
    engine/asset-loader.cpp
    Rendering/Framebuffer.cpp                   # Hesham's: post-processing framebuffer
    Rendering/FullscreenTriangle.cpp            # Hesham's: fullscreen triangle for post-processing
    engine/ecs/transform.cpp                    # Mohamed: ECS core (tasks 14-19)
    engine/ecs/entity.cpp
    engine/ecs/world.cpp
    engine/ecs/component-factory.cpp
)
# PUBLIC: anything that links to "engine" also gets these include folders and glfw.
target_include_directories(engine PUBLIC
    vendor/glfw/include
    vendor/glad/include
    vendor/glm          # GLM (math)
    vendor/json         # nlohmann/json (scene files)
    vendor/stb          # stb_image (textures)
    vendor/tinyobjloader  # tinyobjloader (OBJ models)
)
target_link_libraries(engine PUBLIC glfw)
target_compile_definitions(engine PUBLIC _CRT_SECURE_NO_WARNINGS)

# Nour's standalone test of the assets + sky (works before the ECS/renderer are merged).
add_executable(nour_demo demos/nour-assets-demo.cpp)
target_link_libraries(nour_demo PRIVATE engine)

# Task 97 - copy assets/ and config/ next to the exe after every build. Together with
# our::goToExecutableFolder() this makes the exe work from any working directory.
# To use it for another exe, call: copy_game_data(<target name>)
function(copy_game_data TARGET_NAME)
    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:${TARGET_NAME}>/assets"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/config" "$<TARGET_FILE_DIR:${TARGET_NAME}>/config"
        COMMENT "Copying assets/ and config/ next to ${TARGET_NAME}"
    )
endfunction()
copy_game_data(nour_demo)

# Mohamed's ECS tests (no window needed): build and run ecs_test after changing engine/ecs/.
add_executable(ecs_test tests/ecs-test.cpp)
target_link_libraries(ecs_test PRIVATE engine)