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

# ---- Phase 1 program (five 2D shapes), kept as its own target: phase1_shapes ----
set(PHASE1_SOURCES
    phase1/main.cpp
    phase1/ShaderLoader.cpp
    phase1/Shapes/shapes.cpp
    phase1/Shapes/TriangleShape.cpp
    phase1/Shapes/HexagonShape.cpp
    phase1/Shapes/StarShape.cpp
    phase1/Shapes/HeartShape.cpp
    phase1/Shapes/SmileyFace.cpp
    vendor/glad/src/gl.c
)
add_executable(phase1_shapes ${PHASE1_SOURCES})
target_include_directories(phase1_shapes PRIVATE vendor/glfw/include vendor/glad/include)
target_link_libraries(phase1_shapes PRIVATE glfw)
target_compile_definitions(phase1_shapes PRIVATE _CRT_SECURE_NO_WARNINGS)
# Phase 1 loads "./shaders/main.vert", so copy its shaders next to its exe.
add_custom_command(TARGET phase1_shapes POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/phase1/shaders"
    "$<TARGET_FILE_DIR:phase1_shapes>/shaders"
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
    engine/app/application.cpp                  # Mohamed: application, game loop, scene loading (tasks 63-65)
    engine/app/input.cpp
    engine/material/pipeline-state.cpp          # Rahma: pipeline state and materials (tasks 29-35)
    engine/material/material.cpp
    engine/components/camera.cpp                # minimal Camera / Mesh Renderer so the renderer can be tested (Hesham owns them, tasks 36-38)
    engine/components/free-camera-controller.cpp # Hesham: free-camera controller configuration (task 39)
    engine/components/movement.cpp               # Hesham: optional generic movement helper (task 40)
    engine/systems/free-camera-controller-system.cpp # Hesham: mouse look (task 59)
    engine/systems/movement-system.cpp            # Hesham: optional generic movement helper (task 40)
    engine/components/mesh-renderer.cpp
    engine/components/light.cpp                 # Phase 3: Light component (H1)
    engine/components/collider.cpp              # Phase 3: collision (H3)
    engine/systems/collision-system.cpp
    engine/components/collectible.cpp           # Phase 3: game rules (M2, M3)
    engine/systems/game-system.cpp
    engine/renderer/forward-renderer.cpp        # Rahma: forward renderer (tasks 41-48)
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
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/shaders" "$<TARGET_FILE_DIR:${TARGET_NAME}>/shaders"
        COMMENT "Copying assets/, config/ and shaders/ next to ${TARGET_NAME}"
    )
endfunction()
copy_game_data(nour_demo)

# Nour's Phase 3 test (N1-N4): lit shader, five maps, rock/tree models. Sends the lit uniforms by
# hand, so it works before the lit material and lights in the renderer are merged.
add_executable(nour_lighting_demo demos/nour-lighting-demo.cpp)
target_link_libraries(nour_lighting_demo PRIVATE engine)
copy_game_data(nour_lighting_demo)

# ---- The game (Mohamed): main.cpp + the engine library ----
add_executable(SWGCG301-Graphics-Project main.cpp)
target_link_libraries(SWGCG301-Graphics-Project PRIVATE engine)
copy_game_data(SWGCG301-Graphics-Project)
# Make the game the default project when Visual Studio opens the generated solution.
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT SWGCG301-Graphics-Project)

# Mohamed's ECS tests (no window needed): build and run ecs_test after changing engine/ecs/.
add_executable(ecs_test tests/ecs-test.cpp)
target_link_libraries(ecs_test PRIVATE engine)

# Task 39 - free-camera controller component configuration and scene deserialization.
add_executable(free_camera_controller_test tests/free-camera-controller-test.cpp)
target_link_libraries(free_camera_controller_test PRIVATE engine)

# Rahma's renderer tests (tasks 78, 79): pipeline state options and transparent sorting.
# Opens a hidden window for the OpenGL checks. Build and run renderer_test after changing
# engine/material/ or engine/renderer/.
add_executable(renderer_test tests/renderer-test.cpp)
target_link_libraries(renderer_test PRIVATE engine)
copy_game_data(renderer_test)

# Phase 3 tests (no window needed): lights from JSON, collision and the game rules (H5, M2, M3).
add_executable(game_test tests/game-test.cpp)
target_link_libraries(game_test PRIVATE engine)
