cmake_minimum_required(VERSION 3.20)
project(PostOffice CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8 /W4)
    add_compile_definitions(NOMINMAX)
else()
    add_compile_options(-Wall -Wextra)
endif()

# Всё, кроме точки входа, собирается в библиотеку: её используют и тесты.
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS App/*.cpp)
list(REMOVE_ITEM CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/App/main.cpp)
add_library(post_lib STATIC ${CORE_SOURCES})
target_include_directories(post_lib PUBLIC App)

add_executable(post App/main.cpp)
target_link_libraries(post PRIVATE post_lib)

add_executable(post_tests
    tests/main.cpp
    tests/test_core.cpp
    tests/test_model.cpp
    tests/test_data.cpp
    tests/test_services.cpp
    tests/test_ui.cpp)
target_link_libraries(post_tests PRIVATE post_lib)

enable_testing()
add_test(NAME post_tests COMMAND post_tests)
