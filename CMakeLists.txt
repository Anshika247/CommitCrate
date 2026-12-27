cmake_minimum_required(VERSION 3.16)
project(CommitCrate VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(commitcrate_core STATIC
    src/HashManager.cpp src/FileManager.cpp src/RepositoryManager.cpp
    src/StagingArea.cpp src/CommitManager.cpp src/BranchManager.cpp
    src/DiffEngine.cpp src/RestoreManager.cpp src/CommandParser.cpp)
target_include_directories(commitcrate_core PUBLIC include)
if(NOT MSVC)
    target_compile_options(commitcrate_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(commitcrate src/main.cpp)
target_link_libraries(commitcrate PRIVATE commitcrate_core)

add_executable(commitcrate_tests tests/tests.cpp)
target_link_libraries(commitcrate_tests PRIVATE commitcrate_core)

# Static runtime, so the .exe also runs outside the MSYS2 terminal.
if(MINGW)
    target_link_options(commitcrate PRIVATE -static)
    target_link_options(commitcrate_tests PRIVATE -static)
endif()

enable_testing()
add_test(NAME commitcrate_tests COMMAND commitcrate_tests)
