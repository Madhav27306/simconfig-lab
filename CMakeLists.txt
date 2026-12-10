cmake_minimum_required(VERSION 3.24)

project(SimConfigLab
  VERSION 0.1.0
  DESCRIPTION "Simulation scenario configuration library and CLI"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Protobuf CONFIG REQUIRED)

set(SIMCONFIG_PROTO
  ${CMAKE_CURRENT_SOURCE_DIR}/proto/simconfig/v1/scenario.proto)
set(SIMCONFIG_GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${SIMCONFIG_GENERATED_DIR})

add_library(simconfig
  src/diff.cpp
  src/document_io.cpp
  src/format.cpp
  src/graph.cpp
  src/layers.cpp
  src/loader.cpp
  src/merge.cpp
  src/parse.cpp
  src/provenance.cpp
  src/summary.cpp
  src/validate.cpp
)
add_library(simconfig::simconfig ALIAS simconfig)

protobuf_generate(
  TARGET simconfig
  LANGUAGE cpp
  PROTOS ${SIMCONFIG_PROTO}
  IMPORT_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/proto
  PROTOC_OUT_DIR ${SIMCONFIG_GENERATED_DIR}
  OUT_VAR SIMCONFIG_PROTO_SRCS
)
set_source_files_properties(${SIMCONFIG_PROTO_SRCS} PROPERTIES
  COMPILE_OPTIONS "-w"
  GENERATED TRUE
)

target_include_directories(simconfig
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${SIMCONFIG_GENERATED_DIR}>
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(simconfig PUBLIC protobuf::libprotobuf)
target_compile_features(simconfig PUBLIC cxx_std_17)

set(SIMCONFIG_WARN_SOURCES
  src/diff.cpp
  src/document_io.cpp
  src/format.cpp
  src/graph.cpp
  src/layers.cpp
  src/loader.cpp
  src/merge.cpp
  src/parse.cpp
  src/provenance.cpp
  src/summary.cpp
  src/validate.cpp
  apps/simcfg/main.cpp
  tests/diff_test.cpp
  tests/graph_test.cpp
  tests/layers_test.cpp
  tests/loader_test.cpp
  tests/summary_test.cpp
  tests/validate_test.cpp
)
set_source_files_properties(${SIMCONFIG_WARN_SOURCES} PROPERTIES
  COMPILE_OPTIONS "-Wall;-Wextra;-Wpedantic"
)

add_executable(simcfg apps/simcfg/main.cpp)
target_link_libraries(simcfg PRIVATE simconfig::simconfig)

option(SIMCONFIG_BUILD_TESTS "Build GoogleTest unit tests" ON)
if(SIMCONFIG_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
