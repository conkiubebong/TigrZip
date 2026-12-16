cmake_minimum_required(VERSION 3.18)
project(TigrZipBackend LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(TIGRZIP_OUTPUT_DIR "${CMAKE_BINARY_DIR}/dist" CACHE PATH "Output for native adapter")
find_package(LibArchive REQUIRED)
find_path(ZSTD_INCLUDE_DIR NAMES zstd.h REQUIRED)
find_library(ZSTD_LIBRARY NAMES zstd libzstd zstd_static REQUIRED)
set(TIGRZIP_7ZIP_SOURCE "" CACHE PATH "Path to 7-Zip 26.06 source")
if(NOT TIGRZIP_7ZIP_SOURCE)
  include(FetchContent)
  FetchContent_Declare(tigrzip_7zip
    GIT_REPOSITORY https://github.com/ip7z/7zip.git
    GIT_TAG d3296e39e1f1f92c7b41c0c3848e65640428d42d)
  FetchContent_MakeAvailable(tigrzip_7zip)
  set(TIGRZIP_7ZIP_SOURCE "${tigrzip_7zip_SOURCE_DIR}")
endif()
find_package(Threads REQUIRED)
add_library(tigrzip_backend SHARED native_logic/bridge.cpp native_logic/archive_7z.cpp vendor/zpaq/libzpaq.cpp)
target_include_directories(tigrzip_backend PRIVATE vendor/zpaq "${ZSTD_INCLUDE_DIR}" "${TIGRZIP_7ZIP_SOURCE}")
target_link_libraries(tigrzip_backend PRIVATE LibArchive::LibArchive "${ZSTD_LIBRARY}" Threads::Threads ${CMAKE_DL_LIBS})
# Upstream interpreter path: no generated executable code / JIT.
target_compile_definitions(tigrzip_backend PRIVATE NOJIT)
if(WIN32)
  target_link_libraries(tigrzip_backend PRIVATE advapi32 ole32 oleaut32 uuid)
  set_target_properties(tigrzip_backend PROPERTIES PREFIX "")
else()
  target_compile_definitions(tigrzip_backend PRIVATE unix)
endif()
set_target_properties(tigrzip_backend PROPERTIES
  LIBRARY_OUTPUT_DIRECTORY "${TIGRZIP_OUTPUT_DIR}"
  RUNTIME_OUTPUT_DIRECTORY "${TIGRZIP_OUTPUT_DIR}")
foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
  set_target_properties(tigrzip_backend PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY_${config} "${TIGRZIP_OUTPUT_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_${config} "${TIGRZIP_OUTPUT_DIR}")
endforeach()
