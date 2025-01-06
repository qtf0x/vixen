#pragma once

#define VK_USE_PLATFORM_WAYLAND_KHR
#define GLFW_INCLUDE_VULKAN // GLFW will include vulkan.h itself
#include <GLFW/glfw3.h>
// #define GLFW_EXPOSE_NATIVE_WAYLAND
// #include <GLFW/glfw3native.h>

#include "ArcballCam.hpp"
#include "Vertex.hpp"
#include "vk_types.hpp"

class VulkanEngine {
  public:
    VulkanEngine();
    ~VulkanEngine();

    void run(void);

  private:
    static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;
    uint32_t currentFrame = 0;

    vxn::ArcballCam camera;
    int mouseLeftButtonState = 0;
    double cursorX = 0.f, cursorY = 0.f;

    GLFWwindow* window = nullptr; // the actual window
    bool framebufferResized = false;

    VkInstance instance =
        VK_NULL_HANDLE; // contains all state for interaction with driver
    VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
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

    VkCommandPool graphicsCommandPool = VK_NULL_HANDLE;
    VkCommandPool transferCommandPool = VK_NULL_HANDLE;

    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;

    /* -- Per-Frame Data -- */

    std::array<VkBuffer, MAX_FRAMES_IN_FLIGHT> uniformBuffers;
    std::array<VkDeviceMemory, MAX_FRAMES_IN_FLIGHT> uniformBuffersMemory;
    std::array<void*, MAX_FRAMES_IN_FLIGHT> uniformBuffersMapped;

    std::array<VkDescriptorSet, MAX_FRAMES_IN_FLIGHT> descriptorSets;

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
    VkImage textureImage = VK_NULL_HANDLE;
    VkDeviceMemory textureImageMemory = VK_NULL_HANDLE;
    VkImageView textureImageView = VK_NULL_HANDLE;
    VkSampler textureSampler = VK_NULL_HANDLE;

    VkBuffer vertexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory vertexBufferMemory = VK_NULL_HANDLE;
    VkBuffer indexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory indexBufferMemory = VK_NULL_HANDLE;

    VkImage depthImage = VK_NULL_HANDLE;
    VkDeviceMemory depthImageMemory = VK_NULL_HANDLE;
    VkImageView depthImageView = VK_NULL_HANDLE;

    VkImage colorImage = VK_NULL_HANDLE;
    VkDeviceMemory colorImageMemory = VK_NULL_HANDLE;
    VkImageView colorImageView = VK_NULL_HANDLE;

    /* -- Assets and Data -- */

    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;

    VkSampleCountFlagBits msaaSamples = VK_SAMPLE_COUNT_1_BIT;

    /**
     * Holds data structures that are duplicated per frame in flight.
     */
    // struct FrameData {
    //     VkBuffer uniformBuffer = VK_NULL_HANDLE;
    //     VkDeviceMemory uniformBufferMemory = VK_NULL_HANDLE;
    //     void* uniformBufferMapped = nullptr;

    //    VkDescriptorSet descriptorSet = VK_NULL_HANDLE;

    //    VkCommandPool graphicsCommandPool = VK_NULL_HANDLE;
    //    VkCommandBuffer graphicsCommandBuffer = VK_NULL_HANDLE;

    //    VkSemaphore imageAvailableSemaphore = VK_NULL_HANDLE;
    //    VkSemaphore renderFinishedSemaphore = VK_NULL_HANDLE;
    //    VkFence inFlightFence = VK_NULL_HANDLE;
    //};

    // std::array<FrameData, MAX_FRAMES_IN_FLIGHT> frames;

    /**
     * Stores indices for each of the available queue families, if any.
     */
    struct QueueFamilyIndices {
        // 0 is obviously a valid queue family index, no guarantees on upper
        // bound
        // => just use optional
        std::optional<uint32_t> graphicsFamily;
        // it's possible the familes that support drawing and presentation are
        // different
        std::optional<uint32_t> presentFamily;
        std::optional<uint32_t> transferFamily;

        /**
         * It's likely these will be the same, but we'll treat them as if they
         * could be different.
         */
        bool isComplete(void) const {
            return this->graphicsFamily.has_value() &&
                   this->presentFamily.has_value() &&
                   this->transferFamily.has_value();
        }
    };

    /**
     * Stores information about surface properties for purposes of determining
     * swap chain support.
     */
    struct SwapChainSupportDetails {
        // basic surface capabilities (min/max number of images in swap chian,
        // min/max width and height of images)
        VkSurfaceCapabilitiesKHR capabilities;
        // surface formats (pixel format, color space)
        std::vector<VkSurfaceFormatKHR> formats;
        // available presentation modes
        std::vector<VkPresentModeKHR> presentModes;
    };

  private:
    /**
     * Initialize GLFW and create a window.
     */
    void initWindow(void);

    /**
     * Call initializers for Vulkan objects.
     */
    void initVulkan(void);

    void initCamera(void);

    /**
     * Render frames until the window closes.
     */
    void mainLoop(void);

    /**
     * Deallocate any resources used, in reverse order of creation, preferablly.
     */
    void cleanup(void);

    /**
     * GLFW callback for window resizes. Has to be static, b/c GLFW doesn't know
     * about this class.
     */
    static void framebufferResizeCallback(GLFWwindow* window, int width,
                                          int height);

    static void mouseScrollCallback(GLFWwindow* window, double xoffset,
                                    double yoffset);

    static void mouseButtonCallback(GLFWwindow* window, int button, int action,
                                    int mods);

    static void mouseMoveCallback(GLFWwindow* window, double xpos, double ypos);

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
     * Wrapper to load and call vkDestroyDebugUtilsMessengerEXT. Since it's an
     * extension function, it does not get loaded automatically and thus we must
     * look up its address manually.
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
     * Get a list of extensions required by the application and its subsystems
     * (i.e., GLFW).
     */
    std::vector<const char*> getRequiredExtensions(void);

    /**
     * Determines whether the list of requested extensions is present in the
     * list of available extensions given by the hardware.
     */
    bool checkExtensionSupport(const std::vector<const char*>& requested);

    /**
     * Determines whether the requested validation layers are supported by the
     * driver.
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
     * Fetch the highest sample count supported by the hardware for both the
     * color and depth attachments.
     */
    VkSampleCountFlagBits
    getMaxUsableSampleCount(const VkPhysicalDeviceProperties& props);

    /**
     * Look for and select a graphics card in the system that supports the
     * features we need.
     */
    void pickPhysicalDevice(void);

    /**
     * Determine if a given physical device is suitable for the operations we
     * want to perform.
     */
    bool isDeviceSuitable(const VkPhysicalDevice& device);

    /**
     * Check which queue families are supported by the device.
     */
    struct QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device);

    /**
     * Determines whether the requested device extensions are supported by the
     * driver.
     */
    bool checkDeviceExtensionSupport(VkPhysicalDevice device);

    /**
     * Create logical device to interface with chose physical device.
     */
    void createLogicalDevice(void);

    /**
     * Determines surface support properties.
     */
    struct SwapChainSupportDetails
    querySwapChainSupport(VkPhysicalDevice device);

    /**
     * Choose best surface format (color depth) from those available.
     */
    VkSurfaceFormatKHR chooseSwapSurfaceFormat(
        const std::vector<VkSurfaceFormatKHR>& availableFormats);

    /**
     * Choose best presentation mode (conditions for "swapping" images to the
     * screen) from those available.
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
     * Recreate the swap chain and objects that depend on it. Should be called
     * when the window surface changes such that the swap chain is no longer
     * compatible with it (e.g., on window resize).
     */
    void recreateSwapChain(void);

    /**
     * Helper function to create an image view to reference a given image.
     */
    VkImageView createImageView(const VkImage& image, const VkFormat& format,
                                const VkImageAspectFlags& aspectFlags,
                                const uint32_t mipLevels);

    /**
     * Create a basic image view for every image in the swap chian so that we
     * can use them as color targets.
     */
    void createImageViews(void);

    /**
     * Create a render pass object. This details the framebuffer attachments
     * that will be used while rendering, including the number of color/depth
     * buffers there are, how many samples to use for each, and how their
     * contents should be handled.
     */
    void createRenderPass(void);

    /**
     * Helper function to build a shader module using bytecode read from SPIR-V
     * shader.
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
     * Create a framebuffer for every image in the swap chain, so that we can
     * choose the appropriate one at draw time depending on which image is
     * returned.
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
     * Helper function to create an image object backed by device memory.
     */
    void createImage(const uint32_t width, const uint32_t height,
                     const uint32_t mipLevels,
                     const VkSampleCountFlagBits& numSamples,
                     const VkFormat& format, const VkImageTiling& tiling,
                     const VkImageUsageFlags usage,
                     const VkSharingMode& sharingMode,
                     const std::vector<uint32_t> queueFamilyIndices,
                     const VkMemoryPropertyFlags properties, VkImage& image,
                     VkDeviceMemory& imageMemory);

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
     * Takes a list of candidate formats in order from most desirable to least
     * desirable and checks which is the first one that is supported.
     */
    VkFormat findSupportedFormat(const std::vector<VkFormat>& candidates,
                                 const VkImageTiling& tiling,
                                 const VkFormatFeatureFlags& features);

    /**
     * Select an image format with a depth component that supports usage as a
     * depth attachment.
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
     * Determine the type of memory to use based on GPU properties, application
     * requirements.
     */
    uint32_t findMemoryType(const uint32_t typeFilter,
                            const VkMemoryPropertyFlags& properties);

    /**
     * Helper function to create a device buffer.
     */
    void createBuffer(const VkDeviceSize& size, const VkBufferUsageFlags& usage,
                      const VkSharingMode& sharingMode,
                      const std::vector<uint32_t> queueFamilyIndices,
                      const VkMemoryPropertyFlags& properties, VkBuffer& buffer,
                      VkDeviceMemory& bufferMemory);

    /**
     * Allocate a temporary command buffer from the specified pool, begin
     * command recording. This command buffer should only be submitted once, by
     * calling endSingleTimeCommands.
     */
    VkCommandBuffer beginSingleTimeCommands(const VkCommandPool& commandPool);

    /**
     * End recording for temporary command buffer and submit to the specified
     * pool. Frees the command buffer; do not try to use it after.
     */
    void endSingleTimeCommands(const VkCommandBuffer& commandBuffer,
                               const VkCommandPool& commandPool,
                               const VkQueue& commandQueue);

    /**
     * Helper function to copy the contents from one buffer to another.
     */
    void copyBuffer(const VkBuffer& srcBuffer, const VkBuffer& dstBuffer,
                    const VkDeviceSize& size);

    /**
     * Helper function to copy VkBuffer data to a VkImage.
     */
    void copyBufferToImage(const VkBuffer& buffer, const VkImage& image,
                           const uint32_t width, const uint32_t height);

    /**
     * Use TinyObjLoader to populate the vertices and indices arrays with vertex
     * data from the mesh file.
     */
    void loadModel(void);

    /**
     * Create AoS vertex buffer.
     */
    void createVertexBuffer(void);

    /**
     * Create AoS index buffer.
     */
    void createIndexBuffer(void);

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

    /**
     * Create synchronization primitives (semaphores).
     */
    void createSyncObjects(void);

    /**
     * Generate a new transformation every frame to make the geometry spin
     * around.
     */
    void updateUniformBuffer(const uint32_t currentimage);

    /**
     * Acquire an image from the swap chain, record and execute a command
     * buffer, then return the finished image to the swap chain.
     */
    void drawFrame(void);
};
