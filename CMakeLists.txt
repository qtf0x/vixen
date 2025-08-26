# requires 3.30 for import std; use latest policies from 4.0
cmake_minimum_required(VERSION 3.30...4.0)

# see <https://github.com/Kitware/CMake/blob/[TAG]/Help/dev/experimental.rst#c-import-std-support/>
set(CMAKE_EXPERIMENTAL_CXX_IMPORT_STD "d0edc3af-4c50-42ea-a356-e2862fe7a444")

project(vxn
		VERSION 0.1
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
#		 add_subdirectory(docs)
	else()
		message(STATUS "Doxygen not found, not building docs")
	endif()
endif()

add_subdirectory(libs) # library code
add_subdirectory(apps) # executable code
