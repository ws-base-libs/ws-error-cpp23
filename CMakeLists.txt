cmake_minimum_required(VERSION 3.28)
project(ws_error_cpp23 VERSION 0.2.0 LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
  set(CMAKE_CXX_STANDARD 23)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
endif()

option(WS_ERROR_BUILD_TESTS "Build ws-error-cpp23 standalone tests" ${PROJECT_IS_TOP_LEVEL})
set(WS_ERROR_DEFAULT_TEST_TIMEOUT 5 CACHE STRING "Default per-test CTest timeout in seconds")

add_library(ws-error-cpp23 INTERFACE)
add_library(ws::error ALIAS ws-error-cpp23)

target_compile_features(ws-error-cpp23 INTERFACE cxx_std_23)
target_include_directories(ws-error-cpp23
  INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

if(WS_ERROR_BUILD_TESTS)
  add_library(ws-error-cpp23-compile-check STATIC
    tests/error_test.cpp
  )
  target_link_libraries(ws-error-cpp23-compile-check PRIVATE ws::error)
  target_compile_definitions(ws-error-cpp23-compile-check PRIVATE WS_ERROR_COMPILE_CHECK_ONLY)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(ws-error-cpp23-compile-check PRIVATE -Wall -Wextra -Werror)
  endif()

  if(NOT EMSCRIPTEN)
    include(CTest)
    if(BUILD_TESTING)
      find_package(Catch2 3.7.0 CONFIG REQUIRED)
      include(Catch)

      add_executable(ws-error-cpp23-tests
        tests/error_test.cpp
      )
      target_link_libraries(ws-error-cpp23-tests
        PRIVATE
          ws::error
          Catch2::Catch2WithMain
      )
      if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(ws-error-cpp23-tests PRIVATE -Wall -Wextra -Werror)
      endif()

      catch_discover_tests(ws-error-cpp23-tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES
          TIMEOUT ${WS_ERROR_DEFAULT_TEST_TIMEOUT}
      )
    endif()
  endif()
endif()
