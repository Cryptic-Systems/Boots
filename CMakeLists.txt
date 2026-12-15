cmake_minimum_required(VERSION 3.20)
project(Boots LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# Pin Psychic to an exact commit hash, not a moving branch.
# TODO: replace with the reviewed commit hash (or a signed release tag).
FetchContent_Declare(
  psychic
  GIT_REPOSITORY https://github.com/Cryptic-Systems/Psychic.git
  GIT_TAG        v0.7.0
)
FetchContent_MakeAvailable(psychic)

add_library(boots_safety INTERFACE)
target_include_directories(boots_safety INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Example executable once src/main.cpp exists:
# add_executable(boots_demo src/main.cpp)
# target_link_libraries(boots_demo PRIVATE boots_safety dsp_engine_static)
