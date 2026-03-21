cmake_minimum_required(VERSION 3.20)
project(EducationAlEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ── Platform detection ────────────────────────────────────────────
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Build for Apple Silicon")
endif()

find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)

add_executable(engine
    src/main.cpp
    src/engine.cpp
    src/geometry.cpp
    src/input.cpp
    src/renderer.cpp
    src/systems.cpp
    src/vma_impl.cpp
    src/gltf_loader.cpp
    src/stb_impl.cpp
    src/animation.cpp
    src/audio.cpp
    src/miniaudio_impl.cpp
    src/settings.cpp
    src/ui.cpp
)

target_link_libraries(engine PRIVATE
    Vulkan::Vulkan
    glfw
    glm::glm
)

# ── Platform-specific compile options ─────────────────────────────
target_compile_options(engine PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Wno-nullability-extension>
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
)

# Suppress warnings on third-party implementation files
set_source_files_properties(src/vma_impl.cpp src/stb_impl.cpp src/miniaudio_impl.cpp
    PROPERTIES COMPILE_OPTIONS
    "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-w>$<$<CXX_COMPILER_ID:MSVC>:/w>"
)

# ── Platform-specific definitions & linking ───────────────────────
if(WIN32)
    target_compile_definitions(engine PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

if(APPLE)
    find_library(COCOA_FRAMEWORK Cocoa REQUIRED)
    find_library(IOKIT_FRAMEWORK IOKit REQUIRED)
    find_library(COREVIDEO_FRAMEWORK CoreVideo REQUIRED)
    target_link_libraries(engine PRIVATE
        ${COCOA_FRAMEWORK}
        ${IOKIT_FRAMEWORK}
        ${COREVIDEO_FRAMEWORK}
    )
endif()

# ── Shader compilation ──────────────────────────────────────────────
find_program(GLSLC glslc REQUIRED)

set(SHADER_DIR ${CMAKE_SOURCE_DIR}/shaders)
set(SHADER_OUT ${CMAKE_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${SHADER_OUT})

file(GLOB SHADERS ${SHADER_DIR}/*.vert ${SHADER_DIR}/*.frag)
foreach(SHADER ${SHADERS})
    get_filename_component(FNAME ${SHADER} NAME)
    set(SPV ${SHADER_OUT}/${FNAME}.spv)
    add_custom_command(
        OUTPUT ${SPV}
        COMMAND ${GLSLC} ${SHADER} -o ${SPV}
        DEPENDS ${SHADER}
        COMMENT "Compiling ${FNAME}"
    )
    list(APPEND SPV_FILES ${SPV})
endforeach()

add_custom_target(shaders ALL DEPENDS ${SPV_FILES})
add_dependencies(engine shaders)

# ── Copy levels to build dir ───────────────────────────────────────
file(GLOB LEVELS ${CMAKE_SOURCE_DIR}/blender_levels/*.glb)
foreach(LEVEL ${LEVELS})
    get_filename_component(FNAME ${LEVEL} NAME)
    configure_file(${LEVEL} ${CMAKE_BINARY_DIR}/levels/${FNAME} COPYONLY)
endforeach()

# ── Copy level textures to build dir ──────────────────────────────
file(GLOB LEVEL_TEXTURES ${CMAKE_SOURCE_DIR}/blender_levels/*.png ${CMAKE_SOURCE_DIR}/blender_levels/*.jpg)
foreach(TEX ${LEVEL_TEXTURES})
    get_filename_component(FNAME ${TEX} NAME)
    configure_file(${TEX} ${CMAKE_BINARY_DIR}/levels/${FNAME} COPYONLY)
endforeach()

# ── Copy procedural level tiles to build dir ─────────────────────
file(GLOB TILE_GLBS "${CMAKE_SOURCE_DIR}/blender_levels/procedural_level/GLB format/*.glb")
foreach(TILE ${TILE_GLBS})
    get_filename_component(FNAME ${TILE} NAME)
    configure_file(${TILE} ${CMAKE_BINARY_DIR}/tiles/${FNAME} COPYONLY)
endforeach()
file(GLOB TILE_TEXTURES "${CMAKE_SOURCE_DIR}/blender_levels/procedural_level/GLB format/Textures/*")
foreach(TEX ${TILE_TEXTURES})
    get_filename_component(FNAME ${TEX} NAME)
    configure_file(${TEX} ${CMAKE_BINARY_DIR}/tiles/Textures/${FNAME} COPYONLY)
endforeach()
# ── Copy character GLBs to build dir ─────────────────────────────
file(GLOB CHARACTER_GLBS "${CMAKE_SOURCE_DIR}/blender_levels/characters/*.glb")
foreach(CHAR ${CHARACTER_GLBS})
    get_filename_component(FNAME ${CHAR} NAME)
    configure_file(${CHAR} ${CMAKE_BINARY_DIR}/characters/${FNAME} COPYONLY)
endforeach()

# Create sounds dir for procedurally generated audio
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/sounds)
# Copy music files to build dir
file(GLOB MUSIC_FILES "${CMAKE_SOURCE_DIR}/music/*.wav" "${CMAKE_SOURCE_DIR}/music/*.mp3")
foreach(MUSIC ${MUSIC_FILES})
    get_filename_component(FNAME ${MUSIC} NAME)
    configure_file(${MUSIC} ${CMAKE_BINARY_DIR}/music/${FNAME} COPYONLY)
endforeach()
# Copy background photos
file(GLOB PHOTOS "${CMAKE_SOURCE_DIR}/photos/*.png" "${CMAKE_SOURCE_DIR}/photos/*.jpg")
foreach(PHOTO ${PHOTOS})
    get_filename_component(FNAME ${PHOTO} NAME)
    configure_file(${PHOTO} ${CMAKE_BINARY_DIR}/photos/${FNAME} COPYONLY)
endforeach()

# ── Settings file ────────────────────────────────────────────────
if(NOT EXISTS ${CMAKE_BINARY_DIR}/settings.ini)
    configure_file(${CMAKE_SOURCE_DIR}/settings.ini ${CMAKE_BINARY_DIR}/settings.ini COPYONLY)
endif()
