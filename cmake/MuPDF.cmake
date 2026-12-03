# MuPDF 1.28.6 with Lire's patch, built for PDF only with Lire's options,
# as static libraries linked into the exe.
#
# The sources are fetched once (git, configure time) into MUPDF_SOURCE_DIR,
# the patch is applied, and MuPDF's own Makefile builds the libraries
# (GNU make; on Windows: mingw-w64, from an MSYS2 MINGW64 shell or as a
# cross compiler). make is incremental, so a cached source tree rebuilds
# in seconds.
#
# Defines the imported target `mupdf` (include directory and libraries).

set(MUPDF_VERSION "1.28.6")
set(MUPDF_URL "https://github.com/ArtifexSoftware/mupdf.git")
set(MUPDF_SOURCE_DIR "${CMAKE_SOURCE_DIR}/native/deps/mupdf" CACHE PATH "MuPDF source tree (fetched when missing)")
set(MUPDF_PATCH "${CMAKE_SOURCE_DIR}/native/patches/mupdf-${MUPDF_VERSION}-lire.patch")
set(MUPDF_SUBMODULES
    thirdparty/jbig2dec thirdparty/freetype thirdparty/harfbuzz thirdparty/libjpeg
    thirdparty/lcms2 thirdparty/openjpeg thirdparty/zlib)

find_package(Git REQUIRED)
find_program(MAKE_PROGRAM NAMES gmake make mingw32-make REQUIRED)

function(_mupdf_run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        string(REPLACE ";" " " cmd "${ARGN}")
        message(FATAL_ERROR "MuPDF: command failed (${rc}): ${cmd}")
    endif()
endfunction()

if(NOT EXISTS "${MUPDF_SOURCE_DIR}/Makefile")
    message(STATUS "MuPDF: cloning ${MUPDF_VERSION} into ${MUPDF_SOURCE_DIR}")
    _mupdf_run(${GIT_EXECUTABLE} clone --depth 1 --branch ${MUPDF_VERSION} ${MUPDF_URL} "${MUPDF_SOURCE_DIR}")
endif()
set(_missing "")
foreach(m IN LISTS MUPDF_SUBMODULES)
    file(GLOB _content "${MUPDF_SOURCE_DIR}/${m}/*")
    if(NOT _content)
        list(APPEND _missing ${m})
    endif()
endforeach()
if(_missing)
    message(STATUS "MuPDF: fetching submodules ${_missing}")
    _mupdf_run(${GIT_EXECUTABLE} -C "${MUPDF_SOURCE_DIR}" submodule update --init --depth 1 ${_missing})
endif()
execute_process(
    COMMAND ${GIT_EXECUTABLE} -C "${MUPDF_SOURCE_DIR}" apply --reverse --check "${MUPDF_PATCH}"
    RESULT_VARIABLE _patched OUTPUT_QUIET ERROR_QUIET)
if(NOT _patched EQUAL 0)
    message(STATUS "MuPDF: applying ${MUPDF_PATCH}")
    _mupdf_run(${GIT_EXECUTABLE} -C "${MUPDF_SOURCE_DIR}" apply "${MUPDF_PATCH}")
endif()

# PDF (and images) only: no XPS / EPUB / HTML / SVG, no JavaScript, no Noto
# fallback fonts; the standard PDF fonts and the CJK fallback stay in.
set(MUPDF_OPTIONS
    build=release HAVE_X11=no HAVE_GLUT=no HAVE_CURL=no HAVE_LIBCRYPTO=no
    html=no xps=no svg=no extract=no mujs=no brotli=no tofu=yes tofu_cjk_ext=yes)

# Every function and data in its own section, so the linker drops what
# Annoter never calls (exe size budget, PLAN.md section 4).
set(_sections "-ffunction-sections -fdata-sections")
if(WIN32)
    set(_prefix mingw64-)
    # Only image deskewing uses SSE: the exe runs on every x64 processor.
    set(_xcflags "-DARCH_HAS_SSE=0 ${_sections}")
    if(CMAKE_CROSSCOMPILING)
        list(APPEND MUPDF_OPTIONS OS=mingw-cross)
    endif()
elseif(APPLE)
    set(_prefix macos-)
    set(_xcflags "${_sections}")
    if(CMAKE_OSX_DEPLOYMENT_TARGET)
        set(_xcflags "${_xcflags} -mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif()
else()
    set(_prefix linux-)
    set(_xcflags "${_sections}")
endif()
# the compilers CMake found (also the cross compilers)
list(APPEND MUPDF_OPTIONS build_prefix=${_prefix} CC=${CMAKE_C_COMPILER} CXX=${CMAKE_CXX_COMPILER} AR=${CMAKE_AR})
if(_xcflags)
    list(APPEND MUPDF_OPTIONS "XCFLAGS=${_xcflags}")
endif()

cmake_host_system_information(RESULT _ncpu QUERY NUMBER_OF_LOGICAL_CORES)
# MuPDF names the folder after the build type and the tofu options.
set(MUPDF_LIB_DIR "${MUPDF_SOURCE_DIR}/build/${_prefix}release-tofu-tofu_cjk_ext")
set(MUPDF_LIBS "${MUPDF_LIB_DIR}/libmupdf.a" "${MUPDF_LIB_DIR}/libmupdf-third.a")

# make does not notice changed options: start that build folder afresh
# when they differ from the last configure.
string(REPLACE ";" " " _options_text "${MUPDF_OPTIONS}")
set(_stamp "${MUPDF_LIB_DIR}.options")
if(EXISTS "${_stamp}")
    file(READ "${_stamp}" _old_options)
else()
    set(_old_options "")
endif()
if(NOT _old_options STREQUAL _options_text)
    if(EXISTS "${MUPDF_LIB_DIR}")
        message(STATUS "MuPDF: build options changed, cleaning ${MUPDF_LIB_DIR}")
        file(REMOVE_RECURSE "${MUPDF_LIB_DIR}")
    endif()
    file(WRITE "${_stamp}" "${_options_text}")
endif()

add_custom_target(mupdf_build
    COMMAND ${MAKE_PROGRAM} -C "${MUPDF_SOURCE_DIR}" -j${_ncpu} ${MUPDF_OPTIONS} libs
    BYPRODUCTS ${MUPDF_LIBS}
    COMMENT "Building MuPDF ${MUPDF_VERSION} (patched, PDF only)"
    USES_TERMINAL VERBATIM)

add_library(mupdf INTERFACE)
add_dependencies(mupdf mupdf_build)
target_include_directories(mupdf SYSTEM INTERFACE "${MUPDF_SOURCE_DIR}/include")
target_link_libraries(mupdf INTERFACE ${MUPDF_LIBS})
if(NOT WIN32)
    target_link_libraries(mupdf INTERFACE m)
endif()
