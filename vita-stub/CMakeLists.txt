cmake_minimum_required(VERSION 3.10)
project(rayverse_vita_stub C)

# Fase 0: solo valida que el toolchain de VitaSDK genera un VPK en GitHub Actions.
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "Rayverse Vita")
set(VITA_TITLEID  "RAYVRS001")
set(VITA_VERSION  "01.00")

add_executable(rayverse_vita main.c)
target_link_libraries(rayverse_vita
    SceDisplay_stub
    SceCtrl_stub
    SceProcessmgr_stub
)

vita_create_self(rayverse_vita.self rayverse_vita UNSAFE)
vita_create_vpk(rayverse_vita.vpk ${VITA_TITLEID} rayverse_vita.self
    VERSION ${VITA_VERSION}
    NAME ${VITA_APP_NAME}
)
