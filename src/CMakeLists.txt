# note that headers are optional, and do not affect add_library, but they will
# not show up in IDEs unless they are listed in add_library

#file(GLOB HEADER_LIST CONFIGURE_DEPENDS
#        "${PROJECT_SOURCE_DIR}/include/vixen/*.hpp")
set(HEADER_LIST "${ViXEn_SOURCE_DIR}/include/vixen/vixen.hpp")

# make an automatic library - will be static or dynamic based on user setting
add_library(libvixen vixen.cpp ${HEADER_LIST})

# we need this directory, and users of our library will need it too
target_include_directories(libvixen PUBLIC ../include)

target_link_libraries(libvixen
        PRIVATE glfw vulkan fastgltf
        PUBLIC glm
)

# hard require C++23 with no compiler-specific extensions
target_compile_features(libvixen PUBLIC cxx_std_23)
set_target_properties(libvixen PROPERTIES
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

# use link-time optimization if available (TODO: Do this in release only.)
include(CheckIPOSupported)
check_ipo_supported(RESULT result)
if(result)
    set_target_properties(libvixen PROPERTIES INTERPROCEDURAL_OPTIMIZATION TRUE)
endif()

# IDEs should put the headers in a nice place
source_group(
        TREE "${PROJECT_SOURCE_DIR}/include"
        PREFIX "Header Files"
        FILES ${HEADER_LIST}
)
