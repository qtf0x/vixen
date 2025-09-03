add_library(${PROJECT_NAME} SHARED)

target_sources(${PROJECT_NAME}
	PUBLIC
		FILE_SET
			CXX_MODULES
		FILES
			# primary module interface units
			vxn.cppm
			core/core.cppm
			math/math.cppm

			# module partition interface units
			core/Application.cppm
)
target_sources(${PROJECT_NAME}
	PRIVATE
		# module implemenation units
		core/Logging.cpp
		math/trig.cpp
)

# no include dirs needed for interface; private headers still accessible
target_include_directories(${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(${PROJECT_NAME}
	PUBLIC
		cxx_std_23
)
set_target_properties(${PROJECT_NAME}
	PROPERTIES
		CXX_STANDARD_REQUIRED ON
		CXX_EXTENSIONS OFF
		CXX_MODULE_STD ON
)

# GCC and Clang flags to enable modules
target_compile_options(${PROJECT_NAME}
	PRIVATE
		$<$<CXX_COMPILER_ID:GNU>:-fmodules-ts>
		$<$<CXX_COMPILER_ID:Clang>:-fmodules>
)

# use link-time optimization if available
include(CheckIPOSupported)
check_ipo_supported(RESULT result)
if(result)
	set_target_properties(${PROJECT_NAME}
		PROPERTIES
			INTERPROCEDURAL_OPTIMIZATION TRUE
	)
endif()
