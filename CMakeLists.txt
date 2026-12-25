# Call of Cthulhu: Dark Corners of the Earth (original Xbox), statically recompiled

cmake_minimum_required(VERSION 3.25)
project(CallOfCthulhu LANGUAGES C CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# the SDK: sdk/ here, which tools/get_sdk.sh makes, or a checkout beside this repository
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/sdk/cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/sdk)
elseif(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../XboxXBERecomp/cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/../XboxXBERecomp)
else()
    message(FATAL_ERROR "no sdk/ folder: run  bash tools/get_sdk.sh  first, it fetches the SDK with this port's changes")
endif()
include(${SDK}/cmake/XbeRecomp.cmake)

# partitions as config/game.toml sets them
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS config/game.toml)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/config/game.toml)
    file(STRINGS config/game.toml GAME_PARTITIONS REGEX "^partitions *=")
    string(REGEX MATCH "[0-9]+" GAME_PARTITIONS "${GAME_PARTITIONS}")
endif()
if(NOT GAME_PARTITIONS)
    set(GAME_PARTITIONS 64)
endif()

file(GLOB XBE_HOST_SOURCES CONFIGURE_DEPENDS src/*/*.cpp)
list(FILTER XBE_HOST_SOURCES EXCLUDE REGEX "/src/game/")

# the target names the executable, its DLL and the DLL the executable delay loads, so it matches game_info.cpp
add_xbe_image(CallOfCthulhuDCOTE default.xbe game.toml ${GAME_PARTITIONS} game)
