cmake_minimum_required(VERSION 3.16)
project(HW5 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

foreach(role server client observer)
    add_executable(hotel_${role} src/${role}.c src/hotel.c)
    target_compile_options(hotel_${role} PRIVATE -Wall -Wextra -Wpedantic)
endforeach()
