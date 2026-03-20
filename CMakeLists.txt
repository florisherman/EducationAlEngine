cmake_minimum_required(VERSION 3.20)
project(EducationAlEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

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
    src/audio.cpp
    src/miniaudio_impl.cpp
)

target_link_libraries(engine PRIVATE
    Vulkan::Vulkan
    glfw
    glm::glm
)

target_compile_options(engine PRIVATE -Wall -Wextra -Wpedantic)
set_source_files_properties(src/vma_impl.cpp src/stb_impl.cpp src/miniaudio_impl.cpp PROPERTIES COMPILE_FLAGS -w)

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
# Copy background photos
file(GLOB PHOTOS "${CMAKE_SOURCE_DIR}/photos/*.png" "${CMAKE_SOURCE_DIR}/photos/*.jpg")
foreach(PHOTO ${PHOTOS})
    get_filename_component(FNAME ${PHOTO} NAME)
    configure_file(${PHOTO} ${CMAKE_BINARY_DIR}/photos/${FNAME} COPYONLY)
endforeach()
