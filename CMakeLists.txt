# requires 3.20, tested through 4.0
cmake_minimum_required(VERSION 3.20...4.0)

project(ViXEn
        VERSION 0.9
        DESCRIPTION "Modern 3D rendering engine built on Vulkan"
        LANGUAGES CXX)

# only do these if this is the main project, not if included via add_subdirectory
if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)

    # could set globals like CMAKE_CXX_STANDARD, CMAKE_POSITION_INDEPENDENT_CODE here

    # nicely support folders in IDEs
    set_property(GLOBAL PROPERTY USE_FOLDERS ON)

    # docs only available if this is the main app
    find_package(Doxygen)
    if(Doxygen_FOUND)
#        add_subdirectory(docs)
    else()
        message(STATUS "Doxygen not found, not building docs")
    endif()
endif()

# fetch external dependencies
#include(FetchContent)

# library code
add_subdirectory(src)

# executable code
add_subdirectory(apps)

add_subdirectory(vixen)
