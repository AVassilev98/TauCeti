cmake_minimum_required(VERSION 3.2)
project(FCL_TestSuite C)

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/ DESTINATION include)

enable_testing()
add_subdirectory(tests)
