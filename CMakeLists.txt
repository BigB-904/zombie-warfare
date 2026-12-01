cmake_minimum_required(VERSION 3.16)
project(zombie_warfare LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# SFML 3 if it is installed, otherwise SFML 2.6
find_package(SFML 3 COMPONENTS Graphics QUIET)
if(SFML_FOUND)
    set(SFML_LIBS SFML::Graphics)
else()
    find_package(SFML 2.6 COMPONENTS graphics window system REQUIRED)
    set(SFML_LIBS sfml-graphics sfml-window sfml-system)
endif()

add_executable(zombie-warfare src/main.cpp)
target_link_libraries(zombie-warfare PRIVATE ${SFML_LIBS})
# The game loads assets/ from the folder it runs in
set_target_properties(zombie-warfare PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_executable(run_tests tests/tests.cpp)
target_include_directories(run_tests PRIVATE src)
