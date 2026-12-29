foreach(required PS5_PORT_DIR PS5_VULKAN_DIR SDL_DIR PS5_PAYLOAD_SDK)
    if(NOT ${required})
        message(FATAL_ERROR "ps5-cb2.cmake: ${required} is not set")
    endif()
endforeach()

set(PS5 ON CACHE BOOL "" FORCE)
set(ps5 "${PS5_PORT_DIR}/ps5")

add_compile_options(-g1 -ffunction-sections -fdata-sections -fno-omit-frame-pointer -march=znver2)
add_compile_definitions(PS5=1 _setjmp=setjmp _longjmp=longjmp)
set(CMAKE_C_COMPILER_LAUNCHER sh "${ps5}/tools/cc-init-array.sh")
set(CMAKE_CXX_COMPILER_LAUNCHER sh "${ps5}/tools/cc-init-array.sh")

# PS5 platform support library (klog, splash, DualSense, audio, libc shims)
add_library(ps5_platform STATIC
    "${ps5}/src/platform.c"
    "${ps5}/src/shims.c"
    "${ps5}/src/startup.c"
    "${ps5}/src/ps5_xbrz_cache.c"
)
set_target_properties(ps5_platform PROPERTIES C_EXTENSIONS ON ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
target_include_directories(ps5_platform PUBLIC "${ps5}/src")
target_include_directories(ps5_platform PRIVATE "${SDL_DIR}/include")
target_include_directories(ps5_platform PRIVATE "${PS5_PORT_DIR}/.deps/xbrz-ps5/include")
file(READ "${ps5}/sce_sys/param.json" param_json)
string(JSON PS5_TITLE_NAME GET "${param_json}" localizedParameters en-US titleName)
target_compile_definitions(ps5_platform PRIVATE "PS5_TITLE_NAME=\"${PS5_TITLE_NAME}\"")
set(ps5_platform_archive "${CMAKE_BINARY_DIR}/libps5_platform.a")

# Configure local patched SDL3 via FetchContent override
set(CMAKE_DISABLE_FIND_PACKAGE_SDL3 ON CACHE BOOL "" FORCE)
set(FETCHCONTENT_SOURCE_DIR_SDL3 "${SDL_DIR}" CACHE PATH "" FORCE)
set(SDL_PS5_PORT_DIR "${ps5}/sdl" CACHE INTERNAL "")
set(SDL_PS5_PLATFORM_DIR "${ps5}/src" CACHE INTERNAL "")
set(SDL_UNIX_CONSOLE_BUILD ON CACHE BOOL "" FORCE)
foreach(off SDL_TEST_LIBRARY SDL_TESTS SDL_EXAMPLES SDL_INSTALL
        SDL_X11 SDL_WAYLAND SDL_KMSDRM SDL_RPI SDL_ROCKCHIP SDL_VIVANTE SDL_OFFSCREEN SDL_DUMMYVIDEO
        SDL_OPENGL SDL_OPENGLES SDL_VULKAN SDL_RENDER_VULKAN SDL_GPU SDL_RENDER_GPU SDL_CAMERA SDL_OPENVR
        SDL_OSS SDL_ALSA SDL_JACK SDL_PIPEWIRE SDL_PULSEAUDIO SDL_SNDIO SDL_DISKAUDIO SDL_DUMMYAUDIO
        SDL_DBUS SDL_IBUS SDL_LIBURING SDL_LIBUDEV SDL_HIDAPI SDL_HIDAPI_LIBUSB SDL_VIRTUAL_JOYSTICK
        SDL_DLOPEN_NOTES SDL_DEPS_SHARED SDL_ASSEMBLY_UNUSED)
    set(${off} OFF CACHE BOOL "" FORCE)
endforeach()

# psxrecomp options tailored for PS5
set(PSX_SDL_BACKEND "SDL3" CACHE STRING "" FORCE)
set(PSX_SDL3_FETCH ON CACHE BOOL "" FORCE)
set(PSX_STATIC_RUNTIME ON CACHE BOOL "" FORCE)
set(PSX_ENABLE_VULKAN ON CACHE BOOL "" FORCE)
set(PSX_RECOMP_UI OFF CACHE BOOL "" FORCE)
set(PSX_SETUP_WIZARD OFF CACHE BOOL "" FORCE)
set(PSX_NETPLAY OFF CACHE BOOL "" FORCE)
set(PSX_OPENXR OFF CACHE BOOL "" FORCE)
set(PSX_MEMORY_CARD_MANAGER OFF CACHE BOOL "" FORCE)
set(PSX_DEBUG_TOOLS OFF CACHE BOOL "" FORCE)
set(PSX_REWIND OFF CACHE BOOL "" FORCE)
set(PSXRECOMP_REQUIRE_GAME_C ON CACHE BOOL "" FORCE)

set(ENV{VULKAN_SDK} "${PS5_VULKAN_DIR}/.deps/native/radv-release")
set(Vulkan_INCLUDE_DIR "${PS5_VULKAN_DIR}/.deps/native/radv-release/include" CACHE PATH "" FORCE)
include_directories(SYSTEM "${Vulkan_INCLUDE_DIR}")

set(CMAKE_C_LINK_EXECUTABLE
    "bash ${ps5}/tools/link-title.sh ${CMAKE_BINARY_DIR} ${PS5_VULKAN_DIR} ${PS5_PAYLOAD_SDK} --whole-archive ${ps5_platform_archive} --no-whole-archive <OBJECTS> <LINK_LIBRARIES>")
set(CMAKE_CXX_LINK_EXECUTABLE "${CMAKE_C_LINK_EXECUTABLE}")

function(ps5_late_fixes)
    if(TARGET psx-runtime)
        add_dependencies(psx-runtime ps5_platform)
        set_property(TARGET psx-runtime APPEND PROPERTY LINK_DEPENDS "${ps5_platform_archive}")
        set_target_properties(psx-runtime PROPERTIES C_EXTENSIONS ON OUTPUT_NAME "cb2_ps5" ENABLE_EXPORTS OFF)
        target_link_libraries(psx-runtime PRIVATE "${PS5_PORT_DIR}/.deps/xbrz-ps5/lib/libxbrz.a")
        target_include_directories(psx-runtime PRIVATE "${ps5}/src")
    endif()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL ps5_late_fixes)
