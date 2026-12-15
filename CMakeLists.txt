cmake_minimum_required(VERSION 3.18)
project(TigrZipBackend LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(TIGRZIP_OUTPUT_DIR "${CMAKE_BINARY_DIR}/dist" CACHE PATH "Output for native adapter")
find_package(LibArchive REQUIRED)
find_path(ZSTD_INCLUDE_DIR NAMES zstd.h REQUIRED)
find_library(ZSTD_LIBRARY NAMES zstd libzstd zstd_static REQUIRED)
add_library(tigrzip_backend SHARED native_logic/bridge.cpp vendor/zpaq/libzpaq.cpp)
target_include_directories(tigrzip_backend PRIVATE vendor/zpaq "${ZSTD_INCLUDE_DIR}")
target_link_libraries(tigrzip_backend PRIVATE LibArchive::LibArchive "${ZSTD_LIBRARY}")
# Upstream interpreter path: no generated executable code / JIT.
target_compile_definitions(tigrzip_backend PRIVATE NOJIT)
if(WIN32)
  target_link_libraries(tigrzip_backend PRIVATE advapi32)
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
