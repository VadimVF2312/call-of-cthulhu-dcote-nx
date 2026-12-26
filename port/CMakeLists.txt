# Call of Cthulhu: Dark Corners of the Earth on Linux and Nintendo Switch: the SDK's runtime with its Vulkan renderer,
# the game's own code and the recompiled code linked into one executable, on the platform layer in src/. Windows builds
# from the CMakeLists.txt one folder up. port/build.sh drives this.
#
#   COC_DEPS   folders imgui, tomlplusplus, glslang (sources; downloaded when missing)
#   COC_NVK    Switch: the portlibs folder with mesa's static NVK (lib/libvulkan.a, include/vulkan)
cmake_minimum_required(VERSION 3.25)
project(callofcthulhu VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

get_filename_component(ROOT ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)
set(SDK ${ROOT}/sdk)
set(GEN ${ROOT}/generated/game CACHE PATH "the recompiled code, which the Windows build writes")
set(COC_DEPS "" CACHE PATH "local sources of imgui, tomlplusplus and glslang")
set(COC_NVK "" CACHE PATH "Switch: portlibs folder with NVK's libvulkan.a")
option(COC_VERBOSE "the debug build's full log" OFF)

# strict aliasing off as on Windows; x86's signed char kept on ARM; no odd function addresses
add_compile_options(-fno-strict-aliasing -falign-functions=4 -fsigned-char)
# no fused multiply-add: GCC makes them on ARM by default, the game's maths then rounds unlike the console's
add_compile_options(-ffp-contract=off)

include(FetchContent)
foreach(dep imgui tomlplusplus glslang)
    string(TOUPPER ${dep} DEP)
    if(COC_DEPS AND EXISTS ${COC_DEPS}/${dep})
        set(FETCHCONTENT_SOURCE_DIR_${DEP} ${COC_DEPS}/${dep})
    endif()
endforeach()
FetchContent_Declare(tomlplusplus GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git GIT_TAG v3.4.0 GIT_SHALLOW TRUE)
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.91.0 GIT_SHALLOW TRUE)
FetchContent_Declare(glslang GIT_REPOSITORY https://github.com/KhronosGroup/glslang.git GIT_TAG 15.4.0 GIT_SHALLOW TRUE)
set(ENABLE_HLSL ON CACHE BOOL "" FORCE)
foreach(off ENABLE_OPT ENABLE_GLSLANG_BINARIES ENABLE_SPVREMAPPER GLSLANG_TESTS GLSLANG_ENABLE_INSTALL BUILD_EXTERNAL
        ENABLE_PCH BUILD_SHARED_LIBS)
    set(${off} OFF CACHE BOOL "" FORCE)
endforeach()
FetchContent_MakeAvailable(tomlplusplus imgui glslang)

# the recompiled code: a target of its own, warnings off, it is by far the longest to build
file(GLOB GEN_SOURCES ${GEN}/x86_*.cpp)
if(NOT GEN_SOURCES)
    message(FATAL_ERROR "no recompiled code in ${GEN}: run build_nro.sh or build the Windows version first")
endif()
add_library(game_code OBJECT ${GEN_SOURCES})
target_include_directories(game_code PRIVATE ${SDK}/runtime ${GEN})
target_compile_definitions(game_code PRIVATE X86_LINKED_CODE)
set(COC_CODE_OPT -O2 CACHE STRING "optimization of the recompiled code")
target_compile_options(game_code PRIVATE ${COC_CODE_OPT} -w)

# the runtime without its Windows parts, which src/ stands in for
file(GLOB HOST_SOURCES CONFIGURE_DEPENDS ${SDK}/runtime/*/*.cpp)
list(FILTER HOST_SOURCES EXCLUDE REGEX
    "/runtime/(app/(main|game_code|splash|handover|system_info)|audio/xaudio2|core/input|gpu/(d3d11|d3d12|spirv|texturedumper))\\.cpp$")
file(GLOB GAME_SOURCES CONFIGURE_DEPENDS ${ROOT}/src/common/*.cpp ${ROOT}/src/game/*.cpp)
set(PORT_SOURCES src/glslang_spirv.cpp src/gpu_port.cpp src/sdl_audio.cpp src/sdl_input.cpp src/sdl_main.cpp)
if(NINTENDO_SWITCH)
    list(APPEND PORT_SOURCES src/switch_memory.cpp src/switch_platform.cpp src/switch_stubs.c)
else()
    list(APPEND PORT_SOURCES src/linux_platform.cpp)
endif()
set(IMGUI_SOURCES ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)

# the xbe's SHA-1: the executable checks the game it finds is the release it was made from
file(SHA1 ${ROOT}/assets/default.xbe xbe_sha1)
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/xbe_hash.cpp CONTENT "extern const char kImageSha1[];\nconst char kImageSha1[] = \"${xbe_sha1}\";\n")

find_package(SDL2 REQUIRED)
find_package(Threads REQUIRED)
add_executable(callofcthulhu ${HOST_SOURCES} ${GAME_SOURCES} ${PORT_SOURCES} ${IMGUI_SOURCES}
    ${CMAKE_CURRENT_BINARY_DIR}/xbe_hash.cpp $<TARGET_OBJECTS:game_code>)
target_include_directories(callofcthulhu PRIVATE include src ${ROOT}/src ${SDK}/runtime ${GEN})
target_include_directories(callofcthulhu SYSTEM PRIVATE ${imgui_SOURCE_DIR})
target_compile_options(callofcthulhu PRIVATE -Wno-unused-parameter)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    target_compile_options(callofcthulhu PRIVATE -msse4.1)
endif()
target_compile_definitions(callofcthulhu PRIVATE ENABLE_HLSL IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS IMGUI_IMPL_VULKAN_NO_PROTOTYPES)
if(COC_VERBOSE)
    target_compile_options(callofcthulhu PRIVATE -UNDEBUG)
endif()
target_link_libraries(callofcthulhu PRIVATE tomlplusplus::tomlplusplus SDL2::SDL2 glslang SPIRV
    glslang-default-resource-limits Threads::Threads)

if(NINTENDO_SWITCH)
    if(NOT EXISTS ${COC_NVK}/lib/libvulkan.a)
        message(FATAL_ERROR "COC_NVK must hold lib/libvulkan.a, not '${COC_NVK}'")
    endif()
    target_include_directories(callofcthulhu SYSTEM PRIVATE ${COC_NVK}/include)
    # the driver linked in; twice, for the archives to be searched again
    set(nvk ${COC_NVK}/lib/libvulkan.a expat zstd z nx)
    target_link_libraries(callofcthulhu PRIVATE ${nvk} ${nvk} stdc++ m)
    target_link_options(callofcthulhu PRIVATE "LINKER:--wrap=SDL_SYS_SetThreadPriority" "LINKER:--wrap=threadCreate"
        "LINKER:--wrap=threadClose" "LINKER:--wrap=condvarWaitTimeout")
    nx_generate_nacp(OUTPUT callofcthulhu.nacp NAME "Call of Cthulhu: DCotE" AUTHOR "CallOfCthulhu-NX"
        VERSION "${PROJECT_VERSION}")
    set(icon)
    if(EXISTS ${CMAKE_CURRENT_LIST_DIR}/icon.jpg)
        set(icon ICON ${CMAKE_CURRENT_LIST_DIR}/icon.jpg)
    endif()
    nx_create_nro(callofcthulhu NACP callofcthulhu.nacp ${icon})
else()
    find_package(Vulkan QUIET)
    if(COC_NVK)
        target_include_directories(callofcthulhu SYSTEM PRIVATE ${COC_NVK}/include)
    elseif(Vulkan_INCLUDE_DIRS)
        target_include_directories(callofcthulhu SYSTEM PRIVATE ${Vulkan_INCLUDE_DIRS})
    endif()
endif()
