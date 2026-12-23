cmake_minimum_required(VERSION 3.24)
project(XIRC)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIGURATION>")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIGURATION>")
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

#set(XIRC_SANITIZE_FLAGS -fsanitize=address,undefined)
set(XIRC_SANITIZE_FLAGS -g -fsanitize=thread)

set(XIRC_COMPILE_FLAGS -Wall -Wold-style-cast -Wformat-signedness -fconcepts-diagnostics-depth=2 ${XIRC_SANITIZE_FLAGS})

#add_subdirectory(vendor EXCLUDE_FROM_ALL)
add_subdirectory(src)
#add_subdirectory(tests)
