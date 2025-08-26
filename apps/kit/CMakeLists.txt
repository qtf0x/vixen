set(KIT_EXE_NAME ${PROJECT_NAME}-kit)
add_executable(${KIT_EXE_NAME} main.cpp)

target_compile_features(${KIT_EXE_NAME}
	PRIVATE
		cxx_std_23
)
set_target_properties(${KIT_EXE_NAME}
	PROPERTIES
		CXX_STANDARD_REQUIRED ON
		CXX_EXTENSIONS OFF
		CXX_MODULE_STD ON
)
target_compile_options(${KIT_EXE_NAME}
	PRIVATE
		$<$<CXX_COMPILER_ID:GNU>:-fmodules-ts>
		$<$<CXX_COMPILER_ID:Clang>:-fmodules>
)

target_link_libraries(${KIT_EXE_NAME}
	PRIVATE
		${PROJECT_NAME}
)

# use link-time optimization if available
include(CheckIPOSupported)
check_ipo_supported(RESULT result)
if(result)
	set_target_properties(${KIT_EXE_NAME}
		PROPERTIES
			INTERPROCEDURAL_OPTIMIZATION TRUE
	)
endif()
