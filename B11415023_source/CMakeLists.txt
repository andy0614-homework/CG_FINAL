cmake_minimum_required(VERSION 3.5)

project(WaterSurface)
set(SRC_DIR ${PROJECT_SOURCE_DIR}/src/)
set(INCLUDE_DIR ${PROJECT_SOURCE_DIR}/include/)
set(LIB_DIR ${PROJECT_SOURCE_DIR}/lib/)

set(SRC_SHADER
    ${SRC_DIR}shaders/common.glsl
    ${SRC_DIR}shaders/scene.vert
    ${SRC_DIR}shaders/scene.frag
    ${SRC_DIR}shaders/shadow.frag
    ${SRC_DIR}shaders/fullscreen.vert
    ${SRC_DIR}shaders/sky.frag
    ${SRC_DIR}shaders/water.vert
    ${SRC_DIR}shaders/water.frag
    ${SRC_DIR}shaders/post.frag
    ${SRC_DIR}shaders/bright.frag
    ${SRC_DIR}shaders/down.frag
    ${SRC_DIR}shaders/up.frag
    ${SRC_DIR}shaders/rays.frag
    ${SRC_DIR}shaders/legacy.vert
    ${SRC_DIR}shaders/sim.frag
    ${SRC_DIR}shaders/ssao.frag
    ${SRC_DIR}shaders/aoapply.frag)

set(SRC_RENDER_UTILITIES
    ${SRC_DIR}RenderUtilities/BufferObject.h
    ${SRC_DIR}RenderUtilities/Shader.h
    ${SRC_DIR}RenderUtilities/Texture.h)

include_directories(${INCLUDE_DIR})
include_directories(${INCLUDE_DIR}glad4.6/include/)
include_directories(${INCLUDE_DIR}glm-0.9.8.5/glm/)

add_Definitions("-D_XKEYCHECK_H")
add_definitions(-DPROJECT_DIR="${PROJECT_SOURCE_DIR}")
if(MSVC)
    add_compile_options(/utf-8)
endif()

add_executable(WaterSurface
    ${SRC_DIR}CallBacks.h
    ${SRC_DIR}ControlPoint.h
    ${SRC_DIR}Object.h
    ${SRC_DIR}Track.h
    ${SRC_DIR}TrainView.h
    ${SRC_DIR}TrainWindow.h
    ${SRC_DIR}Renderer.H
    ${SRC_DIR}Game.H
    ${SRC_DIR}Layout.H
    ${SRC_DIR}Sound.H
    ${SRC_DIR}Terrain.H
    ${SRC_DIR}AssetPath.H

    ${SRC_DIR}main.cpp
    ${SRC_DIR}CallBacks.cpp
    ${SRC_DIR}ControlPoint.cpp
    ${SRC_DIR}Track.cpp
    ${SRC_DIR}TrainView.cpp
    ${SRC_DIR}TrainWindow.cpp
    ${SRC_DIR}Renderer.cpp
    ${SRC_DIR}Game.cpp
    ${SRC_DIR}Layout.cpp
    ${SRC_DIR}Sound.cpp
    ${SRC_DIR}Terrain.cpp

    ${SRC_SHADER}
    ${SRC_RENDER_UTILITIES}

    ${INCLUDE_DIR}glad4.6/src/glad.c
)
source_group("shaders" FILES ${SRC_SHADER})
source_group("RenderUtilities" FILES ${SRC_RENDER_UTILITIES})


add_library(Utilities 
    ${SRC_DIR}Utilities/ArcBallCam.h
    ${SRC_DIR}Utilities/3DUtils.h
    ${SRC_DIR}Utilities/Pnt3f.h
    ${SRC_DIR}Utilities/ArcBallCam.cpp
    ${SRC_DIR}Utilities/3DUtils.cpp
    ${SRC_DIR}Utilities/Pnt3f.cpp)

target_link_libraries(WaterSurface 
    debug ${LIB_DIR}Debug/fltk_formsd.lib      optimized ${LIB_DIR}Release/fltk_forms.lib
    debug ${LIB_DIR}Debug/fltk_gld.lib         optimized ${LIB_DIR}Release/fltk_gl.lib
    debug ${LIB_DIR}Debug/fltk_imagesd.lib     optimized ${LIB_DIR}Release/fltk_images.lib
    debug ${LIB_DIR}Debug/fltk_jpegd.lib       optimized ${LIB_DIR}Release/fltk_jpeg.lib
    debug ${LIB_DIR}Debug/fltk_pngd.lib        optimized ${LIB_DIR}Release/fltk_png.lib
    debug ${LIB_DIR}Debug/fltk_zd.lib          optimized ${LIB_DIR}Release/fltk_z.lib
    debug ${LIB_DIR}Debug/fltkd.lib            optimized ${LIB_DIR}Release/fltk.lib
    debug ${LIB_DIR}Debug/opencv_world341d.lib optimized ${LIB_DIR}Release/opencv_world341.lib)

target_link_libraries(WaterSurface 
    ${LIB_DIR}OpenGL32.lib
    ${LIB_DIR}glu32.lib
    ${LIB_DIR}common.lib
    ${LIB_DIR}ex-common.lib
    ${LIB_DIR}OpenAL32.lib
    ${LIB_DIR}alut.lib
    ${LIB_DIR}alut_static.lib
    winmm.lib)

target_link_libraries(WaterSurface Utilities)

# OpenGL is loaded on first use, so the program can switch to Mesa's
# software OpenGL (mesa\opengl32.dll) on machines without a usable GPU
if(MSVC)
    target_link_options(WaterSurface PRIVATE "/DELAYLOAD:opengl32.dll" "/DELAYLOAD:glu32.dll")
    target_link_libraries(WaterSurface delayimp.lib)
endif()

file(COPY 
    ${LIB_DIR}dll/alut.dll
    ${LIB_DIR}dll/OpenAL32.dll
    ${LIB_DIR}dll/opencv_world341.dll
    ${LIB_DIR}dll/opencv_world341d.dll
    DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

# the program loads its shaders and track files from next to the .exe
add_custom_command(TARGET WaterSurface POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${SRC_DIR}shaders $<TARGET_FILE_DIR:WaterSurface>/shaders
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${LIB_DIR}dll/opencv_world341.dll $<TARGET_FILE_DIR:WaterSurface>
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/Track Files" "$<TARGET_FILE_DIR:WaterSurface>/Track Files")

# offline tool: glTF model -> .mesh (see tools/modelprep.cpp)
add_executable(modelprep
    ${PROJECT_SOURCE_DIR}/tools/modelprep.cpp
    ${INCLUDE_DIR}meshoptimizer/allocator.cpp
    ${INCLUDE_DIR}meshoptimizer/simplifier.cpp
    ${INCLUDE_DIR}meshoptimizer/indexgenerator.cpp)
target_link_libraries(modelprep
    debug ${LIB_DIR}Debug/opencv_world341d.lib optimized ${LIB_DIR}Release/opencv_world341.lib)
add_custom_command(TARGET modelprep POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${LIB_DIR}dll/opencv_world341.dll $<TARGET_FILE_DIR:modelprep>)
