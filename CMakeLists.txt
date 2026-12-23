cmake_minimum_required(VERSION 3.18)

project(libargs VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)

# includes
set(INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/Include/libargs/libargs.hpp")

# sources
set(SOURCES "")

# platform macros
set(PLATFORM_DEFINES "")

list(APPEND SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/Source/libargs.cpp)

# decl lib
add_library(${PROJECT_NAME} STATIC ${SOURCES} ${INCLUDES})

# props
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${SOURCES} ${INCLUDES})
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set_target_properties(${PROJECT_NAME} PROPERTIES
    DEBUG_POSTFIX "-dbg"
    PREFIX ""
    IMPORT_PREFIX ""
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
)

# includes
target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Include)

# macros
target_compile_definitions(${PROJECT_NAME} PUBLIC ${PLATFORM_DEFINES})
