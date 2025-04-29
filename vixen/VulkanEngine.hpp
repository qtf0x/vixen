#pragma once

// ImGui will handle including GLFW and Vulkan
// #include <imgui.h>
// include main header before backends
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>
#include <imgui_stdlib.h> // for std::string support

// #define VK_USE_PLATFORM_WAYLAND_KHR
// #define GLFW_INCLUDE_VULKAN // GLFW will include vulkan.h itself
// #include <GLFW/glfw3.h>
// #define GLFW_EXPOSE_NATIVE_WAYLAND
// #include <GLFW/glfw3native.h>

#include "Camera.hpp"
#include "DescriptorAllocator.hpp"
#include "DescriptorAllocatorGrowable.hpp"
#include "GLTFMetallicRoughness.hpp"
#include "SceneLoader.hpp"
#include "vk_builders/ObjectManager.hpp"
#include "vk_types.hpp"

#include "scene_graph/Node.hpp"
#include "scene_graph/types.hpp"

#include <functional>
#include <memory> // for shared_ptr
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace vxn {

class VulkanEngine {
  public:
    VulkanEngine();
    ~VulkanEngine();

    void run(void);

    uint32_t get_current_frame() const;

    /**
     * Provides a temporary command buffer for recording commands that should be
     * submitted to the device immediately. Blocks until commands are executed.
     */
    void
    immediate_submit(const vkutils::CommandType type,
                     std::function<void(VkCommandBuffer)>&& recordCommands);

    /**
     * Creates, fills, and uploads index/vertex buffers for a mesh to the
     * device. Blocks until upload is complete. Returns buffer/memory handles
     * for both, and device address for vertex buffer.
     */
    vkutils::GPUMeshBuffers
    upload_mesh(std::span<const uint32_t> indices,
                std::span<const vkutils::Vertex> vertices);

    auto
    uploadMaterial(vkutils::MaterialPass passType,
                   const GLTFMetallicRoughness::Resources& resources,
                   vkutils::DescriptorAllocatorGrowable& descriptorAllocator)
        -> vkutils::MaterialInstance;

    VkDevice get_logical_device() const;
    VkPhysicalDevice get_physical_device() const;

    auto getErrorTexture() const -> vkutils::AllocatedImage;
    auto getDefaultTexture() const -> vkutils::AllocatedImage;
    auto getDefaultEmissiveTexture() const -> vkutils::AllocatedImage;
    auto getDefaultSampler() const -> VkSampler;

    auto getGlobalAllocator() const -> VmaAllocator;

    auto getQueueFamilies() const -> vkutils::QueueFamilyIndices;

    vkutils::ObjectManager& get_global_manager();

    VkDescriptorSetLayout get_scene_layout() const;

    vkutils::AllocatedImage getColorAttachment() const;

    vkutils::AllocatedImage getDepthAttachment() const;

    VkSampleCountFlagBits getMsaaSamples() const;
    f32 getSampleShadingMinFrac() const;

  private:
    vkutils::EngineStats _engineStats = {};

    bool _drawGrid = true;
    VkBool32 _materialAlbedo = VK_TRUE;
    VkBool32 _materialRoughness = VK_TRUE;
    VkBool32 _materialMetallic = VK_TRUE;
    VkBool32 _materialOcclusion = VK_TRUE;
    VkBool32 _materialEmissive = VK_TRUE;
    VkBool32 _materialNormal = VK_TRUE;
    VkBool32 _lightAttenuation = VK_TRUE;
    Camera::ProjectionType _cameraProjection =
        Camera::ProjectionType::PERSPECTIVE;

    std::vector<std::shared_ptr<vkutils::Mesh>> _testMeshes;
    bool _meshLoaded = false;
    std::unordered_set<std::filesystem::path> _glbFiles;
    std::unordered_set<std::filesystem::path> _hdriFiles;
    std::filesystem::path _selectedGlb;
    std::filesystem::path _selectedHDRi;

    // scene graph constructs
    SceneLoader _sceneLoader = {};
    sg::DrawList _mainDrawList = {};
    std::unordered_map<std::string, std::shared_ptr<sg::Node>> _loadedNodes;

    std::unordered_map<std::filesystem::path, std::shared_ptr<LoadedGLTF>>
        _loadedScenes;
    std::shared_ptr<LoadedGLTF> _currentScene = {};

    std::unordered_map<std::filesystem::path, vkutils::Mesh> _loadedObjects;

    void _update_scene();

    // for infinite grid
    vkutils::AllocatedBuffer _gridIndices = {};

    // for managing object lifetimes
    vkutils::ObjectManager _globalObjects;
    vkutils::ObjectManager _swapchainObjects;

    VmaAllocator allocator;

    // draw resources
    std::unordered_map<VkSampleCountFlagBits, vkutils::AllocatedImage>
        multisampledColorAttachments;
    std::unordered_map<VkSampleCountFlagBits, vkutils::AllocatedImage>
        multisampledDepthAttachments;
    vkutils::AllocatedImage stagingImage;
    VkImageView stagingImageNoAlphaView = VK_NULL_HANDLE;
    VkExtent2D _drawExtent = {0U, 0U}; // area of staging image to draw into
    VkExtent2D _viewportExt = {0U, 0U};
    float _renderScale = 1.f; // ratio internal/external resolution

    VkDescriptorSet _editorViewportDS = VK_NULL_HANDLE;

    /**
     * @brief Choose new internal render resolution. Canvas stays fixed size,
     * then: If swapchain images are smaller than the canvas, render into a
     * corner of it and copy directly over. If swapchain images are larger,
     * render onto the whole canvas and let blit perform low-quality upscaling
     * during the copy.
     * @note The choice made is scaled by VulkanEngine::_resolutionScale.
     */
    void _calculateInternalResolution();

    // descriptor sets
    vkutils::DescriptorAllocatorGrowable _globalDescriptorAllocator;

    VkDescriptorSetLayout _stagingImageDescriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorSet _stagingImageDescriptorSet = VK_NULL_HANDLE;

    VkDescriptorSetLayout _meshDescriptorSetLayout = VK_NULL_HANDLE;

    vkutils::GPUSceneData _sceneDataUBO;
    VkDescriptorSetLayout _gpuSceneDataDescriptorLayout = VK_NULL_HANDLE;

    VkDescriptorSetLayout _singleImageDescriptorLayout = VK_NULL_HANDLE;

    VkDescriptorSetLayout _descriptorLayoutHDRCubemap = VK_NULL_HANDLE;
    VkDescriptorSet _descriptorSetHDRCubemap = VK_NULL_HANDLE;

    VkDescriptorSetLayout _singleCubemapLayout = VK_NULL_HANDLE;
    // VkDescriptorSet _singleCubemapSet = VK_NULL_HANDLE;

    VkDescriptorSetLayout _HDRSpecularBrdfLayout = VK_NULL_HANDLE;
    VkDescriptorSet _HDRSpecularBrdfSet = VK_NULL_HANDLE;

    // pipelines
    VkPipelineLayout _meshPipelineLayout = VK_NULL_HANDLE;
    VkPipeline _meshPipeline = VK_NULL_HANDLE;

    VkPipelineLayout _gridPipelineLayout = VK_NULL_HANDLE;
    VkPipeline _gridPipeline = VK_NULL_HANDLE;

    vkutils::Pipeline _pipelineHDRCubemap = {};
    vkutils::Pipeline _pipelineIrradianceConvolution = {};
    vkutils::Pipeline _HDRSpecularRoughnessPL = {};
    vkutils::Pipeline _HDRSpecularBrdfPL = {};

    vkutils::Pipeline _skyboxPipeline = {};

    VkFormat _HDRiFormat = VK_FORMAT_R32G32B32A32_SFLOAT;
    VkFormat _HDRCubemapFormat = VK_FORMAT_R32G32B32A32_SFLOAT;
    VkFormat _HDRSpecularBrdfFormat = VK_FORMAT_R32G32_SFLOAT;
    VkExtent2D _HDRCubemapExtent = {2048, 2048};
    VkExtent2D _HDRIrradianceExtent = {32, 32};
    VkExtent2D _HDRSpecularRoughnessExtent = {128, 128};
    VkExtent2D _HDRSpecularBrdfExtent = {512, 512};

    u32 _HDRSpecularRoughnessMips = 5u;

    vkutils::AllocatedImage _HDRSpecularBrdfLUT = {};

    std::unordered_map<std::filesystem::path, vkutils::EnvironmentMapHDR>
        _environmentMaps;

    vkutils::GPUMeshBuffers _loadedModel = {};

    void _initPipelines();
    void _initBackgroundPipelines();
    void _initMeshPipeline();
    void _initGridPipeline();
    void _initHDRPipelines();
    void _initSkyboxPipeline();

    // materials
    vkutils::MaterialInstance _defaultMaterial = {};
    GLTFMetallicRoughness _metalRoughMaterial = {};

    // Compute Effects and Push Constants
    // struct ComputeEffect;
    // std::vector<ComputeEffect> _backgroundEffects;
    // int _currentBackgroundEffect = 0;
    float _modelScale = 1.f;

    static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;
    // uint32_t currentFrame = 0;
    uint32_t frameCounter = 0;

    Camera* _camera = nullptr;
    int mouseLeftButtonState = 0;
    double cursorX = 0.f, cursorY = 0.f;

    GLFWwindow* window = nullptr; // the actual window
    bool framebufferResized = false;

    VkInstance instance =
        VK_NULL_HANDLE; // contains all state for interaction with driver
    VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    vxn::vkutils::QueueFamilyIndices queueFamilies{};
    VkDevice logicalDevice = VK_NULL_HANDLE;
    VkQueue graphicsQueue = VK_NULL_HANDLE;
    VkQueue presentQueue = VK_NULL_HANDLE;
    VkQueue transferQueue = VK_NULL_HANDLE;

    VkSurfaceKHR surface = VK_NULL_HANDLE;

    VkSwapchainKHR swapChain = VK_NULL_HANDLE;
    std::vector<VkImage> swapChainImages;
    std::vector<VkImageView> swapChainImageViews;
    VkFormat swapChainImageFormat = VK_FORMAT_UNDEFINED;
    VkExtent2D swapChainExtent = {0, 0};
    std::vector<VkFramebuffer> swapChainFramebuffers;

    VkRenderPass renderPass = VK_NULL_HANDLE;
    VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VkPipeline graphicsPipeline = VK_NULL_HANDLE;

    // VkCommandPool graphicsCommandPool = VK_NULL_HANDLE;
    // VkCommandPool transferCommandPool = VK_NULL_HANDLE;

    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;

    /* -- Immediate Submit Resources -- */

    VkFence _immFence = VK_NULL_HANDLE;
    VkCommandPool _immGraphicsCommandPool = VK_NULL_HANDLE;
    VkCommandPool _immTransferCommandPool = VK_NULL_HANDLE;

    /* -------------------------------- */

    /* -- Per-Frame Data -- */

    std::array<vkutils::ObjectManager, MAX_FRAMES_IN_FLIGHT> perFrameObjects;

    std::array<VkBuffer, MAX_FRAMES_IN_FLIGHT> uniformBuffers;
    std::array<VkDeviceMemory, MAX_FRAMES_IN_FLIGHT> uniformBuffersMemory;
    std::array<void*, MAX_FRAMES_IN_FLIGHT> uniformBuffersMapped;

    std::array<VkDescriptorSet, MAX_FRAMES_IN_FLIGHT> descriptorSets;
    std::array<vkutils::DescriptorAllocatorGrowable, MAX_FRAMES_IN_FLIGHT>
        frameDescriptors;

    std::array<VkCommandPool, MAX_FRAMES_IN_FLIGHT> frameCommandPools;
    std::array<VkCommandBuffer, MAX_FRAMES_IN_FLIGHT> commandBuffers;

    // image acquired from swapchain, ready for rendering
    std::array<VkSemaphore, MAX_FRAMES_IN_FLIGHT> imageAvailableSemaphores;

    // rendering has finished, presentation can happen
    std::array<VkSemaphore, MAX_FRAMES_IN_FLIGHT> renderFinishedSemaphores;

    // need to block host to ensure we only render one frame at a time
    std::array<VkFence, MAX_FRAMES_IN_FLIGHT> inFlightFences;

    /* -------------------- */

    uint32_t textureMipLevels = 0;
    vxn::vkutils::AllocatedImage textureImage;
    // VkImage textureImage = VK_NULL_HANDLE;
    // VkDeviceMemory textureImageMemory = VK_NULL_HANDLE;
    // VkImageView textureImageView = VK_NULL_HANDLE;
    VkSampler textureSampler = VK_NULL_HANDLE;

    vkutils::AllocatedImage _defaultTextureWhite = {};
    vkutils::AllocatedImage _defaultTextureBlack = {};
    vkutils::AllocatedImage _defaultTextureGray = {};
    vkutils::AllocatedImage _errorTexture = {};
    VkSampler _defaultSamplerNearest = VK_NULL_HANDLE;
    VkSampler _defaultSamplerLinear = VK_NULL_HANDLE;

    VkBuffer vertexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory vertexBufferMemory = VK_NULL_HANDLE;
    VkBuffer indexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory indexBufferMemory = VK_NULL_HANDLE;

    VkImage colorImage = VK_NULL_HANDLE;
    VkDeviceMemory colorImageMemory = VK_NULL_HANDLE;
    VkImageView colorImageView = VK_NULL_HANDLE;

    /* -- Assets and Data -- */

    VkSampleCountFlagBits msaaSamples = VK_SAMPLE_COUNT_1_BIT;
    std::vector<VkSampleCountFlagBits> _renderAvailSampleCounts;
    bool sampleShadingEnabled = false;
    const f32 sampleShadingMinFrac = 0.8f;

  private:
    /**
     * Initialize GLFW and create a window.
     */
    void initWindow(void);

    /**
     * Call initializers for Vulkan objects.
     */
    void initVulkan(void);

    /**
     * Sets up resources for Dear ImGui and intializes the implemenation
     * backends.
     */
    void _init_imgui();

    /**
     * Initializes engine descriptor allocators and allocates initial descriptor
     * sets from them.
     */
    void initDescriptors();

    void _init_default_data();

    /**
     * Write descriptor handles to descriptor sets. Can be called again if
     * handles change.
     */
    void _configureDescriptors();

    void initCamera(void);

    /**
     * Render frames until the window closes.
     */
    void mainLoop(void);

    /**
     * Deallocate any resources used, in reverse order of creation,
     * preferablly.
     */
    void cleanup(void);

    /**
     * GLFW callback for window resizes. Has to be static, b/c GLFW doesn't
     * know about this class.
     */
    static void framebufferResizeCallback(GLFWwindow* window, int width,
                                          int height);

    static void mouseScrollCallback(GLFWwindow* window, double xoffset,
                                    double yoffset);

    static void mouseButtonCallback(GLFWwindow* window, int button, int action,
                                    int mods);

    static void mouseMoveCallback(GLFWwindow* window, double xpos, double ypos);

    static void keyCallback(GLFWwindow* window, int key, int scancode,
                            int action, int mods);

    /**
     * Wrapper to load and call vkCreateDebugUtilsMessengerEXT. Since it's
     * an extension function, it does not get loaded automatically and thus
     * we must look up its address manually.
     */
    static VkResult CreateDebugUtilsMessengerEXT(
        const VkInstance instance,
        const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo,
        const VkAllocationCallbacks* pAllocator,
        VkDebugUtilsMessengerEXT* pDebugMessenger);

    /**
     * Wrapper to load and call vkDestroyDebugUtilsMessengerEXT. Since it's
     * an extension function, it does not get loaded automatically and thus
     * we must look up its address manually.
     */
    static void DestroyDebugUtilsMessengerEXT(
        const VkInstance instance,
        const VkDebugUtilsMessengerEXT& debugMessenger,
        const VkAllocationCallbacks* pAllocator);

    /**
     * Helper to fill in VkDebugUtilsMessengerCreateInfoEXT struct.
     */
    void populateDebugMessengerCreateInfo(
        VkDebugUtilsMessengerCreateInfoEXT& createInfo);

    /**
     * Create debug messenger to handle callbacks.
     */
    void setupDebugMessenger(void);

    /**
     * Create Vulkan instance for entire app.
     */
    void createInstance(void);

    /**
     * Get a list of extensions required by the application and its
     * subsystems (i.e., GLFW).
     */
    std::vector<const char*> getRequiredExtensions(void);

    /**
     * Determines whether the list of requested extensions is present in the
     * list of available extensions given by the hardware.
     */
    bool checkExtensionSupport(const std::vector<const char*>& requested);

    /**
     * Determines whether the requested validation layers are supported by
     * the driver.
     */
    bool checkValidationLayerSupport(void);

    /**
     * Debug callback.
     */
    static VKAPI_ATTR VkBool32 VKAPI_CALL
    debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
                  VkDebugUtilsMessageTypeFlagsEXT messageType,
                  const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
                  void* pUserData);

    /**
     * Create a surface to draw to and associate it with the GLFW window.
     */
    void createSurface(void);

    /**
     * Look for and select a graphics card in the system that supports the
     * features we need.
     */
    void pickPhysicalDevice(void);

    /**
     * Determine if a given physical device is suitable for the operations
     * we want to perform.
     */
    bool isDeviceSuitable(const VkPhysicalDevice& device);

    /**
     * Check which queue families are supported by the device.
     */
    vxn::vkutils::QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device);

    /**
     * Determines whether the requested device extensions are supported by
     * the driver.
     */
    bool checkDeviceExtensionSupport(VkPhysicalDevice device);

    /**
     * Create logical device to interface with chose physical device.
     */
    void createLogicalDevice(void);

    void createMemoryAllocator();

    /**
     * Determines surface support properties.
     */
    vxn::vkutils::SwapChainSupportDetails
    querySwapChainSupport(VkPhysicalDevice device);

    /**
     * Choose best surface format (color depth) from those available.
     */
    VkSurfaceFormatKHR chooseSwapSurfaceFormat(
        const std::vector<VkSurfaceFormatKHR>& availableFormats);

    /**
     * Choose best presentation mode (conditions for "swapping" images to
     * the screen) from those available.
     */
    VkPresentModeKHR chooseSwapPresentMode(
        const std::vector<VkPresentModeKHR>& availablePresentModes);

    /**
     * Choose best swap extent (resolution of images in the swap chain) from
     * thsoe available.
     */
    VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities);

    /**
     * Create and configure a swap chain appropriate for our surface/window
     * setup.
     */
    void createSwapChain(void);

    /**
     * Clean up swap chain and objects that depend on it. Should be called
     * before recreating the swap chain.
     */
    void cleanupSwapChain(void);

    /**
     * Recreate the swap chain and objects that depend on it. Should be
     * called when the window surface changes such that the swap chain is no
     * longer compatible with it (e.g., on window resize).
     */
    void recreateSwapChain(void);

    void _buildMultisampledRenderBuffers(VkExtent3D ext);

    /**
     * Create fixed-size color and depth attachments for rendering into.
     */
    void _createRenderAttachments();

    /**
     * Helper function to create an image view to reference a given image.
     */
    // VkImageView createImageView(const VkImage image, const VkFormat format,
    //                             const VkImageAspectFlags aspectFlags,
    //                             const uint32_t mipLevels);

    /**
     * Create a basic image view for every image in the swap chian so that
     * we can use them as color targets.
     */
    void createImageViews(void);

    /**
     * Create a render pass object. This details the framebuffer attachments
     * that will be used while rendering, including the number of
     * color/depth buffers there are, how many samples to use for each, and
     * how their contents should be handled.
     */
    void createRenderPass(void);

    /**
     * Helper function to build a shader module using bytecode read from
     * SPIR-V shader.
     */
    VkShaderModule createShaderModule(const std::vector<std::byte>& code);

    /**
     * Defines layout for all descriptor bindings used in the shaders.
     */
    void createDescriptorSetLayout(void);

    /**
     * Create a basic graphics pipeline with a vertex and fragment shader,
     * suitable for drawing a triangle.
     */
    void createGraphicsPipeline(void);

    /**
     * Create a framebuffer for every image in the swap chain, so that we
     * can choose the appropriate one at draw time depending on which image
     * is returned.
     */
    void createFramebuffers(void);

    /**
     * Perform image layout transitions using an image memory barrier.
     */
    void transitionImageLayout(const VkImage& image, const VkFormat& format,
                               const VkImageLayout& oldLayout,
                               const VkImageLayout& newLayout,
                               const uint32_t mipLevels);

    /**
     * Generate all mipmap levels for the given image.
     */
    void generateMipmaps(const VkImage& image, const VkFormat& imageFormat,
                         const int32_t texWidth, const int32_t texHeight,
                         const uint32_t mipLevels);

    /**
     * Load an image and upload it into a Vulkan image object.
     */
    void createTextureImage(void);

    /**
     * Create image view to reference texture image.
     */
    void createTextureImageView(void);

    /**
     * Set up texture sampler object for the shader to read colors from the
     * texture image.
     */
    void createTextureSampler(void);

    /**
     * Create a command pool to manage the memory for command buffers.
     */
    void createCommandPools(void);

    /**
     * Takes a list of candidate formats in order from most desirable to
     * least desirable and checks which is the first one that is supported.
     */
    VkFormat findSupportedFormat(const std::vector<VkFormat>& candidates,
                                 const VkImageTiling& tiling,
                                 const VkFormatFeatureFlags& features);

    /**
     * Select an image format with a depth component that supports usage as
     * a depth attachment.
     */
    VkFormat findDepthFormat(void);

    /**
     * Determine if the given image format has any stencil component.
     */
    static bool hasStencilComponent(const VkFormat& format);

    /**
     * Create resources for multisampled color buffer (image, memory, image
     * view).
     */
    void createColorResources(void);

    /**
     * Create resources for multisampled depth buffer (image, memory, image
     * view).
     */
    void createDepthResources(void);

    /**
     * Determine the type of memory to use based on GPU properties,
     * application requirements.
     */
    uint32_t findMemoryType(const uint32_t typeFilter,
                            const VkMemoryPropertyFlags& properties);

    /**
     * Helper function to copy the contents from one buffer to another.
     */
    void copy_buffer_to_buffer(const VkCommandBuffer commandBuffer,
                               const VkBuffer dstBuffer,
                               const VkBuffer srcBuffer,
                               const VkDeviceSize size,
                               const VkDeviceSize srcOffset = 0,
                               const VkDeviceSize dstOffset = 0);

    /**
     * Use TinyObjLoader to populate the vertices and indices arrays with
     * vertex data from the mesh file.
     */
    void loadModel(const std::filesystem::path& file);

    auto _loadObj(std::string_view file) -> void;

    void _loadEnvironmentMap(const std::filesystem::path& file);

    /**
     * Create AoS vertex buffer.
     */
    void createVertexBuffer(void);

    /**
     * Create AoS index buffer.
     */
    void createIndexBuffer();

    /**
     * Initializes all the objects that are duplicated per frame in flight.
     */
    void createPerFrameObjects();

    /**
     * Creates one uniform buffer per frame in flight.
     */
    void createUniformBuffers(void);

    /**
     * Create decriptor pool to allocate descriptor sets from.
     */
    void createDescriptorPool(void);

    /**
     * Allocated descriptor sets to bind descriptor layouts.
     */
    void createDescriptorSets(void);

    /**
     * Allocate a single command buffer from the class's sole command pool.
     */
    void createCommandBuffers(void);

    /**
     * Writes the commands we want to execute into a command buffer.
     */
    void recordCommandBuffer(const VkCommandBuffer& commandBuffer,
                             const uint32_t imageIndex);

    void recordDynamicCommandBuffer(const VkCommandBuffer commandBuffer,
                                    const uint32_t iamgeIndex);

    /**
     * Create synchronization primitives (semaphores).
     */
    void createSyncObjects(void);

    /**
     * Generate a new transformation every frame to make the geometry spin
     * around.
     */
    void updateUniformBuffer(const uint32_t currentimage);

    vkutils::GPUDrawPushConstants _update_push_constants() const;

    vkutils::GridPushConstants _grid_push_constants() const;

    /**
     * Draws Dear ImGui elements to the specified target image.
     */
    void _draw_imgui(const VkCommandBuffer commandBuffer,
                     const VkImageView target);

    void _draw_background(const VkCommandBuffer commandBuffer);

    auto _draw_geometry(VkCommandBuffer commandBuffer) -> void;

    void _draw_grid(const VkCommandBuffer commandBuffer) const;

    auto _draw_skybox(const VkCommandBuffer cmdBuf) -> void const;

    /**
     * Acquire an image from the swap chain, record and execute a command
     * buffer, then return the finished image to the swap chain.
     */
    void drawFrame(void);
}; // class VulkanEngine

} // namespace vxn
