cmake_minimum_required(VERSION 3.16)
project(aura_native LANGUAGES CXX)

add_library(aura_resources STATIC src/img_archive.cpp)
target_compile_features(aura_resources PUBLIC cxx_std_17)
target_include_directories(aura_resources PUBLIC include)
set_target_properties(aura_resources PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(CTest)
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_executable(img_archive_test tests/img_archive_test.cpp)
    target_link_libraries(img_archive_test PRIVATE aura_resources)
    add_test(NAME img_archive COMMAND img_archive_test)
endif()
