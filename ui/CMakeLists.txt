# Build the launcher with Slint's static winit backend and software renderer.
include(FetchContent)
set(BUILD_SHARED_LIBS OFF)
set(SLINT_FEATURE_BACKEND_QT OFF)
set(SLINT_FEATURE_BACKEND_WINIT ON)
set(SLINT_FEATURE_RENDERER_SKIA OFF)
set(SLINT_FEATURE_ACCESSIBILITY OFF)
set(SLINT_FEATURE_INTERPRETER OFF)
set(SLINT_FEATURE_RENDERER_FEMTOVG OFF)
set(SLINT_FEATURE_RENDERER_SOFTWARE ON)
set(SLINT_FEATURE_TESTING OFF)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(NFD_BUILD_TESTS OFF)
set(NFD_BUILD_SDL2_TESTS OFF)
set(NFD_INSTALL OFF)
if(UNIX AND NOT APPLE)
    set(NFD_PORTAL ON)
endif()
FetchContent_Declare(Slint
    GIT_REPOSITORY https://github.com/slint-ui/slint.git
    GIT_TAG v1.18.1
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR api/cpp)
FetchContent_MakeAvailable(Slint)
if(TARGET slint-compiler)
    corrosion_set_env_vars(slint-compiler MAKEFLAGS=)
endif()
FetchContent_Declare(nfd
    GIT_REPOSITORY https://github.com/btzy/nativefiledialog-extended.git
    GIT_TAG v1.3.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(nfd)

# Games with their own launcher window can use the same widgets, native
# dialogs and static Slint link settings as the built-in launcher.
add_library(sdl2-re-launcher-ui STATIC launcher_platform.cpp)
target_link_libraries(sdl2-re-launcher-ui PUBLIC sdl2-re-input Slint::Slint PRIVATE nfd::nfd)
if(WIN32)
    if(MSVC)
        target_compile_options(sdl2-re-launcher-ui PUBLIC "/FI${CMAKE_CURRENT_SOURCE_DIR}/slint_static.h")
    else()
        target_compile_options(sdl2-re-launcher-ui PUBLIC -include "${CMAKE_CURRENT_SOURCE_DIR}/slint_static.h")
    endif()
    target_link_libraries(sdl2-re-launcher-ui PUBLIC imm32 ole32 shell32 uuid uxtheme)
elseif(APPLE)
    foreach(framework AppKit Carbon CoreFoundation CoreGraphics CoreServices CoreText CoreVideo Foundation IOKit QuartzCore)
        find_library(${framework}_FRAMEWORK ${framework} REQUIRED)
        target_link_libraries(sdl2-re-launcher-ui PUBLIC "${${framework}_FRAMEWORK}")
    endforeach()
else()
    find_package(Fontconfig REQUIRED)
    target_link_libraries(sdl2-re-launcher-ui PUBLIC Fontconfig::Fontconfig)
endif()

function(sdl2_re_target_launcher target source)
    target_link_libraries(${target} PRIVATE sdl2-re-launcher-ui)
    set_property(TARGET ${target} PROPERTY SLINT_EMBED_RESOURCES embed-files)
    slint_target_sources(${target} ${source} LIBRARY_PATHS "sdl2-re=${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
endfunction()

add_library(sdl2-re-launcher STATIC launcher.cpp)
target_link_libraries(sdl2-re-launcher PUBLIC sdl2-re-input)
if(SDL2_RE_MT32)
    target_compile_definitions(sdl2-re-launcher PRIVATE SDL2_RE_MT32)
    target_link_libraries(sdl2-re-launcher PRIVATE sdl2-re-mt32)
endif()
sdl2_re_target_launcher(sdl2-re-launcher launcher.slint)
