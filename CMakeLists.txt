cmake_minimum_required(VERSION 3.16)
project(battlesnake LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Some Command Line Tools installs leave a stale usr/include/c++/v1 that
# shadows the SDK libc++ headers, so <algorithm> fails to resolve. When that
# happens, point the compiler at the SDK headers instead.
include(CheckCXXSourceCompiles)
check_cxx_source_compiles("#include <algorithm>\nint main(){return 0;}" BATTLESNAKE_HAVE_LIBCXX)
if(NOT BATTLESNAKE_HAVE_LIBCXX AND APPLE)
  execute_process(
    COMMAND xcrun --show-sdk-path
    OUTPUT_VARIABLE BATTLESNAKE_SDK
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE BATTLESNAKE_SDK_RESULT
  )
  set(BATTLESNAKE_LIBCXX "${BATTLESNAKE_SDK}/usr/include/c++/v1")
  if(BATTLESNAKE_SDK_RESULT EQUAL 0 AND EXISTS "${BATTLESNAKE_LIBCXX}/algorithm")
    message(STATUS "Using SDK libc++ headers: ${BATTLESNAKE_LIBCXX}")
    add_compile_options(-nostdinc++ -isystem "${BATTLESNAKE_LIBCXX}")
  endif()
endif()

# Header-only dependencies, vendored under third_party/:
#   cpp-httplib v0.69.0  (third_party/httplib.h)
#   nlohmann/json v3.12.0 (third_party/nlohmann/json.hpp)

add_executable(battlesnake
  src/main.cpp
  src/game.cpp
  src/snake.cpp
  src/sim.cpp
  src/search.cpp
)

add_executable(parse_test
  src/parse_test.cpp
  src/game.cpp
  src/snake.cpp
)

add_executable(sim_test
  src/sim_test.cpp
  src/game.cpp
  src/sim.cpp
)

add_executable(search_test
  src/search_test.cpp
  src/game.cpp
  src/snake.cpp
  src/sim.cpp
  src/search.cpp
)

add_executable(tune
  src/tune.cpp
  src/game.cpp
  src/snake.cpp
  src/sim.cpp
  src/search.cpp
)

add_executable(replay
  src/replay.cpp
  src/game.cpp
  src/snake.cpp
  src/sim.cpp
  src/search.cpp
)

target_include_directories(battlesnake PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}/third_party
)
target_include_directories(parse_test PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}/third_party
)
target_include_directories(sim_test PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}/third_party
)
target_include_directories(search_test PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}/third_party
)
target_include_directories(tune PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}/third_party
)
target_include_directories(replay PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}/third_party
)

find_package(Threads REQUIRED)
target_link_libraries(battlesnake PRIVATE Threads::Threads)

option(BATTLESNAKE_NATIVE "Pass -march=native for local builds" ON)
set(BATTLESNAKE_OPT_FLAGS -O3)
if(BATTLESNAKE_NATIVE AND NOT MSVC)
  list(APPEND BATTLESNAKE_OPT_FLAGS -march=native)
endif()

if(MSVC)
  target_compile_options(battlesnake PRIVATE /O2 /W4)
  target_compile_options(parse_test PRIVATE /W4)
  target_compile_options(sim_test PRIVATE /W4)
  target_compile_options(search_test PRIVATE /W4)
  target_compile_options(tune PRIVATE /O2 /W4)
  target_compile_options(replay PRIVATE /O2 /W4)
else()
  target_compile_options(battlesnake PRIVATE ${BATTLESNAKE_OPT_FLAGS} -Wall -Wextra -Wpedantic)
  target_compile_options(parse_test PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_options(sim_test PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_options(search_test PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_options(tune PRIVATE ${BATTLESNAKE_OPT_FLAGS} -Wall -Wextra -Wpedantic)
  target_compile_options(replay PRIVATE ${BATTLESNAKE_OPT_FLAGS} -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_test(NAME parse_test COMMAND parse_test)
add_test(NAME sim_test COMMAND sim_test)
add_test(NAME search_test COMMAND search_test)
