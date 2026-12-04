cmake_minimum_required(VERSION 3.10)
project(rayverse_vita C)

# Motor RayVerse (engine/src) para PS Vita. SDL2 y vitaGL vienen del contenedor vitasdk/vitasdk.
include("${VITASDK}/share/vita.cmake" REQUIRED)
set(CMAKE_C_STANDARD 11)

set(ENGINE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../engine/src")

add_executable(rayverse_vita
    "${ENGINE_SRC}/rayverse.c"
    "${ENGINE_SRC}/stb_vorbis.c"
)

target_include_directories(rayverse_vita PRIVATE
    "${ENGINE_SRC}"
    "${VITASDK}/arm-vita-eabi/include/SDL2"
)

# El código original compila con avisos antiguos de estilo; no se toca aquí.
target_compile_options(rayverse_vita PRIVATE -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-function)

target_link_libraries(rayverse_vita
    SDL2
    vitaGL
    vitashark
    mathneon
    SceShaccCg_stub
    SceShaccCgExt
    taihen_stub
    SceMotion_stub
    SceIme_stub
    SceHid_stub
    m
    stdc++
    supc++
    SceAudio_stub
    SceAudioIn_stub
    SceCtrl_stub
    SceTouch_stub
    SceDisplay_stub
    SceGxm_stub
    SceCommonDialog_stub
    SceSysmodule_stub
    SceAppMgr_stub
    SceProcessmgr_stub
    SceKernelDmacMgr_stub
    SceLibKernel_stub
    SceIofilemgr_stub
)

vita_create_self(rayverse_vita.self rayverse_vita UNSAFE)
vita_create_vpk(rayverse_vita.vpk RAYVRS002 rayverse_vita.self
    VERSION 01.00
    NAME "Rayverse Vita"
)
