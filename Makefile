TARGET = app
SRC_FILES = vixen/main.cpp vixen/VulkanEngine.cpp vixen/Camera.cpp vixen/ArcballCamera.cpp vixen/Utils.cpp vixen/vk_initializers.cpp vixen/vk_images.cpp vixen/vk_builders/ImageBuilder.cpp vixen/vk_builders/ImageViewBuilder.cpp vixen/vk_builders/DescriptorSetLayoutBuilder.cpp vixen/DescriptorAllocator.cpp vixen/vk_builders/ShaderModuleBuilder.cpp vixen/vk_builders/PipelineLayoutBuilder.cpp vixen/vk_builders/ComputePipelineBuilder.cpp vixen/vk_builders/ObjectManager.cpp vixen/vk_builders/GraphicsPipelineBuilder.cpp vixen/vk_builders/BufferBuilder.cpp vixen/SceneLoader.cpp vixen/DescriptorAllocatorGrowable.cpp vixen/DescriptorWriter.cpp vixen/vk_builders/TextureBuilder.cpp vixen/vk_builders/SamplerBuilder.cpp vixen/GLTFMetallicRoughness.cpp vixen/scene_graph/MeshNode.cpp vixen/scene_graph/Node.cpp
OBJECTS = $(SRC_FILES:.cpp=.o)
SHADER_DIR = assets/shaders/
SHADER_OBJECTS = $(SHADER_DIR)vert.spv $(SHADER_DIR)frag.spv $(SHADER_DIR)gradient.spv $(SHADER_DIR)gradient_y.comp.spv $(SHADER_DIR)gradient_x.comp.spv $(SHADER_DIR)colored_triangle.vert.spv $(SHADER_DIR)colored_triangle.frag.spv $(SHADER_DIR)colored_triangle_mesh.vert.spv $(SHADER_DIR)tex_image.frag.spv $(SHADER_DIR)mesh.vert.spv $(SHADER_DIR)mesh.frag.spv $(SHADER_DIR)infinite_grid.vert.spv $(SHADER_DIR)infinite_grid.frag.spv
#INCLUDE_DIRS = -Ideps/imgui/ -Ideps/imgui/backends -Ideps/imgui/misc/cpp -Ideps/fastgltf/include/

CFLAGS = -std=c++23 -O0 -g
LDFLAGS = -lglfw -lvulkan -ldl -lpthread -lX11 -lXxf86vm -lXrandr -lXi -lglm -limgui -lfastgltf
#CCFLAGS_SANITIZER = -fsanitize=address -fsanitize=pointer-compare -fsanitize=pointer-subtract -fsanitize=leak -fsanitize=undefined

export ASAN_OPTIONS=detect_invalid_pointer_pairs=2

all: $(TARGET)

$(TARGET): $(OBJECTS)
	g++ -o $@ $(CCFLAGS_SANITIZER) $^ $(LDFLAGS)

.cpp.o:
	g++ $(DEBUG) $(CFLAGS) $(CCFLAGS_SANITIZER) -o $@ -c $<

shaders:
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)vert.spv $(SHADER_DIR)shader.vert
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)frag.spv $(SHADER_DIR)shader.frag
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)comp.spv $(SHADER_DIR)shader.comp
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)gradient.spv $(SHADER_DIR)gradient.comp
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)gradient_y.comp.spv $(SHADER_DIR)gradient_y.comp
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)gradient_x.comp.spv $(SHADER_DIR)gradient_x.comp
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)colored_triangle.vert.spv $(SHADER_DIR)colored_triangle.vert
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)colored_triangle.frag.spv $(SHADER_DIR)colored_triangle.frag
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)colored_triangle_mesh.vert.spv $(SHADER_DIR)colored_triangle_mesh.vert
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)tex_image.frag.spv $(SHADER_DIR)tex_image.frag
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)mesh.vert.spv $(SHADER_DIR)mesh.vert
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)mesh.frag.spv $(SHADER_DIR)mesh.frag
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)infinite_grid.vert.spv $(SHADER_DIR)infinite_grid.vert
	glslc --target-env=vulkan1.3 -o $(SHADER_DIR)infinite_grid.frag.spv $(SHADER_DIR)infinite_grid.frag

test: shaders $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) $(OBJECTS) $(SHADER_OBJECTS)

.PHONY: all shaders test clean
