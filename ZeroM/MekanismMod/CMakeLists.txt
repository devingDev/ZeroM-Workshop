cmake_minimum_required(VERSION 3.12)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    message(FATAL_ERROR "Please define VITASDK to point to your SDK path!")
  endif()
endif()

# The module/library name must be unique among installed mods (ZeroM looks up getGameMod in it).
project(mekanismmod)
include("${VITASDK}/share/vita.cmake" REQUIRED)

# Vita modules relocate code and data separately. GCC can choose a shared
# .LANCHOR beyond the last mapped data byte, which vita-elf-create drops.
# Use the directly relocatable addresses of the actual objects instead.
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wno-unused-function -O3 -std=c++11 -fno-rtti -fno-exceptions -fno-strict-aliasing -fno-section-anchors")

include_directories(
  ${CMAKE_CURRENT_SOURCE_DIR}/include              # generated icon headers
  ${CMAKE_CURRENT_SOURCE_DIR}/../GameMod/include   # mod API: gamemod.h, menuitems.h
  ${CMAKE_CURRENT_SOURCE_DIR}/../common/include    # game classes, zerom_items.h, pipez_api.h
)

add_executable(${PROJECT_NAME}
  src/main.cpp
)

target_compile_definitions(${PROJECT_NAME} PRIVATE LOOPS_BIN="${CMAKE_CURRENT_SOURCE_DIR}/src/loops.bin")
set_source_files_properties(src/main.cpp PROPERTIES OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/loops.bin)
target_link_libraries(${PROJECT_NAME}
  SceLibKernel_stub
  SceIofilemgr_stub
  SceAudio_stub
  SceKernelThreadMgr_stub
  gcc
)

set_target_properties(${PROJECT_NAME}
  PROPERTIES LINK_FLAGS "-nostdlib -Wl,-q"
)

vita_create_self(${PROJECT_NAME}.suprx ${PROJECT_NAME}
  UNSAFE
  CONFIG mekanismmod.yml
)
