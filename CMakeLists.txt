cmake_minimum_required(VERSION 3.24)
project(Annoter VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(ANNOTER_TESTS "Build the tests" ON)

# Size: unused functions and data are dropped at link time (see the
# linker options of the exe); SDL and ImGui are built for size, MuPDF and
# the engine for speed.
string(APPEND CMAKE_C_FLAGS " -ffunction-sections -fdata-sections")
string(APPEND CMAKE_CXX_FLAGS " -ffunction-sections -fdata-sections")

if(MSVC)
    message(FATAL_ERROR "Annoter 2 builds with mingw-w64 on Windows (MSYS2 MINGW64 shell or cross compiler), see PLAN.md")
endif()

# ---------------------------------------------------------------- third party
include(cmake/MuPDF.cmake)
include(FetchContent)

# SDL3, static, with only what Annoter uses: video, the 2D renderer
# (Direct3D 11 / Metal / OpenGL), file dialogs, clipboard, drag and drop.
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
foreach(sub AUDIO CAMERA JOYSTICK HAPTIC HIDAPI POWER SENSOR TRAY GPU)
    set(SDL_${sub} OFF CACHE BOOL "" FORCE)
endforeach()
foreach(opt RENDER_GPU RENDER_D3D RENDER_D3D12 RENDER_VULKAN VULKAN OPENGLES)
    set(SDL_${opt} OFF CACHE BOOL "" FORCE)
endforeach()
if(WIN32)
    set(SDL_LIBC ON CACHE BOOL "" FORCE)
endif()
FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.20      # f00dc919ca35b9756316e86c4777392de442f9b2
    GIT_SHALLOW TRUE
    EXCLUDE_FROM_ALL SYSTEM)
FetchContent_MakeAvailable(SDL3)
target_compile_options(SDL3-static PRIVATE -Os)

# Dear ImGui (no docking, no viewports) with the SDL3 + SDL_Renderer backends.
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.93.0             # c1aaac65e896a45f81f47a4d68f9959e0f86c859
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)
add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp)
target_include_directories(imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_compile_definitions(imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS IMGUI_DISABLE_DEMO_WINDOWS
    IMGUI_DISABLE_DEBUG_TOOLS IMGUI_DISABLE_DEFAULT_FONT)
target_link_libraries(imgui PUBLIC SDL3::SDL3-static)
target_compile_options(imgui PRIVATE -Os)

# ---------------------------------------------------------------- engine
# The tiled display engine from Lire (C), compiled into the exe.
add_library(annoter_engine STATIC native/src/engine.c)
target_include_directories(annoter_engine PUBLIC native/include)
target_link_libraries(annoter_engine PUBLIC mupdf)
if(NOT WIN32)
    find_package(Threads REQUIRED)
    target_link_libraries(annoter_engine PUBLIC Threads::Threads)
endif()
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(annoter_engine PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

# ---------------------------------------------------------------- fonts
# The UI fonts are embedded in the exe (IBM Plex, OFL).
set(ANNOTER_FONTS
    ${CMAKE_SOURCE_DIR}/resources/fonts/IBMPlexSans-Regular.ttf
    ${CMAKE_SOURCE_DIR}/resources/fonts/IBMPlexSans-SemiBold.ttf
    ${CMAKE_SOURCE_DIR}/resources/fonts/IBMPlexMono-Regular.ttf)
set(_fonts_cpp ${CMAKE_BINARY_DIR}/generated/embedded_fonts.cpp)
add_custom_command(OUTPUT ${_fonts_cpp}
    COMMAND ${CMAKE_COMMAND} -DOUT=${_fonts_cpp} "-DFILES=${ANNOTER_FONTS}" -P ${CMAKE_SOURCE_DIR}/cmake/Embed.cmake
    DEPENDS ${ANNOTER_FONTS} ${CMAKE_SOURCE_DIR}/cmake/Embed.cmake
    COMMENT "Embedding the UI fonts" VERBATIM)

# ---------------------------------------------------------------- core
# Everything that does not need a window: tested headless.
add_library(annoter_core STATIC
    src/core/view_math.cpp
    src/core/settings.cpp
    src/core/svg_path.cpp
    src/core/text.cpp)
target_include_directories(annoter_core PUBLIC src)

# ---------------------------------------------------------------- app
set(APP_SOURCES
    src/app/main.cpp
    src/app/app.cpp
    src/app/document.cpp
    src/app/theme.cpp
    src/app/widgets.cpp
    src/app/ui_chrome.cpp
    src/app/ui_start.cpp
    src/app/ui_canvas.cpp
    src/app/platform.cpp
    src/app/bench.cpp
    ${_fonts_cpp})
if(WIN32)
    enable_language(RC)
    list(APPEND APP_SOURCES resources/annoter.rc)
endif()
add_executable(annoter WIN32 ${APP_SOURCES})
target_include_directories(annoter PRIVATE src)
target_link_libraries(annoter PRIVATE annoter_core annoter_engine imgui SDL3::SDL3-static)
target_compile_definitions(annoter PRIVATE ANNOTER_VERSION="${PROJECT_VERSION}")
if(APPLE)
    set_target_properties(annoter PROPERTIES OUTPUT_NAME "Annoter")
endif()

# Self-contained exe: static C / C++ runtime, stripped.
if(WIN32)
    target_link_libraries(annoter PRIVATE psapi)
    target_link_options(annoter PRIVATE -static -static-libgcc -static-libstdc++ -s -Wl,--gc-sections)
elseif(APPLE)
    target_link_options(annoter PRIVATE -Wl,-dead_strip)
else()
    target_link_options(annoter PRIVATE -static-libgcc -static-libstdc++ -s -Wl,--gc-sections)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(annoter PRIVATE -Wall -Wextra)
    target_compile_options(annoter_core PRIVATE -Wall -Wextra)
endif()

# ---------------------------------------------------------------- tests
if(ANNOTER_TESTS)
    enable_testing()
    FetchContent_Declare(doctest
        GIT_REPOSITORY https://github.com/doctest/doctest.git
        GIT_TAG v2.4.12
        GIT_SHALLOW TRUE)
    FetchContent_GetProperties(doctest)
    if(NOT doctest_POPULATED)
        FetchContent_Populate(doctest)
    endif()
    add_executable(annoter_tests
        tests/main.cpp
        tests/test_view_math.cpp
        tests/test_settings.cpp
        tests/test_svg_path.cpp
        tests/test_text.cpp
        tests/test_engine.cpp)
    target_include_directories(annoter_tests SYSTEM PRIVATE ${doctest_SOURCE_DIR})
    target_link_libraries(annoter_tests PRIVATE annoter_core annoter_engine)
    if(WIN32)
        target_link_options(annoter_tests PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
    add_test(NAME annoter_tests COMMAND annoter_tests)
endif()
