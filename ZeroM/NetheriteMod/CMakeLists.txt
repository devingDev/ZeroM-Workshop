cmake_minimum_required(VERSION 3.12)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    message(FATAL_ERROR "Please define VITASDK to point to your SDK path!")
  endif()
endif()

# The module/library name must be unique among installed mods (ZeroM looks up getGameMod in it).
project(netheritemod)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wno-unused-function -O3 -std=c++11 -fno-rtti -fno-exceptions -fno-strict-aliasing")

include_directories(
  ${CMAKE_CURRENT_SOURCE_DIR}/include              # generated icon header
  ${CMAKE_CURRENT_SOURCE_DIR}/../GameMod/include   # mod API: gamemod.h, menuitems.h
  ${CMAKE_CURRENT_SOURCE_DIR}/../common/include    # game classes: player.h, level.h
)

add_executable(${PROJECT_NAME}
  src/main.cpp
  src/debris.cpp
)

target_link_libraries(${PROJECT_NAME}
  SceLibKernel_stub
  SceIofilemgr_stub
  gcc
)

set_target_properties(${PROJECT_NAME}
  PROPERTIES LINK_FLAGS "-nostdlib -Wl,-q"
)

vita_create_self(${PROJECT_NAME}.suprx ${PROJECT_NAME}
  UNSAFE
  CONFIG netheritemod.yml
)
