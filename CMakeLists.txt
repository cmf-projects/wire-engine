# Protocol frames. backtest-engine and trading-engine add_subdirectory this
# directory; it does not configure the venue.
#
# Opened on its own (clangd, `make build`), the block below is the project.
# Parents already called project(), so that block stays off there.
#
# The alias lives here. Callers in this directory and below see cmf::wire.
# A parent CMakeLists links the real target cmf_wire: an alias created in a
# subdirectory is not visible to the parent.

cmake_minimum_required(VERSION 3.14)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(wire-engine
    VERSION 0.1.0
    DESCRIPTION "Protocol frames shared by the venue and the trading engine"
    LANGUAGES CXX)
  set(CMAKE_CXX_STANDARD 23)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
  if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
  endif()
endif()

find_package(Threads REQUIRED)

add_library(cmf_wire
  src/transport/uds_framing.cc
  src/transport/bus_framing.cc
  src/transport/shm_queue.cc
  src/transport/spsc_bus.cc)
add_library(cmf::wire ALIAS cmf_wire)

target_include_directories(cmf_wire
  PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(cmf_wire PUBLIC cxx_std_23)
target_link_libraries(cmf_wire PUBLIC Threads::Threads)

# shm_open lives in librt on older glibc; unused where it is already in libc.
find_library(CMF_LIBRT rt)
if(CMF_LIBRT)
  target_link_libraries(cmf_wire PUBLIC ${CMF_LIBRT})
endif()

if(MSVC)
  target_compile_options(cmf_wire PRIVATE /W4)
else()
  target_compile_options(cmf_wire PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  include(CTest)
  if(BUILD_TESTING)
    add_executable(slot_observation_test tests/slot_observation_test.cc)
    target_link_libraries(slot_observation_test PRIVATE cmf_wire)
    add_test(NAME slot_observation COMMAND slot_observation_test)
    add_executable(source_timestamp_test tests/source_timestamp_test.cc)
    target_link_libraries(source_timestamp_test PRIVATE cmf_wire)
    add_test(NAME source_timestamp COMMAND source_timestamp_test)
  endif()
endif()
