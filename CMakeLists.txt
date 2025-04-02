cmake_minimum_required(VERSION 3.20...3.31)
include(FetchContent)

project(VixEn
        DESCRIPTION "Modern 3D rendering engine built on Vulkan."
        LANGUAGES CXX)

# hard require C++23 with no compiler-specific extensions
#set(CMAKE_CXX_STANDARD 23)
#set(CMAKE_CXX_STANDARD_REQUIRED ON)
#set(CMAKE_CXX_EXTENSIONS OFF)

# fetch external dependencies

# library code
#add_subdirectory(libvixen-core) # core library
#add_subdirectory(libvixen-math) # math library
#add_subdirectory(libvixen-vk) # Vulkan library

# executable code
add_subdirectory(vixen) # engine/editor
