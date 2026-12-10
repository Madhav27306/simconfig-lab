# Vendor GoogleTest so a clean checkout does not depend on whichever copy
# happens to be on CMAKE_PREFIX_PATH. An ambient shared library (for example
# from another package manager) can configure successfully and then fail to
# load at runtime.
include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
  URL_HASH SHA256=7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(simconfig_tests
  diff_test.cpp
  graph_test.cpp
  layers_test.cpp
  loader_test.cpp
  summary_test.cpp
  validate_test.cpp
)
target_link_libraries(simconfig_tests PRIVATE simconfig::simconfig GTest::gtest_main)
add_dependencies(simconfig_tests simcfg)
target_compile_definitions(simconfig_tests PRIVATE
  SIMCONFIG_SAMPLES_DIR="${CMAKE_SOURCE_DIR}/samples"
  SIMCONFIG_SIMCFG="$<TARGET_FILE:simcfg>"
)

include(GoogleTest)
gtest_discover_tests(simconfig_tests)

add_test(
  NAME simcfg_summary_sample
  COMMAND simcfg summary ${CMAKE_SOURCE_DIR}/samples/urban_cut_in.textproto
)
set_tests_properties(simcfg_summary_sample PROPERTIES
  PASS_REGULAR_EXPRESSION "Scenario urban_cut_in"
)

add_test(
  NAME simcfg_inspect_sample
  COMMAND simcfg inspect
          --base ${CMAKE_SOURCE_DIR}/samples/base.textproto
          --scenario ${CMAKE_SOURCE_DIR}/samples/urban_cut_in.textproto
          --local ${CMAKE_SOURCE_DIR}/samples/local.textproto
)
set_tests_properties(simcfg_inspect_sample PROPERTIES
  PASS_REGULAR_EXPRESSION "initial_speed_mps = 6 \\(local:"
)

add_test(
  NAME simcfg_diff_sample
  COMMAND simcfg diff
          ${CMAKE_SOURCE_DIR}/samples/base.textproto
          ${CMAKE_SOURCE_DIR}/samples/urban_cut_in.textproto
)
set_tests_properties(simcfg_diff_sample PROPERTIES
  PASS_REGULAR_EXPRESSION "changed scenario.actors"
)

add_test(
  NAME simcfg_graph_sample
  COMMAND simcfg graph ${CMAKE_SOURCE_DIR}/samples/urban_cut_in.textproto
)
set_tests_properties(simcfg_graph_sample PROPERTIES
  PASS_REGULAR_EXPRESSION "label=\"extends\""
)

add_test(
  NAME simcfg_validate_sample
  COMMAND simcfg validate ${CMAKE_SOURCE_DIR}/samples/urban_cut_in.textproto
)
set_tests_properties(simcfg_validate_sample PROPERTIES
  PASS_REGULAR_EXPRESSION "^valid"
)
