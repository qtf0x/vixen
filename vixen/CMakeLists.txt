set(IMGUI_DIR ${PROJECT_SOURCE_DIR}/extern/imgui)

add_executable(vxnkit
        # ImGui
        ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
        ${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_demo.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp
        # -----
        ArcballCamera.cpp
        Camera.cpp
        DescriptorAllocator.cpp
        DescriptorAllocatorGrowable.cpp
        DescriptorWriter.cpp
        FreeflyCamera.cpp
        GLTFMetallicRoughness.cpp
        LoadedGLTF.cpp
        main.cpp
        scene_graph/MeshNode.cpp
        scene_graph/Node.cpp
        scene_graph/SceneGraph.cpp
        SceneLoader.cpp
        Utils.cpp
        vectors.cpp
        vk_builders/AllocationBuilder.cpp
        vk_builders/BufferBuilder.cpp
        vk_builders/ComputePipelineBuilder.cpp
        vk_builders/DescriptorSetLayoutBuilder.cpp
        vk_builders/GraphicsPipelineBuilder.cpp
        vk_builders/ImageBuilder.cpp
        vk_builders/ImageViewBuilder.cpp
        vk_builders/ObjectManager.cpp
        vk_builders/PipelineLayoutBuilder.cpp
        vk_builders/SamplerBuilder.cpp
        vk_builders/ShaderModuleBuilder.cpp
        vk_builders/TextureBuilder.cpp
        vk_images.cpp
        vk_initializers.cpp
        Engine.cpp
        widgets.cpp
        ArcballCam.cpp
)

# hard require C++23 with no compiler-specific extensions
target_compile_features(vxnkit PUBLIC cxx_std_23)
set_target_properties(vxnkit PROPERTIES
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

target_include_directories(vxnkit PRIVATE
        ${IMGUI_DIR}
        ${IMGUI_DIR}/backends
        "${PROJECT_SOURCE_DIR}/extern/nfd/src/include/"
        "${PROJECT_SOURCE_DIR}"
)

target_link_libraries(vxnkit PRIVATE
        glfw
        vulkan
        glm
        fastgltf
        # CMake actually prefers listing the full path like this I'm not joking
        "${PROJECT_SOURCE_DIR}/extern/nfd/build/lib/Release/x64/libnfd.a"
)

# use link-time optimization if available (TODO: Do this in release only.)
include(CheckIPOSupported)
check_ipo_supported(RESULT result)
if(result)
    set_target_properties(vxnkit PROPERTIES INTERPROCEDURAL_OPTIMIZATION TRUE)
endif()
