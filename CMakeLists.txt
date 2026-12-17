cmake_minimum_required(VERSION 3.16)
project(Lab4 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(serial STATIC serial.cpp)

add_executable(logger main.cpp decoder.cpp storage.cpp)
target_link_libraries(logger PRIVATE serial)

add_executable(simulator simulator.cpp)
target_link_libraries(simulator PRIVATE serial)

if(WIN32)
    if(MINGW)
        target_link_options(logger PRIVATE -static)
        target_link_options(simulator PRIVATE -static)
    endif()
endif()

add_executable(decoder_test decoder_test.cpp decoder.cpp)
target_link_libraries(decoder_test PRIVATE serial)

add_executable(storage_test storage_test.cpp storage.cpp)
target_link_libraries(storage_test PRIVATE serial)
