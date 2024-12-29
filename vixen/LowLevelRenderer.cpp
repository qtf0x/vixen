#include "LowLevelRenderer.hpp"

#include "rng.hpp"

#include <algorithm> // for clamp, max
#include <array>
#include <chrono>
#include <fstream> // for ifstream
#include <iomanip>
#include <iostream> // for cerr
#include <limits>   // for numeric_limits
#include <string>
#include <unordered_map>
#include <unordered_set>

#include <cmath>   // for floor, log2
#include <cstddef> // for byte
#include <cstring> // for memcpy

#define GLM_FORCE_RADIANS
// forces correct alignment requirements for most cases
#define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES
// will use OpenGL range -1 to 1 otherwise
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

// four corners of the quad
// static const std::vector<Vertex> vertices = {
//    {{-0.5f, -0.5f, 0.f}, {1.f, 0.f, 0.f}, {1.f, 0.f}},
//    {{0.5f, -0.5f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f}}, // top-left
//    {{0.5f, 0.5f, 0.f}, {0.f, 0.f, 1.f}, {0.f, 1.f}},
//    {{-0.5f, 0.5f, 0.f}, {1.f, 1.f, 1.f}, {1.f, 1.f}}, // bottom-right
//
//    {{-0.5f, -0.5f, -0.5f}, {1.f, 0.f, 0.f}, {1.f, 0.f}},
//    {{0.5f, -0.5f, -0.5f}, {0.f, 1.f, 0.f}, {0.f, 0.f}}, // top-left
//    {{0.5f, 0.5f, -0.5f}, {0.f, 0.f, 1.f}, {0.f, 1.f}},
//    {{-0.5f, 0.5f, -0.5f}, {1.f, 1.f, 1.f}, {1.f, 1.f}}, // bottom-right
//};

// index buffer referencing vertices
// static const std::vector<uint16_t> indices = {0, 1, 2, 2, 3, 0,
//                                              4, 5, 6, 6, 7, 4};

struct UniformBufferObject {
    float deltaTime = 1.f;
    // alignas(16) glm::mat4 model;
    // alignas(16) glm::mat4 view;
    // alignas(16) glm::mat4 proj;
};

static constexpr uint32_t WIDTH = 800, HEIGHT = 600;
static const std::string VERTEX_SHADER_FILE = "assets/shaders/vert.spv",
                         FRAGMENT_SHADER_FILE = "assets/shaders/frag.spv",
                         COMPUTE_SHADER_FILE = "assets/shaders/comp.spv",
                         TEXTURE_IMAGE_FILE = "assets/textures/viking_room.png",
                         MODEL_OBJ_FILE = "assets/models/viking_room.obj";

static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;
static uint32_t currentFrame = 0;

static constexpr uint32_t PARTICLE_COUNT = 2 << 15;

// required validation layers and extensions that must be supported
static const std::vector<const char*> validationLayers = {
    "VK_LAYER_KHRONOS_validation",
};
static const std::vector<const char*> deviceExtensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME,
};

#ifdef NDEBUG
#define ENABLE_VALIDATION_LAYERS 0
#else
#define ENABLE_VALIDATION_LAYERS 1
#endif

void LowLevelRenderer::run(void) {
    this->initWindow();
    this->initVulkan();
    this->mainLoop();
    this->cleanup();
}

void LowLevelRenderer::initWindow(void) {
    glfwInit(); // initializes the library (big suprise)

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API); // don't create OpenGL context
    // glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);    // disable window resize

    this->window =
        glfwCreateWindow(WIDTH, HEIGHT, "Hello, particles!", nullptr, nullptr);

    // window resize callback (user pointer is arbitrary user data)
    glfwSetWindowUserPointer(this->window, this);
    glfwSetFramebufferSizeCallback(this->window,
                                   this->framebufferResizeCallback);

    this->lastTime = glfwGetTime();
}

void LowLevelRenderer::initVulkan(void) {
    this->createInstance();
    this->setupDebugMessenger();
    this->createSurface();
    this->pickPhysicalDevice();
    this->createLogicalDevice();
    this->createSwapChain();
    this->createImageViews();
    this->createRenderPass();
    // this->createDescriptorSetLayout();
    this->createComputeDescriptorSetLayout();
    this->createGraphicsPipeline();
    this->createComputePipeline();
    this->createFramebuffers();
    this->createCommandPools();
    // this->createColorResources();
    // this->createDepthResources();
    // this->createTextureImage();
    // this->createTextureImageView();
    // this->createTextureSampler();
    // this->loadModel();
    // this->createVertexBuffer();
    // this->createIndexBuffer();
    this->createShaderStorageBuffers();
    this->createUniformBuffers();
    this->createDescriptorPool();
    // this->createDescriptorSets();
    this->createComputeDescriptorSets();
    this->createCommandBuffers();
    this->createComputeCommandBuffers();
    this->createSyncObjects();
}

void LowLevelRenderer::mainLoop(void) {
    // keep the window open, until it shouldn't be
    while (!glfwWindowShouldClose(this->window)) {
        glfwPollEvents();
        this->drawFrame();

        // we want to animate the particle system using the last frame's time to
        // get smooth, frame-rate independent animation
        const auto currentTime = glfwGetTime();
        this->lastFrameTime = (currentTime - this->lastTime) * 1000.0;
        this->lastTime = currentTime;
    }

    // wait for all operations to finish before shutting down
    vkDeviceWaitIdle(this->logicalDevice);
}

void LowLevelRenderer::cleanup(void) {
    // free framebuffers, image views, depth buffer, and swap chain
    this->cleanupSwapChain();

    vkDestroyPipeline(this->logicalDevice, this->graphicsPipeline, nullptr);
    // created during graphics pipeline creation
    vkDestroyPipelineLayout(this->logicalDevice, this->pipelineLayout, nullptr);

    vkDestroyPipeline(this->logicalDevice, this->computePipeline, nullptr);
    vkDestroyPipelineLayout(this->logicalDevice, this->computePipelineLayout,
                            nullptr);

    // sets allocated from pool freed automatically w/ pool
    vkDestroyDescriptorPool(this->logicalDevice, this->descriptorPool, nullptr);
    // keep descriptor set layout around until program end, in case we want to
    // create new graphics pipelines
    // vkDestroyDescriptorSetLayout(this->logicalDevice,
    // this->descriptorSetLayout,
    //                             nullptr);
    vkDestroyDescriptorSetLayout(this->logicalDevice,
                                 this->computeDescriptorSetLayout, nullptr);

    vkDestroyRenderPass(this->logicalDevice, this->renderPass, nullptr);

    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        vkDestroyBuffer(this->logicalDevice, this->shaderStorageBuffers.at(i),
                        nullptr);
        vkFreeMemory(this->logicalDevice,
                     this->shaderStorageBuffersMemory.at(i), nullptr);

        vkDestroyFence(this->logicalDevice, this->inFlightFences.at(i),
                       nullptr);
        vkDestroyFence(this->logicalDevice, this->computeInFlightFences.at(i),
                       nullptr);
        vkDestroySemaphore(this->logicalDevice,
                           this->renderFinishedSemaphores.at(i), nullptr);
        vkDestroySemaphore(this->logicalDevice,
                           this->computeFinishedSemaphores.at(i), nullptr);
        vkDestroySemaphore(this->logicalDevice,
                           this->imageAvailableSemaphores.at(i), nullptr);
    }

    // texture resources
    // vkDestroySampler(this->logicalDevice, this->textureSampler, nullptr);
    // vkDestroyImageView(this->logicalDevice, this->textureImageView, nullptr);
    // vkDestroyImage(this->logicalDevice, this->textureImage, nullptr);
    // vkFreeMemory(this->logicalDevice, this->textureImageMemory, nullptr);

    // all command buffers allocated from a pool are freed when the pool is
    // destroyed
    vkDestroyCommandPool(this->logicalDevice, this->graphicsCommandPool,
                         nullptr);
    vkDestroyCommandPool(this->logicalDevice, this->transferCommandPool,
                         nullptr);

    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        vkDestroyBuffer(this->logicalDevice, this->uniformBuffers.at(i),
                        nullptr);
        vkFreeMemory(this->logicalDevice, this->uniformBuffersMemory.at(i),
                     nullptr);
    }

    // vkDestroyBuffer(this->logicalDevice, this->indexBuffer, nullptr);
    // vkFreeMemory(this->logicalDevice, this->indexBufferMemory, nullptr);

    // vkDestroyBuffer(this->logicalDevice, this->vertexBuffer, nullptr);
    // vkFreeMemory(this->logicalDevice, this->vertexBufferMemory, nullptr);

    // logical device doesn't interact directly with instance; need to destroy
    // it separately note: queues are implicitly destroyed with device
    vkDestroyDevice(this->logicalDevice, nullptr);

    // doesn't matter which platform, all use the same surface destroy
    vkDestroySurfaceKHR(this->instance, this->surface, nullptr);

#if ENABLE_VALIDATION_LAYERS
    this->DestroyDebugUtilsMessengerEXT(this->instance, this->debugMessenger,
                                        nullptr);
#endif

    // instance only gets destroyed right before exit
    // note: physicalDevice implicitly destroyed with instance
    // note: instance-specific debug messenger destroyed with instance
    vkDestroyInstance(this->instance, nullptr);

    glfwDestroyWindow(this->window); // destroy internal resources
    glfwTerminate();
}

VkResult LowLevelRenderer::CreateDebugUtilsMessengerEXT(
    const VkInstance instance,
    const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo,
    const VkAllocationCallbacks* pAllocator,
    VkDebugUtilsMessengerEXT* pDebugMessenger) {
    // look up function address
    auto func = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
        instance, "vkCreateDebugUtilsMessengerEXT");

    if (func != nullptr) {
        // call the function if it exists
        return func(instance, pCreateInfo, pAllocator, pDebugMessenger);
    } else {
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }
}

void LowLevelRenderer::framebufferResizeCallback(GLFWwindow* window, int width,
                                                 int height) {
    auto app =
        reinterpret_cast<LowLevelRenderer*>(glfwGetWindowUserPointer(window));
    app->framebufferResized = true;
}

void LowLevelRenderer::DestroyDebugUtilsMessengerEXT(
    const VkInstance instance, const VkDebugUtilsMessengerEXT& debugMessenger,
    const VkAllocationCallbacks* pAllocator) {
    auto func = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
        instance, "vkDestroyDebugUtilsMessengerEXT");

    if (func != nullptr) {
        func(instance, debugMessenger, pAllocator);
    }
}

void LowLevelRenderer::populateDebugMessengerCreateInfo(
    VkDebugUtilsMessengerCreateInfoEXT& createInfo) {
    createInfo = {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,

        // which severities/types of messages should trigger the callback
        // note: below is all possible values
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,

        .pfnUserCallback = this->debugCallback,
        .pUserData = nullptr, // optional
    };
}

void LowLevelRenderer::setupDebugMessenger(void) {
#if !ENABLE_VALIDATION_LAYERS
    return;
#endif

    VkDebugUtilsMessengerCreateInfoEXT createInfo;
    this->populateDebugMessengerCreateInfo(createInfo);

    if (this->CreateDebugUtilsMessengerEXT(this->instance, &createInfo, nullptr,
                                           &this->debugMessenger) !=
        VK_SUCCESS) {
        throw std::runtime_error("failed to set up debug messenger!");
    }
}

void LowLevelRenderer::createInstance(void) {
#if ENABLE_VALIDATION_LAYERS
    if (!this->checkValidationLayerSupport()) {
        throw std::runtime_error(
            "validation layers required, but not available!");
    }
#endif

    /* this is all technically optional, but providing this info could allow the
     * driver to do some optimizations (in the case of a well-known
     * application/engine) */
    VkApplicationInfo appInfo{
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "Vulkan Tutorial",
        .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
        .pEngineName = "VixEn",
        .engineVersion = VK_MAKE_VERSION(0, 1, 0),
        .apiVersion = VK_API_VERSION_1_4,
    };

    // need to ask GLFW which extensions it wants
    const auto extensions = this->getRequiredExtensions();

    // check if the driver can support the extensions GLFW wants
    if (!this->checkExtensionSupport(extensions)) {
        throw std::runtime_error("GLFW extension requirements not met!");
    }

#if ENABLE_VALIDATION_LAYERS
    VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo;
    this->populateDebugMessengerCreateInfo(debugCreateInfo);
#endif

    /* this one is ~not~ optional
     * choose global extensions and validation layers */
    VkInstanceCreateInfo createInfo{
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,

    // creates separate debug messenger just for instance creation/destruction
#if ENABLE_VALIDATION_LAYERS
        .pNext = (VkDebugUtilsMessengerCreateInfoEXT*)&debugCreateInfo,
#endif

        .pApplicationInfo = &appInfo,

    // global validation layers to enable
#if ENABLE_VALIDATION_LAYERS
        .enabledLayerCount = static_cast<uint32_t>(validationLayers.size()),
        .ppEnabledLayerNames = validationLayers.data(),
#else
        .enabledLayerCount = 0,
#endif

        // global extensions to enable
        .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };

    // finally, create the instance
    const VkResult result = vkCreateInstance(
        &createInfo, /* allocater callback */ nullptr, &this->instance);

    if (result != VK_SUCCESS) {
        throw std::runtime_error("failed to create instance!");
    }
}

std::vector<const char*> LowLevelRenderer::getRequiredExtensions(void) {
    uint32_t glfwExtensionCount = 0;
    const char** glfwExtensions =
        glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    // range constructor
    std::vector<const char*> extensions(glfwExtensions,
                                        glfwExtensions + glfwExtensionCount);

#if ENABLE_VALIDATION_LAYERS
    // for debug message callbacks
    extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
#endif

    return extensions;
}

bool LowLevelRenderer::checkExtensionSupport(
    const std::vector<const char*>& requested) {
    uint32_t availableExtensionCnt = 0;
    /* leave last parameter empty to get just the count so we can allocate a
     * buffer */
    vkEnumerateInstanceExtensionProperties(nullptr, &availableExtensionCnt,
                                           nullptr);

    // determine which extensions are available
    std::vector<VkExtensionProperties> availableExtensions(
        availableExtensionCnt);
    vkEnumerateInstanceExtensionProperties(nullptr, &availableExtensionCnt,
                                           availableExtensions.data());

    std::cout << "\nAvailable global extensions:\n";
    for (const auto& ext : availableExtensions) {
        std::cout << '\t' << ext.extensionName << '\n';
    }

    std::cout << "\nGlobal extensions required by the application:\n";
    for (std::size_t i = 0; i < requested.size(); ++i) {
        std::cout << '\t' << requested[i];

        bool found = false;
        for (const auto& ext : availableExtensions) {
            if (std::string(ext.extensionName) == std::string(requested[i])) {
                std::cout << "\t(found)\n";
                found = true;
                break;
            }
        }

        if (!found) {
            std::cout << "\t(not found)\n";
            return false;
        }
    }

    return true;
}

bool LowLevelRenderer::checkValidationLayerSupport(void) {
    // determine which layers are available
    uint32_t layerCnt = 0;
    vkEnumerateInstanceLayerProperties(&layerCnt, nullptr);

    std::vector<VkLayerProperties> availableLayers(layerCnt);
    vkEnumerateInstanceLayerProperties(&layerCnt, availableLayers.data());

    std::cout << "\nAvailable validation layers:\n";
    for (const auto& layer : availableLayers) {
        std::cout << '\t' << layer.layerName << '\n';
    }

    // verify that each required layer is available
    std::cout << "\nValidation layers requested:\n";
    for (const auto& layer : validationLayers) {
        std::cout << '\t' << layer;

        bool found = false;
        for (const auto& avail : availableLayers) {
            if (std::string(avail.layerName) == std::string(layer)) {
                std::cout << "\t(found)\n";
                found = true;
                break;
            }
        }

        if (!found) {
            std::cout << "\t(not found)\n";
            return false;
        }
    }

    return true;
}

VKAPI_ATTR VkBool32 VKAPI_CALL LowLevelRenderer::debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT messageType,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
    void* pUserData) {
    std::cerr << "validation layer: " << pCallbackData->pMessage << std::endl;

    // indicates if the call that triggered this callback should be aborted
    // basically only used to test the validation layers themselves
    return VK_FALSE;
}

void LowLevelRenderer::createSurface(void) {
    // Wayland-specific code!
    VkWaylandSurfaceCreateInfoKHR createInfo = {
        .sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR,
        .display = glfwGetWaylandDisplay(),
        .surface = glfwGetWaylandWindow(this->window),
    };

    // create the actual surface object
    // note: technically this is a WSI extension function, but the standard
    // loader includes it so we don't have to explicitly load it
    if (vkCreateWaylandSurfaceKHR(this->instance, &createInfo, nullptr,
                                  &this->surface) != VK_SUCCESS) {
        throw std::runtime_error("failed to create window surface!");
    }

    // Platform-agnostic code! (GLFW will do the above, but with the subtle
    // differences for the current platform)
    /* if (glfwCreateWindowSurface(this->instance, this->window, nullptr,
     *                             &this->surface) != VK_SUCCESS) {
     *   throw std::runtime_error("failed to create window surface!");
     * } */
}

VkSampleCountFlagBits LowLevelRenderer::getMaxUsableSampleCount(
    const VkPhysicalDeviceProperties& props) {
    // selected sample count must be supported by both color and frame buffers
    VkSampleCountFlags counts = props.limits.framebufferColorSampleCounts &
                                props.limits.framebufferDepthSampleCounts;

    // just select highest one
    if (counts & VK_SAMPLE_COUNT_64_BIT) {
        return VK_SAMPLE_COUNT_64_BIT;
    }
    if (counts & VK_SAMPLE_COUNT_32_BIT) {
        return VK_SAMPLE_COUNT_32_BIT;
    }
    if (counts & VK_SAMPLE_COUNT_16_BIT) {
        return VK_SAMPLE_COUNT_16_BIT;
    }
    if (counts & VK_SAMPLE_COUNT_8_BIT) {
        return VK_SAMPLE_COUNT_8_BIT;
    }
    if (counts & VK_SAMPLE_COUNT_4_BIT) {
        return VK_SAMPLE_COUNT_4_BIT;
    }
    if (counts & VK_SAMPLE_COUNT_2_BIT) {
        return VK_SAMPLE_COUNT_2_BIT;
    }

    return VK_SAMPLE_COUNT_1_BIT;
}

void LowLevelRenderer::pickPhysicalDevice(void) {
    // determine if there are any devices with Vulkan support
    uint32_t deviceCnt = 0;
    vkEnumeratePhysicalDevices(this->instance, &deviceCnt, nullptr);

    if (deviceCnt == 0) {
        throw std::runtime_error("failed to find GPUs with Vulkan support!");
    }

    // allocate buffer and retrieve devices
    std::vector<VkPhysicalDevice> devices(deviceCnt);
    vkEnumeratePhysicalDevices(this->instance, &deviceCnt, devices.data());

    // check if any of the devices meet the requirements we need
    std::cout << "\nAvailable physical devices:\n";
    for (const auto& device : devices) {
        VkPhysicalDeviceProperties deviceProperties;
        vkGetPhysicalDeviceProperties(device, &deviceProperties);

        std::cout << '\t' << deviceProperties.deviceName << '\n';

        // just choose the first one we can use
        if (this->physicalDevice == VK_NULL_HANDLE &&
            this->isDeviceSuitable(device)) {
            this->physicalDevice = device;
            this->msaaSamples = this->getMaxUsableSampleCount(deviceProperties);
            // std::cout << "USING " << this->msaaSamples << "x MSAA\n";
        }
    }

    // no devices we can use
    if (this->physicalDevice == VK_NULL_HANDLE) {
        throw std::runtime_error("failed to find a suitable GPU!");
    }

    VkPhysicalDeviceProperties devProps;
    vkGetPhysicalDeviceProperties(this->physicalDevice, &devProps);
    std::cout << "\nChose physical device " << std::quoted(devProps.deviceName)
              << '\n';
}

bool LowLevelRenderer::isDeviceSuitable(const VkPhysicalDevice& device) {
    // query for basic properties
    // (e.g., name, type, supported Vulkan version)
    /* VkPhysicalDeviceProperties deviceProperties;
     * vkGetPhysicalDeviceProperties(device, &deviceProperties); */

    // query for optional features
    // (e.g., texture compression, 64-bit floats, multi-viewport rendering)
    VkPhysicalDeviceFeatures deviceFeatures;
    vkGetPhysicalDeviceFeatures(device, &deviceFeatures);

    // there are other things we can query
    // (e.g., device memory, queue families)
    const auto indices = this->findQueueFamilies(device);

    bool extensionsSupported = checkDeviceExtensionSupport(device);

    // if we have swap chains, see if they're adequate
    bool swapChainAdequate = false;
    if (extensionsSupported) {
        auto swapChainSupport = this->querySwapChainSupport(device);
        // for now we just want one supported image format and one supported
        // presentation mode
        swapChainAdequate = !swapChainSupport.formats.empty() &&
                            !swapChainSupport.presentModes.empty();
    }

    return indices.isComplete() && extensionsSupported && swapChainAdequate &&
           deviceFeatures.samplerAnisotropy;
}

struct LowLevelRenderer::QueueFamilyIndices
LowLevelRenderer::findQueueFamilies(VkPhysicalDevice device) {
    // assign index to queue familes that could be found
    struct QueueFamilyIndices indices;

    // query for available queue families
    uint32_t queueFamilyCnt = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCnt, nullptr);

    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCnt);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCnt,
                                             queueFamilies.data());

    for (uint32_t i = 0; i < queueFamilies.size(); ++i) {
        // check for drawing support
        if ((queueFamilies.at(i).queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
            (queueFamilies.at(i).queueFlags & VK_QUEUE_COMPUTE_BIT)) {
            indices.graphicsComputeFamily = i;
        }

        // check for present support
        VkBool32 presentSupport = VK_FALSE;
        vkGetPhysicalDeviceSurfaceSupportKHR(device, i, this->surface,
                                             &presentSupport);
        if (presentSupport) {
            indices.presentFamily = i;
        }

        // check for transfer support
        if ((queueFamilies.at(i).queueFlags & VK_QUEUE_TRANSFER_BIT) &&
            !(queueFamilies.at(i).queueFlags & VK_QUEUE_GRAPHICS_BIT)) {
            indices.transferFamily = i;
        }

        // early exit if we've already found all the fams we need
        if (indices.isComplete()) {
            break;
        }
    }

    return indices;
}

bool LowLevelRenderer::checkDeviceExtensionSupport(VkPhysicalDevice device) {
    // query for available extensions
    uint32_t extensionCnt = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCnt,
                                         nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCnt);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCnt,
                                         availableExtensions.data());

    /* std::unordered_set<std::string>
    * requiredExtensions(deviceExtensions.begin(), deviceExtensions.end());
    * for (const auto &extension : availableExtensions) {
    *   requiredExtensions.erase(extension.extensionName);
    * }

    * return requiredExtensions.empty(); */

    // check if requested extensions are among them
    std::cout << "\nAvailable device extensions:\n";
    for (const auto& extension : availableExtensions) {
        std::cout << '\t' << extension.extensionName << '\n';
    }

    std::cout << "\nDevice extensions required by the application:\n";
    for (const auto& extension : deviceExtensions) {
        std::cout << '\t' << extension;

        bool found = false;
        for (const auto& avail : availableExtensions) {
            if (std::string(avail.extensionName) == std::string(extension)) {
                std::cout << "\t(found)\n";
                found = true;
                break;
            }
        }

        if (!found) {
            std::cout << "\t(not found)\n";
            return false;
        }
    }

    return true;
}

void LowLevelRenderer::createLogicalDevice(void) {
    // TODO: This seems kinda stupid, no? Why not store the indices struct as a
    // class memeber?
    const auto indices = this->findQueueFamilies(this->physicalDevice);

    // only need to create one queue per unique family (they could be the same)
    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
    std::unordered_set<uint32_t> uniqueQueueFamilies = {
        indices.graphicsComputeFamily.value(),
        indices.presentFamily.value(),
        indices.transferFamily.value(),
    };

    // queue priority required even if there's only one queue
    float queuePriority = 1.f;

    for (const auto queueFamily : uniqueQueueFamilies) {
        // create a single queue in each of the unique families
        queueCreateInfos.push_back(VkDeviceQueueCreateInfo{
            .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
            .queueFamilyIndex = queueFamily,
            .queueCount = 1,
            .pQueuePriorities = &queuePriority,
        });
    }

    VkPhysicalDeviceFeatures deviceFeatures = {
        //.sampleRateShading = VK_TRUE, // enable sample-rate shading
        //.samplerAnisotropy = VK_TRUE, // enable anisotropic filtering
    };

    VkDeviceCreateInfo createInfo = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,

        // queues
        .queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size()),
        .pQueueCreateInfos = queueCreateInfos.data(),

// validation layers (deprecated, included for compatibility)
#if ENABLE_VALIDATION_LAYERS
        .enabledLayerCount = static_cast<uint32_t>(validationLayers.size()),
        .ppEnabledLayerNames = validationLayers.data(),
#else
        .enabledLayerCount = 0,
#endif

        // extensions (don't need any for now)
        .enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
        .ppEnabledExtensionNames = deviceExtensions.data(),

        // features
        .pEnabledFeatures = &deviceFeatures,
    };

    // finally, ask the driver to create the logical device
    if (vkCreateDevice(this->physicalDevice, &createInfo, nullptr,
                       &this->logicalDevice) != VK_SUCCESS) {
        throw std::runtime_error("failed to create logical device!");
    }

    // get handles to the queues created with the device
    // note: we can just use index 0 since we only have one queue per family
    vkGetDeviceQueue(this->logicalDevice, indices.graphicsComputeFamily.value(),
                     0, &this->graphicsQueue);
    vkGetDeviceQueue(this->logicalDevice, indices.graphicsComputeFamily.value(),
                     0, &this->computeQueue);
    vkGetDeviceQueue(this->logicalDevice, indices.presentFamily.value(), 0,
                     &this->presentQueue);
    vkGetDeviceQueue(this->logicalDevice, indices.transferFamily.value(), 0,
                     &this->transferQueue);
}

struct LowLevelRenderer::SwapChainSupportDetails
LowLevelRenderer::querySwapChainSupport(VkPhysicalDevice device) {
    struct SwapChainSupportDetails details;

    // query surface capabilities
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, this->surface,
                                              &details.capabilities);

    // query supported surface formats
    uint32_t formatCnt = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, this->surface, &formatCnt,
                                         nullptr);

    if (formatCnt != 0) {
        details.formats.resize(formatCnt);
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, this->surface, &formatCnt,
                                             details.formats.data());
    }

    // query supported presentation modes
    uint32_t presentModeCnt = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, this->surface,
                                              &presentModeCnt, nullptr);

    if (presentModeCnt != 0) {
        details.presentModes.resize(presentModeCnt);
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, this->surface,
                                                  &presentModeCnt,
                                                  details.presentModes.data());
    }

    return details;
}

VkSurfaceFormatKHR LowLevelRenderer::chooseSwapSurfaceFormat(
    const std::vector<VkSurfaceFormatKHR>& availableFormats) {
    // format specifies color channels and types, colorSpace indicates whether
    // SRGB is supported or not
    for (const auto& availableFormat : availableFormats) {
        if (availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB &&
            availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            return availableFormat;
        }
    }

    // failing our preference for the standard format + SRGB, just get the first
    // one :(
    return availableFormats.at(0);
}

VkPresentModeKHR LowLevelRenderer::chooseSwapPresentMode(
    const std::vector<VkPresentModeKHR>& availablePresentModes) {
    // check if mailbox mode (triple buffering) is available to improve latency
    // Note: Having the framerate unlocked like this seems to fuck up my laptop.
    // Double buffering is much smoother.
    // for (const auto& availablePresentMode : availablePresentModes) {
    //    if (availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR) {
    //        return availablePresentMode;
    //    }
    //}

    // the only present mode guaranteed to exist (vertical sync)
    return VK_PRESENT_MODE_FIFO_KHR;
}

VkExtent2D LowLevelRenderer::chooseSwapExtent(
    const VkSurfaceCapabilitiesKHR& capabilities) {
    if (capabilities.currentExtent.width ==
            std::numeric_limits<uint32_t>::max() &&
        capabilities.currentExtent.height ==
            std::numeric_limits<uint32_t>::max()) {
        // width/height set to special max val, need to choose best pixel
        // resolution manually
        int width = 0, height = 0;
        glfwGetFramebufferSize(this->window, &width, &height);

        return {
            // clamp values w/in range supported by driver (GLFW window is
            // bigger
            // than supported swap image????)
            .width = std::clamp(static_cast<uint32_t>(width),
                                capabilities.minImageExtent.width,
                                capabilities.maxImageExtent.width),
            .height = std::clamp(static_cast<uint32_t>(height),
                                 capabilities.minImageExtent.height,
                                 capabilities.maxImageExtent.height),
        };
    }

    // width/height already set, just match the window resolution
    return capabilities.currentExtent;
}

void LowLevelRenderer::createSwapChain(void) {
    // query all the information we need to make decisions about configuration
    const auto swapChainSupport = querySwapChainSupport(this->physicalDevice);

    const auto extent = this->chooseSwapExtent(swapChainSupport.capabilities);
    const auto surfaceFormat =
        this->chooseSwapSurfaceFormat(swapChainSupport.formats);
    const auto presentMode =
        this->chooseSwapPresentMode(swapChainSupport.presentModes);

    // request one more image than the minimum to reduce application waiting
    // time when requesting images from the swap chain
    uint32_t imageCnt = swapChainSupport.capabilities.minImageCount + 1;

    // clamp to max
    // note: 0 is a special value that means there is no max
    if (swapChainSupport.capabilities.maxImageCount &&
        imageCnt > swapChainSupport.capabilities.maxImageCount) {
        imageCnt = swapChainSupport.capabilities.maxImageCount;
    }

    VkSwapchainCreateInfoKHR createInfo = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,

        // which surface should images be rendered to?
        .surface = this->surface,

        // details of swap chain images
        .minImageCount = imageCnt,
        .imageFormat = surfaceFormat.format,
        .imageColorSpace = surfaceFormat.colorSpace,
        .imageExtent = extent,
        .imageArrayLayers = 1, // only relevant for stereoscopic 3D (lmao)
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,

        // transforms (rotations, flips, etc.) can be applied to entire image
        // we'll just leave them alone, though
        .preTransform = swapChainSupport.capabilities.currentTransform,

        // should the alpha channel be used for blending w/ other windows in the
        // window system?
        // we'll just ignore the alpha channel
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,

        // when should images be accepted from the application and presented to
        // the screen?
        .presentMode = presentMode,

        // clips triangles obscured by other windows
        .clipped = VK_TRUE,

        // for now we'll pretend we never need to recreate the swap chain
        .oldSwapchain = VK_NULL_HANDLE,

        // more details filled in below
    };

    // how to handle images used by multiple queues (graphics and presentation)
    const auto indices = this->findQueueFamilies(this->physicalDevice);
    uint32_t queueFamilyIndices[] = {
        indices.graphicsComputeFamily.value(),
        indices.presentFamily.value(),
    };

    if (indices.graphicsComputeFamily != indices.presentFamily) {
        // queues are actually different, we'll settle for the performance loss
        // of using concurrent mode to share images
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;

        // must specify sharing details in advance
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        // queues are the same (likely), must obviously use exclusive mode
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;

        createInfo.queueFamilyIndexCount = 0;     // optional
        createInfo.pQueueFamilyIndices = nullptr; // optional
    }

    // ~finally~ create the swapchain
    if (vkCreateSwapchainKHR(this->logicalDevice, &createInfo, nullptr,
                             &this->swapChain) != VK_SUCCESS) {
        throw std::runtime_error("failed to create swap chain!");
    }

    // retrieve swap chain image handles created by the driver
    // note: we only specified min number of images, driver could make more
    vkGetSwapchainImagesKHR(this->logicalDevice, this->swapChain, &imageCnt,
                            nullptr);
    this->swapChainImages.resize(imageCnt);

    vkGetSwapchainImagesKHR(this->logicalDevice, this->swapChain, &imageCnt,
                            this->swapChainImages.data());

    // store the image format and extent for later
    this->swapChainImageFormat = surfaceFormat.format;
    this->swapChainExtent = extent;
}

void LowLevelRenderer::cleanupSwapChain(void) {
    // framebuffers need to be destroyed before the image views and render pass
    // that they are based on
    for (auto& framebuffer : this->swapChainFramebuffers) {
        vkDestroyFramebuffer(this->logicalDevice, framebuffer, nullptr);
    }

    // unlike images, views are created by us
    for (auto& imageView : this->swapChainImageViews) {
        vkDestroyImageView(this->logicalDevice, imageView, nullptr);
    }

    // note: swap chain images implicitly destroyed with swap chain
    vkDestroySwapchainKHR(this->logicalDevice, this->swapChain, nullptr);

    // destroy color resources
    // vkDestroyImageView(this->logicalDevice, this->colorImageView, nullptr);
    // vkDestroyImage(this->logicalDevice, this->colorImage, nullptr);
    // vkFreeMemory(this->logicalDevice, this->colorImageMemory, nullptr);

    // destroy depth resources
    // vkDestroyImageView(this->logicalDevice, this->depthImageView, nullptr);
    // vkDestroyImage(this->logicalDevice, this->depthImage, nullptr);
    // vkFreeMemory(this->logicalDevice, this->depthImageMemory, nullptr);
}

void LowLevelRenderer::recreateSwapChain(void) {
    int width = 0, height = 0;
    // glfwGetFramebufferSize(this->window, &width, &height);

    // if window is minimized, wait until it's back in the foreground
    // Note: Not relevant for Wayland/GNOME window manager.
    while (width == 0 || height == 0) {
        glfwGetFramebufferSize(this->window, &width, &height);
        glfwWaitEvents();
    }

    vkDeviceWaitIdle(this->logicalDevice);

    // free the objects before re-creating them
    this->cleanupSwapChain();

    this->createSwapChain();
    this->createImageViews();
    // this->createColorResources();
    // this->createDepthResources(); // depth buffer should match color buffer
    // res
    this->createFramebuffers();
}

VkImageView
LowLevelRenderer::createImageView(const VkImage& image, const VkFormat& format,
                                  const VkImageAspectFlags& aspectFlags,
                                  const uint32_t mipLevels) {
    VkImageViewCreateInfo createInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image,

        // specify how the image should be interpreted
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = format,

        // allows you to swizzle the color channels around, or map them to
        // constants
        .components =
            {
                .r = VK_COMPONENT_SWIZZLE_IDENTITY,
                .g = VK_COMPONENT_SWIZZLE_IDENTITY,
                .b = VK_COMPONENT_SWIZZLE_IDENTITY,
                .a = VK_COMPONENT_SWIZZLE_IDENTITY,
            },

        // describes the image's purpose and which part to access
        // we'll use them as color targets w/o multiple layers
        .subresourceRange =
            {
                .aspectMask = aspectFlags,
                .baseMipLevel = 0,
                .levelCount = mipLevels,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
    };

    VkImageView imageView = VK_NULL_HANDLE;
    if (vkCreateImageView(this->logicalDevice, &createInfo, nullptr,
                          &imageView) != VK_SUCCESS) {
        throw std::runtime_error("failed to create image view!");
    }

    return imageView;
}

void LowLevelRenderer::createImageViews(void) {
    this->swapChainImageViews.resize(this->swapChainImages.size());

    for (size_t i = 0; i < this->swapChainImages.size(); ++i) {
        this->swapChainImageViews.at(i) = this->createImageView(
            this->swapChainImages.at(i), this->swapChainImageFormat,
            VK_IMAGE_ASPECT_COLOR_BIT, 1);
    }
}

void LowLevelRenderer::createRenderPass(void) {
    const VkAttachmentDescription colorAttachment = {
        // a single color buffer attachment represented by one of the swap
        // chain images
        .format = this->swapChainImageFormat,
        //.samples = this->msaaSamples,
        .samples = VK_SAMPLE_COUNT_1_BIT,

        // clear the framebuffer to black before rendering, store rendered
        // contents in the framebuffer after rendering (so we can put them on
        // the screen!)
        // Note: These apply to the color and depth data.
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,

        // not using the stencil buffer
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,

        // don't care what layout the image is in before rendering (we're going
        // to clear it)
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        // multisampled images cannot be presented directly, will be resolved
        //.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
    };

    const VkAttachmentDescription depthAttachment = {
        // depth buffer attachment
        .format = this->findDepthFormat(),
        .samples = this->msaaSamples,

        // don't need to store, b/c data won't be used after drawing
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,

        // not using the stencil buffer
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,

        // don't care what layout the image is in before rendering (we're going
        // to clear it)
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        // transition to layout suitable for depth image attachment
        .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
    };

    const VkAttachmentDescription colorAttachmentResolve = {
        // multisampled color attachment will be resolved to a regular image
        // with 1 sample per pixel
        .format = this->swapChainImageFormat,
        .samples = VK_SAMPLE_COUNT_1_BIT,

        // no need for explicit clear here, will carry over from above
        .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,

        // not using the stencil buffer
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,

        // this is the image that will actually get presented to the screen!
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
    };

    std::array<VkAttachmentDescription, 1> attachments = {
        colorAttachment,
        // depthAttachment,
        // colorAttachmentResolve,
    };

    // each subpass can reference one or more of the framebuffer attachments
    // associated with a render pass
    const VkAttachmentReference colorAttachmentRef = {
        .attachment = 0,

        // Vulkan will automatically transition the attachment to whatever
        // layout we want when the subpass starts
        .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };

    const VkAttachmentReference depthAttachmentRef = {
        .attachment = 1,
        .layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
    };

    const VkAttachmentReference colorAttachmentResolveRef = {
        .attachment = 2,
        .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };

    const VkSubpassDescription subpass = {
        // could also be a compute or raytracing pass, etc.
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,

        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachmentRef,
        //.pResolveAttachments = &colorAttachmentResolveRef,

        // can only reference a single depth+stencil attachment
        //.pDepthStencilAttachment = &depthAttachmentRef,
    };

    // dependency to control when (implicit) image layout transition at the
    // start of the render pass occurs
    VkSubpassDependency dependency = {
        // refers to implicit subpass before/after the render pass
        .srcSubpass = VK_SUBPASS_EXTERNAL,
        .dstSubpass = 0,

        // wait to write to the color attachment until the swap chain is
        // finished reading from the image
        // also wait to write to the depth attachment until the early fragment
        // tests (want to avoid a conflict between the write-clear load op and
        // the layout transition)
        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
        /*| VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT*/,
        .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
        /*| VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT*/,
        .srcAccessMask = 0,
        .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT
        /*| VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT*/,
    };

    // finally, create the actual render pass
    VkRenderPassCreateInfo renderPassInfo = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,

        .attachmentCount = static_cast<uint32_t>(attachments.size()),
        .pAttachments = attachments.data(),
        .subpassCount = 1,
        .pSubpasses = &subpass,
        .dependencyCount = 1,
        .pDependencies = &dependency,
    };

    if (vkCreateRenderPass(this->logicalDevice, &renderPassInfo, nullptr,
                           &this->renderPass) != VK_SUCCESS) {
        throw std::runtime_error("failed to create render pass!");
    }
}

/**
 * Helper function to load binary data from SPIR-V files.
 */
static std::vector<std::byte> readFile(const std::string& filename) {
    // start at the end of the file, open as binary
    std::ifstream file(filename, std::ios::ate | std::ios::binary);

    if (!file.is_open()) {
        throw std::runtime_error("failed to open file!");
    }

    // from the end, we can allocate a buffer first!
    std::size_t fileSize = static_cast<std::size_t>(file.tellg());
    std::vector<std::byte> buffer(fileSize);

    // seek back to the beginning, read all bytes at once
    file.seekg(0);
    file.read(reinterpret_cast<char*>(buffer.data()), fileSize);

    file.close();
    return buffer;
}

VkShaderModule
LowLevelRenderer::createShaderModule(const std::vector<std::byte>& code) {
    VkShaderModuleCreateInfo createInfo = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,

        // size specified in bytes, buffer viewed as uint32_t*
        .codeSize = code.size(),
        .pCode = reinterpret_cast<const uint32_t*>(code.data()),
    };

    VkShaderModule shaderModule = VK_NULL_HANDLE;
    if (vkCreateShaderModule(this->logicalDevice, &createInfo, nullptr,
                             &shaderModule) != VK_SUCCESS) {
        throw std::runtime_error("failed to create shader module!");
    }

    return shaderModule;
}

void LowLevelRenderer::createDescriptorSetLayout(void) {
    VkDescriptorSetLayoutBinding uboLayoutBinding = {
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        // shader could access an array of UBOs
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .pImmutableSamplers = nullptr, // optional
    };

    VkDescriptorSetLayoutBinding samplerLayoutBinding = {
        .binding = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };

    std::array<VkDescriptorSetLayoutBinding, 2> bindings = {
        uboLayoutBinding, samplerLayoutBinding};

    // all bindings are combined into one layout
    VkDescriptorSetLayoutCreateInfo layoutInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,

        // simply an array of the bindings
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    };

    if (vkCreateDescriptorSetLayout(this->logicalDevice, &layoutInfo, nullptr,
                                    &this->descriptorSetLayout) != VK_SUCCESS) {
        throw std::runtime_error("failed to create descriptor set layout!");
    }
}

void LowLevelRenderer::createComputeDescriptorSetLayout(void) {
    VkDescriptorSetLayoutBinding uboLayoutBinding = {
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr, // optional
    };

    VkDescriptorSetLayoutBinding ssboLastFrameBinding = {
        .binding = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr,
    };

    VkDescriptorSetLayoutBinding ssboCurrentFrameBinding = {
        .binding = 2,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr,
    };

    std::array<VkDescriptorSetLayoutBinding, 3> bindings = {
        uboLayoutBinding,
        ssboLastFrameBinding,
        ssboCurrentFrameBinding,
    };

    // all bindings are combined into one layout
    VkDescriptorSetLayoutCreateInfo layoutInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,

        // simply an array of the bindings
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    };

    if (vkCreateDescriptorSetLayout(this->logicalDevice, &layoutInfo, nullptr,
                                    &this->computeDescriptorSetLayout) !=
        VK_SUCCESS) {
        throw std::runtime_error(
            "failed to create compute descriptor set layout!");
    }
}

void LowLevelRenderer::createGraphicsPipeline(void) {
    /* ---------------------------- */
    /* Programmable Pipeline Stages */
    /* ---------------------------- */

    // load the bytecode of the two shaders
    const auto vertShaderCode = readFile(VERTEX_SHADER_FILE),
               fragShaderCode = readFile(FRAGMENT_SHADER_FILE);

    std::cout << "\nSize of vertex shader:\t" << vertShaderCode.size() << "B\n"
              << "Size of fragment shader:\t" << fragShaderCode.size() << "B\n";

    // wrap bytecode in shader modules
    const auto vertShaderModule = this->createShaderModule(vertShaderCode),
               fragShaderModule = this->createShaderModule(fragShaderCode);

    // configure shader pipeline stages
    VkPipelineShaderStageCreateInfo shaderStages[] = {
        VkPipelineShaderStageCreateInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_VERTEX_BIT,

            // shader module and entry point
            .module = vertShaderModule,
            .pName = "main",
        },

        VkPipelineShaderStageCreateInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,

            // shader module and entry point
            .module = fragShaderModule,
            .pName = "main",
        },
    };

    /* ------------------------------ */
    /* Fixed-Function Pipeline Stages */
    /* ------------------------------ */

    // Dynamic State
    // these config values will be ignored, and we're required to set them at
    // drawing time
    const std::vector<VkDynamicState> dynamicStates = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR,
    };

    VkPipelineDynamicStateCreateInfo dynamicState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
        .pDynamicStates = dynamicStates.data(),
    };

    // Vertex Input
    // describes the format of vertex data
    // auto bindingDescription = Vertex::getBindingDescription();
    // auto attributeDescriptions = Vertex::getAttributeDescriptions();
    auto bindingDescription = Particle::getBindingDescription();
    auto attributeDescriptions = Particle::getAttributeDescriptions();

    VkPipelineVertexInputStateCreateInfo vertexInputInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,

        // Bindings: spacing between data and whether the data is per-vertex or
        // per-instance
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &bindingDescription,

        // Attribute descriptions: types of attributes, which bindings to load
        // them from and at what offset
        .vertexAttributeDescriptionCount =
            static_cast<uint32_t>(attributeDescriptions.size()),
        .pVertexAttributeDescriptions = attributeDescriptions.data(),
    };

    // Input Assembly
    // describes what kind of geometry will be drawn
    VkPipelineInputAssemblyStateCreateInfo inputAssembly = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,

        // every three vertices is a separate triangle
        //.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        .topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST,

        // would allow splitting _STRIP topologies w/ special index 0xFFFF, etc.
        .primitiveRestartEnable = VK_FALSE,
    };

    // Viewports and Scissors
    // describes the region of the framebuffer output will be rendered to
    /* VkViewport viewport = {
        // viewport is usually just the entire framebuffer
        .x = 0.f,
        .y = 0.f,
        .width = static_cast<float>(this->swapChainExtent.width),
        .height = static_cast<float>(this->swapChainExtent.height),

        .minDepth = 0.f,
        .maxDepth = 1.f,
    };

    VkRect2D scissor = {
        .offset = {0, 0},
        .extent = this->swapChainExtent,
    }; */

    VkPipelineViewportStateCreateInfo viewportState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        // w/ dynamic state, we ~only~ need to set counts, actual setup would
        // occur at drawing time
        // note: some GPUs allow multiple viewports/scissors, so those members
        // accept arrays
        .viewportCount = 1,
        //.pViewports = &viewport,
        .scissorCount = 1,
        //.pScissors = &scissor,
    };

    // Rasterizer
    // creates fragments and performs depth testing, face culling, and the
    // scissor test
    VkPipelineRasterizationStateCreateInfo rasterizer = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,

        // would clamp fragments to near/far clip plane instead of discarding
        // them
        .depthClampEnable = VK_FALSE,

        // would disable the rasterizer stage entirely
        .rasterizerDiscardEnable = VK_FALSE,

        // fill polygon areas with fragments, as opposed to just edges or
        // vertices
        .polygonMode = VK_POLYGON_MODE_FILL,

        // which faces are fronts, which to cull
        .cullMode = VK_CULL_MODE_BACK_BIT,
        // had to flip y-axis in projection matrix, vertices drawn anticlockwise
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,

        // depth-biasing is built-in now!!
        .depthBiasEnable = VK_FALSE,
        .depthBiasConstantFactor = 0.f, // optional
        .depthBiasClamp = 0.f,          // optional
        .depthBiasSlopeFactor = 0.f,    // optional

        // thickness of lines in terms of fragments
        .lineWidth = 1.f,
    };

    // Multisampling
    // combines fragment shader results (colors) of multiple triangles that
    // rasterize to the same pixel
    // Note: Requires enabling a GPU feature
    VkPipelineMultisampleStateCreateInfo multisampling = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,

        //.rasterizationSamples = this->msaaSamples,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
        //.sampleShadingEnable = VK_TRUE,
        .sampleShadingEnable = VK_FALSE,
        // min fraction for sample-rate shading (closer to 1 is smoother)
        .minSampleShading = .2f,
        .pSampleMask = nullptr,            // optional
        .alphaToCoverageEnable = VK_FALSE, // optional
        .alphaToOneEnable = VK_FALSE,      // optional
    };

    // Depth and Stencil Testing
    // if using a depth and/or stencil buffer, need to configure it here
    VkPipelineDepthStencilStateCreateInfo depthStencilTest = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,

        // compare fragments to contents of depth buffer
        .depthTestEnable = VK_TRUE,
        // update depth buffer contents after performing depth test
        .depthWriteEnable = VK_TRUE,

        // conventional depth test (lower == closer)
        .depthCompareOp = VK_COMPARE_OP_LESS,

        // would let you only keep a sub-range of the full [0, 1] depth range
        .depthBoundsTestEnable = VK_FALSE,

        .stencilTestEnable = VK_FALSE,
        .front = {}, // optional
        .back = {},  // optional

        // see depth bounds test above
        .minDepthBounds = 0.f, // optional
        .maxDepthBounds = 1.f, // optional
    };

    // Color Blending
    // determines how colors output by the fragment shader are combined with the
    // color already in the framebuffer (fragments map to the same pixel)

    // this one contains the configuration per-framebuffer
    VkPipelineColorBlendAttachmentState colorBlendAttachment = {
        // pass fragment shader result through unmodified (overwrite)
        //.blendEnable = VK_FALSE,
        .blendEnable = VK_TRUE,

        // parameters for blend operation
        // (src factor * src color) <blend op> (dst factor * dst color)
        //.srcColorBlendFactor = VK_BLEND_FACTOR_ONE,  // optional
        //.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO, // optional
        //.colorBlendOp = VK_BLEND_OP_ADD,             // optional
        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD,

        // parameters for alpha blend
        //.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,  // optional
        //.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO, // optional
        //.alphaBlendOp = VK_BLEND_OP_ADD,             // optional
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
        .alphaBlendOp = VK_BLEND_OP_ADD,

        // regardless of whether blending is turned on, the final color is AND'd
        // with this color mask channel as a final step
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                          VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };

    // for alpha blending
    /* VkPipelineColorBlendAttachmentState colorBlendAttachment = {
        // perform blending operation described above
        .blendEnable = VK_TRUE,

        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD,

        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
        .alphaBlendOp = VK_BLEND_OP_ADD,

        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                          VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    }; */

    // this one reference the entire AoS for all the framebuffers
    VkPipelineColorBlendStateCreateInfo colorBlending = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,

        // combine old + new color using bitwise op
        // Note: This automatically DISABLES blending!
        .logicOpEnable = VK_FALSE,
        .logicOp = VK_LOGIC_OP_COPY, // optional

        .attachmentCount = 1,
        .pAttachments = &colorBlendAttachment,

        // these constants can be accessed from the color blend attachment via
        // certain values of the VkBlendFactor enum (e.g.,
        // VK_BLEND_FACTOR_CONSTANT_COLOR)
        .blendConstants = {0.f, 0.f, 0.f, 0.f},
        // designated initializers don't really work in C++ D:
        //.blendConstants[0] = 0.f, // R_c (optional)
        //.blendConstants[1] = 0.f, // G_c (optional)
        //.blendConstants[2] = 0.f, // B_c (optional)
        //.blendConstants[3] = 0.f, // A_c (optional)
    };

    // Pipeline Layout
    // describes uniforms, push constants that will be passed to shaders
    VkPipelineLayoutCreateInfo pipelineLayoutInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,

        //.setLayoutCount = 1,
        .setLayoutCount = 0,
        //.pSetLayouts = &this->descriptorSetLayout,
        .pSetLayouts = VK_NULL_HANDLE,

        // no push constants for now
        .pushConstantRangeCount = 0,    // optional
        .pPushConstantRanges = nullptr, // optional
    };

    if (vkCreatePipelineLayout(this->logicalDevice, &pipelineLayoutInfo,
                               nullptr, &this->pipelineLayout) != VK_SUCCESS) {
        throw std::runtime_error("failed to create pipeline layout!");
    }

    /* ----------------- */
    /* The Full Pipeline */
    /* ----------------- */

    VkGraphicsPipelineCreateInfo pipelineInfo = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,

        // programmable stages
        .stageCount = 2,
        .pStages = shaderStages,

        // fixed-function stages
        .pVertexInputState = &vertexInputInfo,
        .pInputAssemblyState = &inputAssembly,
        .pViewportState = &viewportState,
        .pRasterizationState = &rasterizer,
        .pMultisampleState = &multisampling,
        //.pDepthStencilState = &depthStencilTest,
        .pColorBlendState = &colorBlending,
        .pDynamicState = &dynamicState,

        // pipeline layout
        .layout = this->pipelineLayout,

        // render passes / subpasses
        .renderPass = this->renderPass,
        .subpass = 0, // index

        // can create new pipeline as derivative of existing one
        .basePipelineHandle = VK_NULL_HANDLE, // optional
        .basePipelineIndex = -1,              // optional
    };

    if (vkCreateGraphicsPipelines(this->logicalDevice, VK_NULL_HANDLE, 1,
                                  &pipelineInfo, nullptr,
                                  &this->graphicsPipeline) != VK_SUCCESS) {
        throw std::runtime_error("failed to create graphics pipeline!");
    }

    // we're allowed to delete the shader modules once the pipeline is created
    vkDestroyShaderModule(this->logicalDevice, fragShaderModule, nullptr);
    vkDestroyShaderModule(this->logicalDevice, vertShaderModule, nullptr);
}

void LowLevelRenderer::createComputePipeline(void) {
    /* -- Read Compute Shader, Create Module -- */

    const auto compShaderCode = readFile(COMPUTE_SHADER_FILE);
    std::cout << "Size of compute shader:\t" << compShaderCode.size() << "B\n";

    const auto compShaderModule = this->createShaderModule(compShaderCode);

    VkPipelineShaderStageCreateInfo computeShaderStageInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = VK_SHADER_STAGE_COMPUTE_BIT,

        .module = compShaderModule,
        .pName = "main",
    };

    /* -- Create Compute Pipeline Layout -- */

    VkPipelineLayoutCreateInfo pipelineLayoutInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,

        .setLayoutCount = 1,
        .pSetLayouts = &this->computeDescriptorSetLayout,
    };

    if (vkCreatePipelineLayout(this->logicalDevice, &pipelineLayoutInfo,
                               nullptr,
                               &this->computePipelineLayout) != VK_SUCCESS) {
        throw std::runtime_error("failed to create compute pipeline layout!");
    }

    /* -- Create Compute Pipeline -- */

    VkComputePipelineCreateInfo pipelineInfo = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,

        .stage = computeShaderStageInfo,
        .layout = this->computePipelineLayout,
    };

    if (vkCreateComputePipelines(this->logicalDevice, VK_NULL_HANDLE, 1,
                                 &pipelineInfo, nullptr,
                                 &this->computePipeline) != VK_SUCCESS) {
        throw std::runtime_error("failed to create compute pipeline!");
    }

    vkDestroyShaderModule(this->logicalDevice, compShaderModule, nullptr);
}

void LowLevelRenderer::createFramebuffers(void) {
    // one framebuffer per image view
    this->swapChainFramebuffers.resize(this->swapChainImageViews.size());

    for (std::size_t i = 0; i < this->swapChainImageViews.size(); ++i) {
        // same order as attachment descriptions in render pass!!
        std::array<VkImageView, 1> attachments = {
            // this->colorImageView,
            // this->depthImageView,
            this->swapChainImageViews.at(i),
        };

        VkFramebufferCreateInfo framebufferInfo = {
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,

            // which render pass is this framebuffer compatible with (same
            // number/type of attachments)
            .renderPass = this->renderPass,

            // these are bound to the attachment descriptions referenced by the
            // render pass
            .attachmentCount = static_cast<uint32_t>(attachments.size()),
            .pAttachments = attachments.data(),

            .width = this->swapChainExtent.width,
            .height = this->swapChainExtent.height,
            .layers = 1,
        };

        if (vkCreateFramebuffer(this->logicalDevice, &framebufferInfo, nullptr,
                                &this->swapChainFramebuffers.at(i)) !=
            VK_SUCCESS) {
            throw std::runtime_error("failed to create framebuffer!");
        }
    }
}

void LowLevelRenderer::transitionImageLayout(const VkImage& image,
                                             const VkFormat& format,
                                             const VkImageLayout& oldLayout,
                                             const VkImageLayout& newLayout,
                                             const uint32_t mipLevels) {
    auto commandBuffer =
        this->beginSingleTimeCommands(this->graphicsCommandPool);

    /* -- Set Up Image Memory Barrier -- */

    VkImageMemoryBarrier barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,

        .srcAccessMask = VK_ACCESS_NONE, // see below
        .dstAccessMask = VK_ACCESS_NONE, // see below

        .oldLayout = oldLayout,
        .newLayout = newLayout,

        // barrier can also be used to transfer queue family ownership when
        // VK_SHARING_MODE_EXCLUSIVE is used
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,

        // which image is affected, and which part of the image
        .image = image,
        .subresourceRange =
            {
                // could be color, depth, stencil, metadata, etc.
                .aspectMask = VK_IMAGE_ASPECT_NONE, // see below
                .baseMipLevel = 0,
                .levelCount = mipLevels,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
    };

    // choose correct subresource aspect based on the new layout
    if (newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
        barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;

        if (LowLevelRenderer::hasStencilComponent(format)) {
            barrier.subresourceRange.aspectMask |= VK_IMAGE_ASPECT_STENCIL_BIT;
        }
    } else {
        barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    }

    /* -- Determine Access Masks and Pipeline Stages Based on Layouts -- */

    VkPipelineStageFlags srcStage = VK_PIPELINE_STAGE_NONE,
                         dstStage = VK_PIPELINE_STAGE_NONE;

    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
        newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        // transfer writes that don't need to wait on anything
        barrier.srcAccessMask = VK_ACCESS_NONE;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        dstStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
               newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        // shader reads should wait on transfer writes
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        srcStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        dstStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
               newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
        barrier.srcAccessMask = VK_ACCESS_NONE;
        barrier.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        dstStage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    } else {
        throw std::invalid_argument("unsupported layout transition!");
    }

    vkCmdPipelineBarrier(commandBuffer, srcStage, dstStage, 0, 0, nullptr, 0,
                         nullptr, 1, &barrier);

    this->endSingleTimeCommands(commandBuffer, this->graphicsCommandPool,
                                this->graphicsQueue);
}

void LowLevelRenderer::createImage(
    const uint32_t width, const uint32_t height, const uint32_t mipLevels,
    const VkSampleCountFlagBits& numSamples, const VkFormat& format,
    const VkImageTiling& tiling, const VkImageUsageFlags usage,
    const VkSharingMode& sharingMode,
    const std::vector<uint32_t> queueFamilyIndices,
    const VkMemoryPropertyFlags properties, VkImage& image,
    VkDeviceMemory& imageMemory) {
    VkImageCreateInfo imageInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .flags = 0, // optional

        // coordinate system for addressing texels
        .imageType = VK_IMAGE_TYPE_2D,
        .format = format,
        .extent =
            {
                .width = static_cast<uint32_t>(width),
                .height = static_cast<uint32_t>(height),
                .depth = 1,
            },

        // not using array textures, multisampling, or mip mapping for now
        .mipLevels = mipLevels,
        .arrayLayers = 1,
        .samples = numSamples,

        // only need to access texels from shader(s)
        .tiling = tiling,

        // used as transfer destination, sampler source, etc.
        .usage = usage,

        .sharingMode = sharingMode,
        .queueFamilyIndexCount =
            static_cast<uint32_t>(queueFamilyIndices.size()),
        .pQueueFamilyIndices = queueFamilyIndices.data(),

        // first transition discards texels
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };

    if (vkCreateImage(this->logicalDevice, &imageInfo, nullptr, &image) !=
        VK_SUCCESS) {
        throw std::runtime_error("failed to create image!");
    }

    // query memory requirements for texture image
    VkMemoryRequirements memRequirements;
    vkGetImageMemoryRequirements(this->logicalDevice, image, &memRequirements);

    VkMemoryAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,

        .allocationSize = memRequirements.size,
        .memoryTypeIndex =
            this->findMemoryType(memRequirements.memoryTypeBits, properties),
    };

    if (vkAllocateMemory(this->logicalDevice, &allocInfo, nullptr,
                         &imageMemory) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate image memory!");
    }

    // bind texture image to device-local memory
    vkBindImageMemory(this->logicalDevice, image, imageMemory, 0);
}

void LowLevelRenderer::generateMipmaps(const VkImage& image,
                                       const VkFormat& imageFormat,
                                       const int32_t texWidth,
                                       const int32_t texHeight,
                                       const uint32_t mipLevels) {
    // check if image format supports linear blitting
    VkFormatProperties formatProperties;
    vkGetPhysicalDeviceFormatProperties(this->physicalDevice, imageFormat,
                                        &formatProperties);

    if (!(formatProperties.optimalTilingFeatures &
          VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)) {
        throw std::runtime_error(
            "texture image format does not support linear blitting!");
    }

    /* -- Set Up Image Memory Barrier for Transitions -- */

    // we'll reuse this barrier (and most of its initial values) for each
    // transition
    VkImageMemoryBarrier barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .pNext = nullptr,

        .srcAccessMask = VK_ACCESS_NONE, // varies
        .dstAccessMask = VK_ACCESS_NONE, // varies

        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, // varies
        .newLayout = VK_IMAGE_LAYOUT_UNDEFINED, // varies

        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,

        .image = image,
        .subresourceRange =
            {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,

                .baseMipLevel = 0, // varies
                .levelCount = 1,

                .baseArrayLayer = 0,
                .layerCount = 1,
            },
    };

    /* -- Begin Recording -- */

    // vkCmdBlitImage is considered a transfer operation, but must be submitted
    // to a queue with graphics capability
    auto commandBuffer =
        this->beginSingleTimeCommands(this->graphicsCommandPool);

    int32_t mipWidth = texWidth, mipHeight = texHeight;

    for (uint32_t i = 1; i < mipLevels; ++i) {
        /* -- Transition Previous Level to Transfer Source -- */

        // wait for transfer writes to finish (either from initial
        // buffer-to-image copy or from previous blit command)
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.subresourceRange.baseMipLevel = i - 1;

        vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0,
                             nullptr, 1, &barrier);

        /* --  Blit From Previous Level to Current -- */

        VkImageBlit blit = {
            .srcSubresource =
                {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = i - 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1,
                },
            .srcOffsets =
                {
                    // note the Z-coordinate going from 0 to 1
                    // (2D images have a depth of 1)
                    {0, 0, 0},
                    {mipWidth, mipHeight, 1},
                },

            .dstSubresource =
                {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = i,
                    .baseArrayLayer = 0,
                    .layerCount = 1,
                },
            .dstOffsets =
                {
                    {0, 0, 0},
                    // each mip level half the size of previous, avoid 0
                    // dimensions
                    {std::max(mipWidth / 2, 1), std::max(mipHeight / 2, 1), 1},
                },
        };

        vkCmdBlitImage(
            commandBuffer, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);

        /* -- Transition Previous Level to Shader Source -- */

        // wait on transfer reads
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.subresourceRange.baseMipLevel = i - 1;

        vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0,
                             nullptr, 0, nullptr, 1, &barrier);

        // halve the next mip level size
        // Note: For non-square images, once the smaller dimension reaches 1, it
        // should remain there for all remaining mip levels.
        mipWidth = std::max(mipWidth / 2, 1);
        mipHeight = std::max(mipHeight / 2, 1);
    }

    /* -- Transition Very Last Level to Shader Source -- */

    // wait on transfer writes
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.subresourceRange.baseMipLevel = mipLevels - 1;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr,
                         0, nullptr, 1, &barrier);

    /* -- Stop Recording -- */

    this->endSingleTimeCommands(commandBuffer, this->graphicsCommandPool,
                                this->graphicsQueue);
}

void LowLevelRenderer::createTextureImage(void) {
    /* -- Load Image Into an Array of Pixels -- */

    int texWidth = 0, texHeight = 0, texChannels = 0;
    auto pixels = stbi_load(TEXTURE_IMAGE_FILE.c_str(), &texWidth, &texHeight,
                            &texChannels, STBI_rgb_alpha);
    // 4 bytes per pixel (RGBA)
    VkDeviceSize imageSize = texWidth * texHeight * 4;

    if (!pixels) {
        throw std::runtime_error("failed to load texture image!");
    }

    // determine mip levels for this texture
    // Note: +1 so that original image has a mip level.
    this->textureMipLevels = static_cast<uint32_t>(std::floor(
                                 std::log2(std::max(texWidth, texHeight)))) +
                             1;
    // std::cout << "MIP LEVELS: " << this->textureMipLevels << "\n";

    /* -- Copy Pixels to Host-Visible Staging Buffer -- */

    VkBuffer stagingBuffer;
    VkDeviceMemory stagingBufferMemory;

    const auto queueFamilyIndices =
        this->findQueueFamilies(this->physicalDevice);

    this->createBuffer(imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                       VK_SHARING_MODE_EXCLUSIVE,
                       {queueFamilyIndices.transferFamily.value()},
                       VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                           VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                       stagingBuffer, stagingBufferMemory);

    void* data = nullptr;
    vkMapMemory(this->logicalDevice, stagingBufferMemory, 0, imageSize, 0,
                &data);
    memcpy(data, pixels, static_cast<std::size_t>(imageSize));
    vkUnmapMemory(this->logicalDevice, stagingBufferMemory);

    // clean up after stb
    stbi_image_free(pixels);

    /* -- Create Image Object Backed by Device-Local Memory -- */

    this->createImage(
        texWidth, texHeight, this->textureMipLevels, VK_SAMPLE_COUNT_1_BIT,
        VK_FORMAT_R8G8B8A8_SRGB, VK_IMAGE_TILING_OPTIMAL,
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
            VK_IMAGE_USAGE_SAMPLED_BIT,
        VK_SHARING_MODE_CONCURRENT,
        {queueFamilyIndices.transferFamily.value(),
         queueFamilyIndices.graphicsComputeFamily.value()},
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, this->textureImage,
        this->textureImageMemory);

    /* -- Copy Staging Buffer to Texture Image -- */

    // transition to layout optimal for copying pixels to
    this->transitionImageLayout(
        this->textureImage, VK_FORMAT_R8G8B8A8_SRGB, VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, this->textureMipLevels);

    // perform the copy
    this->copyBufferToImage(stagingBuffer, this->textureImage,
                            static_cast<uint32_t>(texWidth),
                            static_cast<uint32_t>(texHeight));

    // Transitioned to VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL during mipmap
    // generation!

    // final transition to prepare image for shader access
    // this->transitionImageLayout(this->textureImage, VK_FORMAT_R8G8B8A8_SRGB,
    //                            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
    //                            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    //                            this->textureMipLevels);
    //

    /* -- Generate Mipmaps -- */

    this->generateMipmaps(this->textureImage, VK_FORMAT_R8G8B8A8_SRGB, texWidth,
                          texHeight, this->textureMipLevels);

    /* -- Clean Up Staging Buffer -- */

    vkDestroyBuffer(this->logicalDevice, stagingBuffer, nullptr);
    vkFreeMemory(this->logicalDevice, stagingBufferMemory, nullptr);
}

void LowLevelRenderer::createTextureImageView(void) {
    this->textureImageView = this->createImageView(
        this->textureImage, VK_FORMAT_R8G8B8A8_SRGB, VK_IMAGE_ASPECT_COLOR_BIT,
        this->textureMipLevels);
}

void LowLevelRenderer::createTextureSampler(void) {
    // need to know device capabilities
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(this->physicalDevice, &properties);

    // specifies all filters and transformations to apply
    VkSamplerCreateInfo samplerInfo = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,

        // filters for over- and undersampling
        // only options are nearest and linear
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,

        // LOD is used to select two mip levels to be sampled, results linearlly
        // blended
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,

        // transformation mode for sampling outside texture boundaries
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,

        // allows us to force offset the chosen LOD
        .mipLodBias = 0.f, // optional

        // anisotropic filtering for handling undersampling at oblique angles
        .anisotropyEnable = VK_TRUE,
        .maxAnisotropy = properties.limits.maxSamplerAnisotropy,

        // if enabled, texels first compared to a value, result used in
        // filtering operations
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,

        .minLod = 0.f, // optional
        .maxLod = static_cast<float>(this->textureMipLevels),

        // color used for clamp-to-border transformation
        // can be black, white, or transparent, float or int
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,

        // almost always use normalized [0, 1) coordinates
        .unnormalizedCoordinates = VK_FALSE,
    };

    if (vkCreateSampler(this->logicalDevice, &samplerInfo, nullptr,
                        &this->textureSampler) != VK_SUCCESS) {
        throw std::runtime_error("failed to create texture sampler!");
    }
}

void LowLevelRenderer::createCommandPools(void) {
    const auto queueFamilyIndices =
        this->findQueueFamilies(this->physicalDevice);

    VkCommandPoolCreateInfo poolInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,

        // allow command buffers to be rerecorded individually
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,

        // this pool can only allocate command buffers that are submitted to the
        // graphics queue (drawing commands)
        .queueFamilyIndex = queueFamilyIndices.graphicsComputeFamily.value(),
    };

    if (vkCreateCommandPool(this->logicalDevice, &poolInfo, nullptr,
                            &this->graphicsCommandPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create graphics command pool!");
    }

    // also create pool for transfer commands
    poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    poolInfo.queueFamilyIndex = queueFamilyIndices.transferFamily.value();

    if (vkCreateCommandPool(this->logicalDevice, &poolInfo, nullptr,
                            &this->transferCommandPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create transfer command pool!");
    }
}

VkFormat
LowLevelRenderer::findSupportedFormat(const std::vector<VkFormat>& candidates,
                                      const VkImageTiling& tiling,
                                      const VkFormatFeatureFlags& features) {
    for (const auto& format : candidates) {
        VkFormatProperties props;
        vkGetPhysicalDeviceFormatProperties(this->physicalDevice, format,
                                            &props);

        // check use cases that are supported with the selected tiling mode
        if ((tiling == VK_IMAGE_TILING_LINEAR &&
             (props.linearTilingFeatures & features) == features) ||
            (tiling == VK_IMAGE_TILING_OPTIMAL &&
             (props.optimalTilingFeatures & features) == features)) {
            return format;
        }
    }

    throw std::runtime_error("failed to find supported format!");
}

VkFormat LowLevelRenderer::findDepthFormat(void) {
    // format must have a depth component, use optimal tiling, and support being
    // used as a depth attachment
    return this->findSupportedFormat(
        {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT,
         VK_FORMAT_D24_UNORM_S8_UINT},
        VK_IMAGE_TILING_OPTIMAL,
        VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
}

bool LowLevelRenderer::hasStencilComponent(const VkFormat& format) {
    return format == VK_FORMAT_D32_SFLOAT_S8_UINT ||
           format == VK_FORMAT_D24_UNORM_S8_UINT;
}

void LowLevelRenderer::createColorResources(void) {
    const auto colorFormat = this->swapChainImageFormat;
    const auto queueFamilyIndices =
        this->findQueueFamilies(this->physicalDevice);

    // same as weap chain images, but with multiple samples
    this->createImage(this->swapChainExtent.width, this->swapChainExtent.height,
                      1, this->msaaSamples, colorFormat,
                      VK_IMAGE_TILING_OPTIMAL,
                      VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT |
                          VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
                      VK_SHARING_MODE_EXCLUSIVE,
                      {queueFamilyIndices.graphicsComputeFamily.value()},
                      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, this->colorImage,
                      this->colorImageMemory);
    this->colorImageView = this->createImageView(this->colorImage, colorFormat,
                                                 VK_IMAGE_ASPECT_COLOR_BIT, 1);
}

void LowLevelRenderer::createDepthResources(void) {
    // find a suitable format for the depth image
    const auto depthFormat = this->findDepthFormat();

    const auto queueFamilyIndices =
        this->findQueueFamilies(this->physicalDevice);

    // same resolution as the color attachment, usage that allows use as a depth
    // attachment, optimal tiling, and device-local memory
    this->createImage(
        this->swapChainExtent.width, this->swapChainExtent.height, 1,
        this->msaaSamples, depthFormat, VK_IMAGE_TILING_OPTIMAL,
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_SHARING_MODE_EXCLUSIVE,
        {queueFamilyIndices.graphicsComputeFamily.value()},
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, this->depthImage,
        this->depthImageMemory);
    this->depthImageView = this->createImageView(this->depthImage, depthFormat,
                                                 VK_IMAGE_ASPECT_DEPTH_BIT, 1);

    // not really necessary, as we handle this in the render pass on loads
    this->transitionImageLayout(
        this->depthImage, depthFormat, VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, 1);
}

uint32_t
LowLevelRenderer::findMemoryType(const uint32_t typeFilter,
                                 const VkMemoryPropertyFlags& properties) {
    // query available types of memory
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(this->physicalDevice, &memProperties);

    // find index of suitable memory type
    for (uint32_t i = 0; i < memProperties.memoryTypeCount; ++i) {
        if (typeFilter & (1 << i) &&
            (memProperties.memoryTypes[i].propertyFlags & properties) ==
                properties) {
            return i;
        }
    }

    throw std::runtime_error("failed to find suitable memory type!");
}

void LowLevelRenderer::createBuffer(
    const VkDeviceSize& size, const VkBufferUsageFlags& usage,
    const VkSharingMode& sharingMode,
    const std::vector<uint32_t> queueFamilyIndices,
    const VkMemoryPropertyFlags& properties, VkBuffer& buffer,
    VkDeviceMemory& bufferMemory) {
    /* -- Create Buffer Object -- */

    VkBufferCreateInfo bufferInfo = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,

        .size = size,
        // can specify multiple usages w/ bitwise OR
        .usage = usage,
        .sharingMode = sharingMode,

        .queueFamilyIndexCount =
            static_cast<uint32_t>(queueFamilyIndices.size()),
        .pQueueFamilyIndices = queueFamilyIndices.data(),
    };

    if (vkCreateBuffer(this->logicalDevice, &bufferInfo, nullptr, &buffer) !=
        VK_SUCCESS) {
        throw std::runtime_error("failed to create vertex buffer!");
    }

    /* -- Allocate GPU Memory -- */

    // query buffer memory requirements
    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(this->logicalDevice, buffer,
                                  &memRequirements);

    VkMemoryAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = memRequirements.size,
        .memoryTypeIndex =
            this->findMemoryType(memRequirements.memoryTypeBits, properties),
    };

    if (vkAllocateMemory(this->logicalDevice, &allocInfo, nullptr,
                         &bufferMemory) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate vertex buffer memory!");
    }

    /* -- Bind Memory to Buffer -- */

    // buffer bound at offset 0 in allocated memory
    vkBindBufferMemory(this->logicalDevice, buffer, bufferMemory, 0);
}

VkCommandBuffer
LowLevelRenderer::beginSingleTimeCommands(const VkCommandPool& commandPool) {
    /* -- Allocate Temporary Command Buffer -- */

    VkCommandBufferAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = commandPool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };

    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(this->logicalDevice, &allocInfo, &commandBuffer);

    /* -- Begin Recording -- */

    VkCommandBufferBeginInfo beginInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,

        // only going to use this command buffer once
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };

    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    return commandBuffer;
}

void LowLevelRenderer::endSingleTimeCommands(
    const VkCommandBuffer& commandBuffer, const VkCommandPool& commandPool,
    const VkQueue& commandQueue) {
    vkEndCommandBuffer(commandBuffer);

    /* -- Execute the Command Buffer -- */

    VkSubmitInfo submitInfo = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &commandBuffer,
    };

    vkQueueSubmit(commandQueue, 1, &submitInfo, VK_NULL_HANDLE);
    vkQueueWaitIdle(commandQueue);

    vkFreeCommandBuffers(this->logicalDevice, commandPool, 1, &commandBuffer);
}

void LowLevelRenderer::copyBuffer(const VkBuffer& srcBuffer,
                                  const VkBuffer& dstBuffer,
                                  const VkDeviceSize& size) {
    auto commandBuffer =
        this->beginSingleTimeCommands(this->transferCommandPool);

    VkBufferCopy copyRegion = {
        .srcOffset = 0, // optional
        .dstOffset = 0, // optional
        .size = size,
    };

    vkCmdCopyBuffer(commandBuffer, srcBuffer, dstBuffer, 1, &copyRegion);

    this->endSingleTimeCommands(commandBuffer, this->transferCommandPool,
                                this->transferQueue);
}

void LowLevelRenderer::copyBufferToImage(const VkBuffer& buffer,
                                         const VkImage& image,
                                         const uint32_t width,
                                         const uint32_t height) {
    auto commandBuffer =
        this->beginSingleTimeCommands(this->transferCommandPool);

    // defines which part of the buffer is copied to which part of the image
    VkBufferImageCopy region = {
        .bufferOffset = 0,

        // for tightly packed pixels, specify 0 for both
        .bufferRowLength = 0,
        .bufferImageHeight = 0,

        // to which part of the image will pixels be copied
        .imageSubresource =
            {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel = 0,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
        .imageOffset = {0, 0, 0},
        .imageExtent = {width, height, 1},
    };

    vkCmdCopyBufferToImage(commandBuffer, buffer, image,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

    this->endSingleTimeCommands(commandBuffer, this->transferCommandPool,
                                this->transferQueue);
}

void LowLevelRenderer::loadModel(void) {
    /* -- Load Data From File -- */

    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warn, err;

    // this function automatically triangulates all faces
    if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err,
                          MODEL_OBJ_FILE.c_str())) {
        throw std::runtime_error(warn + err);
    }

    /* -- Combine All Faces Into a Single Model -- */

    // this->vertices.reserve(shapes.size() * 3);
    this->indices.reserve(shapes.size() * 3);

    // use hash map to optimize vertex/index buffer
    std::unordered_map<Vertex, uint32_t> uniqueVertices;

    for (const auto& shape : shapes) {
        for (const auto& index : shape.mesh.indices) {
            Vertex vtx = {
                .pos =
                    {
                        // vertex array given as flat array, multiply index by 3
                        attrib.vertices.at(3 * index.vertex_index + 0),
                        attrib.vertices.at(3 * index.vertex_index + 1),
                        attrib.vertices.at(3 * index.vertex_index + 2),
                    },
                .color = {1.f, 1.f, 1.f},
                .texCoord =
                    {
                        attrib.texcoords.at(2 * index.texcoord_index + 0),
                        // OBJ assumes 0 is bottom of image, Vulkan assumes
                        // opposite; flip vertical component
                        1.f - attrib.texcoords.at(2 * index.texcoord_index + 1),
                    },
            };

            // only store unique vertices
            if (!uniqueVertices.contains(vtx)) {
                uniqueVertices[vtx] = static_cast<uint32_t>(vertices.size());
                vertices.push_back(vtx);
            }

            this->indices.push_back(uniqueVertices.at(vtx));
        }
    }
}

void LowLevelRenderer::createVertexBuffer(void) {
    VkDeviceSize bufferSize = sizeof(vertices.at(0)) * vertices.size();

    /* -- Use Host-Visible Buffer for Staging -- */

    const auto queueFamilyIndices =
        this->findQueueFamilies(this->physicalDevice);

    VkBuffer stagingBuffer;
    VkDeviceMemory stagingBufferMemory;
    this->createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                       VK_SHARING_MODE_EXCLUSIVE,
                       {queueFamilyIndices.transferFamily.value()},
                       // w/o coherent memory, would need to flush after write
                       VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                           VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                       stagingBuffer, stagingBufferMemory);

    /* -- Map and Fill Staging Buffer Memory -- */

    void* data;
    vkMapMemory(this->logicalDevice, stagingBufferMemory, 0, bufferSize, 0,
                &data);
    memcpy(data, vertices.data(), static_cast<std::size_t>(bufferSize));
    vkUnmapMemory(this->logicalDevice, stagingBufferMemory);

    /* -- Use Device-Local Buffer for Vertices -- */

    this->createBuffer(bufferSize,
                       VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                           VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                       VK_SHARING_MODE_CONCURRENT,
                       {queueFamilyIndices.transferFamily.value(),
                        queueFamilyIndices.graphicsComputeFamily.value()},
                       VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, this->vertexBuffer,
                       this->vertexBufferMemory);

    copyBuffer(stagingBuffer, this->vertexBuffer, bufferSize);

    /* -- Clean Up Staging Buffer -- */

    vkDestroyBuffer(this->logicalDevice, stagingBuffer, nullptr);
    vkFreeMemory(this->logicalDevice, stagingBufferMemory, nullptr);
}

void LowLevelRenderer::createIndexBuffer(void) {
    VkDeviceSize bufferSize = sizeof(indices.at(0)) * indices.size();

    /* -- Use Host-Visible Buffer for Staging -- */

    const auto queueFamilyIndices =
        this->findQueueFamilies(this->physicalDevice);

    VkBuffer stagingBuffer;
    VkDeviceMemory stagingBufferMemory;
    this->createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                       VK_SHARING_MODE_EXCLUSIVE,
                       {queueFamilyIndices.transferFamily.value()},
                       // w/o coherent memory, would need to flush after write
                       VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                           VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                       stagingBuffer, stagingBufferMemory);

    /* -- Map and Fill Staging Buffer Memory -- */

    void* data;
    vkMapMemory(this->logicalDevice, stagingBufferMemory, 0, bufferSize, 0,
                &data);
    memcpy(data, indices.data(), static_cast<std::size_t>(bufferSize));
    vkUnmapMemory(this->logicalDevice, stagingBufferMemory);

    /* -- Use Device-Local Buffer for Vertices -- */

    this->createBuffer(bufferSize,
                       VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                           VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                       VK_SHARING_MODE_CONCURRENT,
                       {queueFamilyIndices.transferFamily.value(),
                        queueFamilyIndices.graphicsComputeFamily.value()},
                       VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, this->indexBuffer,
                       this->indexBufferMemory);

    copyBuffer(stagingBuffer, this->indexBuffer, bufferSize);

    /* -- Clean Up Staging Buffer -- */

    vkDestroyBuffer(this->logicalDevice, stagingBuffer, nullptr);
    vkFreeMemory(this->logicalDevice, stagingBufferMemory, nullptr);
}

void LowLevelRenderer::createShaderStorageBuffers(void) {
    // allocate space for handles
    this->shaderStorageBuffers.resize(MAX_FRAMES_IN_FLIGHT);
    this->shaderStorageBuffersMemory.resize(MAX_FRAMES_IN_FLIGHT);

    /* -- Initialize Particles -- */

    // initial particle positions on a circle
    std::vector<Particle> particles(PARTICLE_COUNT);
    for (auto& particle : particles) {
        float r = .25f * std::sqrt(rng::Random()),
              theta = rng::Random() * 2.f * M_PIf;
        float x = r * std::cos(theta) * HEIGHT / WIDTH, y = r * std::sin(theta);

        particle.position = glm::vec2(x, y);
        particle.velocity = glm::normalize(glm::vec2(x, y)) * 2.5e-4f;
        particle.color =
            glm::vec4(rng::Random(), rng::Random(), rng::Random(), 1.f);
    }

    /* -- Transfer to Host-Visible Staging Buffer -- */

    const VkDeviceSize bufferSize = sizeof(Particle) * PARTICLE_COUNT;

    const auto queueFamilyIndices =
        this->findQueueFamilies(this->physicalDevice);

    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VkDeviceMemory stagingBufferMemory = VK_NULL_HANDLE;
    this->createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                       VK_SHARING_MODE_EXCLUSIVE,
                       {queueFamilyIndices.transferFamily.value()},
                       VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                           VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                       stagingBuffer, stagingBufferMemory);

    // map buffer, copy particles to GPU
    void* data = nullptr;
    vkMapMemory(this->logicalDevice, stagingBufferMemory, 0, bufferSize, 0,
                &data);
    memcpy(data, particles.data(), static_cast<std::size_t>(bufferSize));
    vkUnmapMemory(this->logicalDevice, stagingBufferMemory);

    /* -- Create Per-Frame SSBOs, Transfer From Staging Buffer -- */

    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        // create device-local buffer that will be used as both a vertex buffer
        // and SSBO
        this->createBuffer(bufferSize,
                           VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                               VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                               VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                           VK_SHARING_MODE_CONCURRENT,
                           {queueFamilyIndices.transferFamily.value(),
                            queueFamilyIndices.graphicsComputeFamily.value()},
                           VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                           this->shaderStorageBuffers.at(i),
                           this->shaderStorageBuffersMemory.at(i));

        // copy data from staging buffer (host) to shader storage buffer (GPU)
        this->copyBuffer(stagingBuffer, this->shaderStorageBuffers.at(i),
                         bufferSize);
    }

    /* -- Clean Up Staging Buffer -- */

    vkDestroyBuffer(this->logicalDevice, stagingBuffer, nullptr);
    vkFreeMemory(this->logicalDevice, stagingBufferMemory, nullptr);
}

void LowLevelRenderer::createUniformBuffers(void) {
    VkDeviceSize bufferSize = sizeof(UniformBufferObject);

    // one buffer per frame in flight
    this->uniformBuffers.resize(MAX_FRAMES_IN_FLIGHT);
    this->uniformBuffersMemory.resize(MAX_FRAMES_IN_FLIGHT);
    this->uniformBuffersMapped.resize(MAX_FRAMES_IN_FLIGHT);

    const auto queueFamilyIndices =
        this->findQueueFamilies(this->physicalDevice);

    // create, map buffer memory
    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        this->createBuffer(bufferSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                           VK_SHARING_MODE_EXCLUSIVE,
                           {queueFamilyIndices.graphicsComputeFamily.value()},
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                           this->uniformBuffers.at(i),
                           this->uniformBuffersMemory.at(i));

        // buffers use persistent mapping (stay mapped for program lifetime)
        vkMapMemory(this->logicalDevice, this->uniformBuffersMemory.at(i), 0,
                    bufferSize, 0, &this->uniformBuffersMapped.at(i));
    }
}

void LowLevelRenderer::createDescriptorPool(void) {
    // which descriptor types will sets have, and how many of them?
    std::array<VkDescriptorPoolSize, 2> poolSizes = {
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = MAX_FRAMES_IN_FLIGHT,
        },
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = MAX_FRAMES_IN_FLIGHT * 2,
        },
        // VkDescriptorPoolSize{
        //     .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        //     .descriptorCount = MAX_FRAMES_IN_FLIGHT,
        // },
    };

    VkDescriptorPoolCreateInfo poolInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,

        // max number of descriptor sets that may be allocated
        .maxSets = MAX_FRAMES_IN_FLIGHT,

        // max number of individual descriptors available
        .poolSizeCount = static_cast<uint32_t>(poolSizes.size()),
        .pPoolSizes = poolSizes.data(),
    };

    if (vkCreateDescriptorPool(this->logicalDevice, &poolInfo, nullptr,
                               &this->descriptorPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create descriptor pool!");
    }
}

void LowLevelRenderer::createDescriptorSets(void) {
    /* -- Define, Allocate Descriptor Sets -- */

    // will need one descriptor set per frame in flight
    std::vector<VkDescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT,
                                               this->descriptorSetLayout);

    VkDescriptorSetAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,

        .descriptorPool = this->descriptorPool,
        .descriptorSetCount = MAX_FRAMES_IN_FLIGHT,
        .pSetLayouts = layouts.data(),
    };

    // allocate, store handles
    this->descriptorSets.resize(MAX_FRAMES_IN_FLIGHT);
    if (vkAllocateDescriptorSets(this->logicalDevice, &allocInfo,
                                 this->descriptorSets.data()) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate descriptor sets!");
    }

    /* -- Configure Descriptors -- */

    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        // specifies buffer and region w/in it that contains descriptor data
        VkDescriptorBufferInfo bufferInfo = {
            .buffer = this->uniformBuffers.at(i),
            .offset = 0,
            .range = sizeof(UniformBufferObject),
            // since we're overwriting the whole buffer, could do this
            //.range = VK_WHOLE_SIZE,
        };

        // create combined image sampler by binding a sampler to an actual image
        // view
        VkDescriptorImageInfo imageInfo = {
            .sampler = this->textureSampler,
            .imageView = this->textureImageView,
            .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        };

        // specifies configurations for descriptors
        std::array<VkWriteDescriptorSet, 2> descriptorWrites = {
            VkWriteDescriptorSet{
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,

                .dstSet = this->descriptorSets.at(i),
                .dstBinding = 0,

                // remember, descriptors can be arrays
                .dstArrayElement = 0,

                // possible to update multiple descriptors at once in an array
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,

                // only use one of the three, based on descriptorType
                .pImageInfo = nullptr, // optional
                .pBufferInfo = &bufferInfo,
                .pTexelBufferView = nullptr, // optional
            },
            VkWriteDescriptorSet{
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,

                .dstSet = this->descriptorSets.at(i),
                .dstBinding = 1,

                .dstArrayElement = 0,

                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,

                .pImageInfo = &imageInfo,
                .pBufferInfo = nullptr,
                .pTexelBufferView = nullptr,
            },
        };

        // configure the descriptor
        vkUpdateDescriptorSets(this->logicalDevice,
                               static_cast<uint32_t>(descriptorWrites.size()),
                               descriptorWrites.data(), 0, nullptr);
    }
}

void LowLevelRenderer::createComputeDescriptorSets(void) {
    /* -- Define, Allocate Descriptor Sets -- */

    // will need one descriptor set per frame in flight
    std::vector<VkDescriptorSetLayout> layouts(
        MAX_FRAMES_IN_FLIGHT, this->computeDescriptorSetLayout);

    VkDescriptorSetAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,

        .descriptorPool = this->descriptorPool,
        .descriptorSetCount = MAX_FRAMES_IN_FLIGHT,
        .pSetLayouts = layouts.data(),
    };

    // allocate, store handles
    this->computeDescriptorSets.resize(MAX_FRAMES_IN_FLIGHT);
    if (vkAllocateDescriptorSets(this->logicalDevice, &allocInfo,
                                 this->computeDescriptorSets.data()) !=
        VK_SUCCESS) {
        throw std::runtime_error("failed to allocate compute descriptor sets!");
    }

    /* -- Configure Descriptors -- */

    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        // specifies buffer and region w/in it that contains descriptor data
        VkDescriptorBufferInfo bufferInfo = {
            .buffer = this->uniformBuffers.at(i),
            .offset = 0,
            .range = sizeof(UniformBufferObject),
        };

        VkDescriptorBufferInfo storageBufferLastFrameInfo = {
            // wrap around to ssbo from last frame
            .buffer = this->shaderStorageBuffers.at(
                i > 0 ? i - 1 : MAX_FRAMES_IN_FLIGHT - 1),
            .offset = 0,
            .range = sizeof(Particle) * PARTICLE_COUNT,
        };

        VkDescriptorBufferInfo storageBufferCurrentFrameInfo = {
            .buffer = this->shaderStorageBuffers.at(i),
            .offset = 0,
            .range = sizeof(Particle) * PARTICLE_COUNT,
        };

        // specifies configurations for descriptors
        std::array<VkWriteDescriptorSet, 3> descriptorWrites = {
            VkWriteDescriptorSet{
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,

                .dstSet = this->computeDescriptorSets.at(i),
                .dstBinding = 0,

                .dstArrayElement = 0,

                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,

                .pImageInfo = nullptr,
                .pBufferInfo = &bufferInfo,
                .pTexelBufferView = nullptr,
            },
            VkWriteDescriptorSet{
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,

                .dstSet = this->computeDescriptorSets.at(i),
                .dstBinding = 1,

                .dstArrayElement = 0,

                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,

                .pImageInfo = nullptr,
                .pBufferInfo = &storageBufferLastFrameInfo,
                .pTexelBufferView = nullptr,
            },
            VkWriteDescriptorSet{
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,

                .dstSet = this->computeDescriptorSets.at(i),
                .dstBinding = 2,

                .dstArrayElement = 0,

                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,

                .pImageInfo = nullptr,
                .pBufferInfo = &storageBufferCurrentFrameInfo,
                .pTexelBufferView = nullptr,
            },
        };

        // configure the descriptor
        vkUpdateDescriptorSets(this->logicalDevice,
                               static_cast<uint32_t>(descriptorWrites.size()),
                               descriptorWrites.data(), 0, nullptr);
    }
}

void LowLevelRenderer::createCommandBuffers(void) {
    this->commandBuffers.resize(MAX_FRAMES_IN_FLIGHT);

    VkCommandBufferAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,

        .commandPool = this->graphicsCommandPool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount =
            static_cast<uint32_t>(this->commandBuffers.size()),
    };

    if (vkAllocateCommandBuffers(this->logicalDevice, &allocInfo,
                                 this->commandBuffers.data()) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate command buffer!");
    }
}

void LowLevelRenderer::createComputeCommandBuffers(void) {
    this->computeCommandBuffers.resize(MAX_FRAMES_IN_FLIGHT);

    VkCommandBufferAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,

        .commandPool = this->graphicsCommandPool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount =
            static_cast<uint32_t>(this->computeCommandBuffers.size()),
    };

    if (vkAllocateCommandBuffers(this->logicalDevice, &allocInfo,
                                 this->computeCommandBuffers.data()) !=
        VK_SUCCESS) {
        throw std::runtime_error("failed to allocate compute command buffers!");
    }
}

void LowLevelRenderer::recordCommandBuffer(const VkCommandBuffer& commandBuffer,
                                           const uint32_t imageIndex) {
    /* -- Begin Recording -- */

    VkCommandBufferBeginInfo beginInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,

        // can control when the command buffer can be re-recorded/re-submitted
        .flags = 0, // optional

        // which state to inherit from calling primary command buffer
        // (only relevant for secondary command buffers)
        .pInheritanceInfo = nullptr, // optional
    };

    // put the command buffer in the recording state
    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("failed to begin recording command buffer!");
    }

    /* -- Start Render Pass -- */

    std::array<VkClearValue, 1> clearValues = {
        VkClearValue{
            // black clear for color atachment
            .color = {{0.f, 0.f, 0.f, 1.f}},
        },
        // VkClearValue{
        //    // furthest possible depth (at far view plane) clear depth
        //    // attachment
        //    .depthStencil = {1.f, 0},
        //},
    };

    VkRenderPassBeginInfo renderPassInfo = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,

        // render pass and attachments to bind
        .renderPass = this->renderPass,
        .framebuffer = this->swapChainFramebuffers.at(imageIndex),

        // define render area (where shader loads/stores will take place)
        // pixels outside this region will have undefined values
        .renderArea =
            {
                .offset = {0, 0},
                .extent = this->swapChainExtent,
            },

        // clear vals used for VK_ATTACHMENT_LOAD_OP_CLEAR
        .clearValueCount = static_cast<uint32_t>(clearValues.size()),
        .pClearValues = clearValues.data(),
    };

    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo,
                         VK_SUBPASS_CONTENTS_INLINE);

    /* -- Begin Drawing -- */

    // bind the graphics pipeline
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                      this->graphicsPipeline);

    // we're using dynamic state for viewport and scissor, so those need to be
    // setup now at draw time

    // describes the region of the framebuffer output will be rendered to
    VkViewport viewport = {
        // viewport is usually just the entire framebuffer
        .x = 0.f,
        .y = 0.f,
        .width = static_cast<float>(this->swapChainExtent.width),
        .height = static_cast<float>(this->swapChainExtent.height),

        .minDepth = 0.f,
        .maxDepth = 1.f,
    };
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

    VkRect2D scissor = {
        .offset = {0, 0},
        .extent = this->swapChainExtent,
    };
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

    // bind vertex, index buffers
    VkBuffer vertexBuffers[] = {
        /*this->vertexBuffer,*/ this->shaderStorageBuffers.at(currentFrame),
    };
    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(commandBuffer, 0, 1, vertexBuffers, offsets);

    // vkCmdBindIndexBuffer(commandBuffer, indexBuffer, 0,
    // VK_INDEX_TYPE_UINT32);

    // bind descriptor set to descriptor in shader
    // vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
    //                        this->pipelineLayout, 0, 1,
    //                        &this->descriptorSets.at(currentFrame), 0,
    //                        nullptr);

    // issue the draw command
    // params: vertexCount, instanceCount, firstVertex, firstInstance
    vkCmdDraw(commandBuffer, PARTICLE_COUNT, 1, 0, 0);
    // params: indexCount, instanceCount, firstIndex, vertexOffset,
    // firstInstance
    // vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(indices.size()), 1,
    // 0, 0, 0);

    /* -- End Render Pass -- */

    vkCmdEndRenderPass(commandBuffer);

    /* -- End Recording -- */

    // draw commands don't return anything, have to check for errors at end
    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to record command buffers!");
    }
}

void LowLevelRenderer::recordComputeCommandBuffer(
    const VkCommandBuffer& commandBuffer) {
    /* -- Begin Recording -- */

    VkCommandBufferBeginInfo beginInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .pNext = NULL,
        .flags = 0,
        .pInheritanceInfo = NULL,
    };

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error(
            "failed to begin recording compute command buffer!");
    }

    /* -- Bind Pipeline and Descriptor Set, Record Dispatch -- */

    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE,
                      this->computePipeline);
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE,
                            this->computePipelineLayout, 0, 1,
                            &this->computeDescriptorSets.at(currentFrame), 0,
                            NULL);

    // each work group has 256 invocations, only in X-dimension
    vkCmdDispatch(commandBuffer, PARTICLE_COUNT / 256, 1, 1);

    /* -- Stop Recording -- */

    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to record compute command buffer!");
    }
}

void LowLevelRenderer::createSyncObjects(void) {
    this->imageAvailableSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
    this->renderFinishedSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
    this->computeFinishedSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
    this->inFlightFences.resize(MAX_FRAMES_IN_FLIGHT);
    this->computeInFlightFences.resize(MAX_FRAMES_IN_FLIGHT);

    VkSemaphoreCreateInfo semaphoreInfo = {
        // current version of the API only uses the sType field
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
    };

    VkFenceCreateInfo fenceInfo = {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,

        // start in signaled state so that the first frame doesn't wait
        // indefinitely
        .flags = VK_FENCE_CREATE_SIGNALED_BIT,
    };

    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        // create graphics sync objects
        if (vkCreateSemaphore(this->logicalDevice, &semaphoreInfo, nullptr,
                              &this->imageAvailableSemaphores.at(i)) !=
                VK_SUCCESS ||
            vkCreateSemaphore(this->logicalDevice, &semaphoreInfo, nullptr,
                              &this->renderFinishedSemaphores.at(i)) !=
                VK_SUCCESS ||
            vkCreateFence(this->logicalDevice, &fenceInfo, nullptr,
                          &this->inFlightFences.at(i)) != VK_SUCCESS) {
            throw std::runtime_error("failed to create graphics "
                                     "synchronization objects for a frame!");
        }

        // create compute sync objects
        if (vkCreateSemaphore(this->logicalDevice, &semaphoreInfo, NULL,
                              &this->computeFinishedSemaphores.at(i)) !=
                VK_SUCCESS ||
            vkCreateFence(this->logicalDevice, &fenceInfo, NULL,
                          &this->computeInFlightFences.at(i)) != VK_SUCCESS) {
            throw std::runtime_error("failed to create compute synchronization "
                                     "objects for a frame!");
        }
    }
}

void LowLevelRenderer::updateUniformBuffer(const uint32_t currentImage) {
    //    // calculate time in seconds since rendering has started
    //    static auto startTime = std::chrono::high_resolution_clock::now();
    //
    //    auto currentTime = std::chrono::high_resolution_clock::now();
    //    const float time =
    //        std::chrono::duration<float,
    //        std::chrono::seconds::period>(currentTime -
    //                                                                   startTime)
    //            .count();
    //
    UniformBufferObject ubo = {
        .deltaTime = this->lastFrameTime * 2.f,
        //        // rotate about the z-axis at 90 degrees per second
        //        .model = glm::rotate(glm::mat4(1.f), time *
        //        glm::radians(90.f),
        //                             glm::vec3(0.f, 0.f, 1.f)),
        //
        //        // camera above, looking down at 45 degree angle
        //        .view = glm::lookAt(glm::vec3(2.f), glm::vec3(0.f),
        //                            glm::vec3(0.f, 0.f, 1.f)),
        //
        //        // 45 degree vFOV
        //        .proj = glm::perspective(glm::radians(45.f),
        //                                 this->swapChainExtent.width /
        //                                     static_cast<float>(swapChainExtent.height),
        //                                 0.1f, 10.f),
    };
    //
    //    // compensate for flipped y-coordinate from OpenGL -> Vulkan
    //    ubo.proj[1][1] *= -1;
    //
    memcpy(this->uniformBuffersMapped.at(currentImage), &ubo, sizeof(ubo));
}

void LowLevelRenderer::drawFrame(void) {
    /* == Compute Submission == */

    // wait for compute command buffer of current frame to finish execution
    // before compute submission
    vkWaitForFences(this->logicalDevice, 1,
                    &this->computeInFlightFences.at(currentFrame), VK_TRUE,
                    UINT64_MAX);

    // update uniform buffer object(s)
    this->updateUniformBuffer(currentFrame);

    vkResetFences(this->logicalDevice, 1,
                  &this->computeInFlightFences.at(currentFrame));

    vkResetCommandBuffer(this->computeCommandBuffers.at(currentFrame), 0);
    this->recordComputeCommandBuffer(
        this->computeCommandBuffers.at(currentFrame));

    // submit commands
    const VkSubmitInfo computeSubmitInfo = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,

        .waitSemaphoreCount = 0,

        // which command buffers to submit for execution
        .commandBufferCount = 1,
        .pCommandBuffers = &this->computeCommandBuffers.at(currentFrame),

        // which semaphores to signal once command buffers finish execution
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = &this->computeFinishedSemaphores.at(currentFrame),
    };

    if (vkQueueSubmit(this->computeQueue, 1, &computeSubmitInfo,
                      this->computeInFlightFences.at(currentFrame)) !=
        VK_SUCCESS) {
        throw std::runtime_error("failed to submit compute command buffer!");
    }

    /* == Graphics Submission == */

    /* -- Wait until previous frame has finished -- */

    // fourth param: wait for *all* fences in array (VK_FALSE => wait for *any*)
    // fifth param: timeout
    vkWaitForFences(this->logicalDevice, 1,
                    &this->inFlightFences.at(currentFrame), VK_TRUE,
                    UINT64_MAX);

    /* -- Acquire an image from the swap chain -- */

    uint32_t imageIndex = 0; // index into, e.g., this->swapChainImages
    VkResult res =
        vkAcquireNextImageKHR(this->logicalDevice, this->swapChain, UINT64_MAX,
                              this->imageAvailableSemaphores.at(currentFrame),
                              VK_NULL_HANDLE, &imageIndex);

    // check if swap chain still compatible with surface
    if (res == VK_ERROR_OUT_OF_DATE_KHR) {
        this->recreateSwapChain();
        return; // we'll try again next frame
    } else if (res != VK_SUCCESS && res != VK_SUBOPTIMAL_KHR) {
        // suboptimal still considered a "success" result
        throw std::runtime_error("failed to acquire swap chain image!");
    }

    // only reset the fence if we are submitting work
    vkResetFences(this->logicalDevice, 1,
                  &this->inFlightFences.at(currentFrame));

    /* -- Record a command buffer which draws the scene onto that image -- */

    vkResetCommandBuffer(this->commandBuffers.at(currentFrame), 0);
    this->recordCommandBuffer(this->commandBuffers.at(currentFrame),
                              imageIndex);

    /* -- Submit the recorded command buffer -- */

    // tell Vulkan to wait to write write colors to the image until it's
    // available (preceding stages could be executed while waiting)
    //
    // we also wait on compute work to finish so that we don't start fetching
    // vertices while the compute buffer is still updating them
    //
    // Note: These arrays have a direct correspondence. We could wait at
    // multiple different stages on different semaphores.
    const std::array<VkSemaphore, 2> waitSemaphores = {
        this->computeFinishedSemaphores.at(currentFrame),
        this->imageAvailableSemaphores.at(currentFrame),
    };
    const std::array<VkPipelineStageFlags, 2> waitStages = {
        VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,
        /* note that we could also use VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT */
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
    };

    const std::array<VkSemaphore, 1> signalSemaphores = {
        this->renderFinishedSemaphores.at(currentFrame),
    };

    const VkSubmitInfo graphicsSubmitInfo = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,

        // specify which semaphores to wait on before execution begins and in
        // which stage(s) of the pipeline to wait
        .waitSemaphoreCount = static_cast<uint32_t>(waitSemaphores.size()),
        .pWaitSemaphores = waitSemaphores.data(),
        .pWaitDstStageMask = waitStages.data(),

        // which command buffers to submit for execution
        .commandBufferCount = 1,
        .pCommandBuffers = &this->commandBuffers.at(currentFrame),

        // which semaphores to signal once command buffers finish execution
        .signalSemaphoreCount = static_cast<uint32_t>(signalSemaphores.size()),
        .pSignalSemaphores = signalSemaphores.data(),
    };

    // fence will be signaled when the command buffers finish execution (i.e.,
    // when it's safe to re-use the buffers)
    if (vkQueueSubmit(this->graphicsQueue, 1, &graphicsSubmitInfo,
                      this->inFlightFences.at(currentFrame)) != VK_SUCCESS) {
        throw std::runtime_error("failed to submit draw command buffer!");
    }

    /* -- Present the swap chain image -- */

    VkSwapchainKHR swapChains[] = {this->swapChain};

    VkPresentInfoKHR presentInfo = {
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,

        // wait for command buffers to finish executing
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = signalSemaphores.data(),

        // swap chains to present to, indices of image(s)
        .swapchainCount = 1,
        .pSwapchains = swapChains,
        .pImageIndices = &imageIndex,

        // not necessary when using a single swap chain, ofc
        .pResults = nullptr, // optional
    };

    // ~finally~ submit request to present an image to the swap chain
    res = vkQueuePresentKHR(this->presentQueue, &presentInfo);

    // recreate even on suboptimal, so we don't waste the next frame
    if (res == VK_ERROR_OUT_OF_DATE_KHR || res == VK_SUBOPTIMAL_KHR ||
        this->framebufferResized) {
        this->framebufferResized = false;
        this->recreateSwapChain();
    } else if (res != VK_SUCCESS) {
        throw std::runtime_error("failed to present swap chain image!");
    }

    // advance to the next frame
    ++currentFrame %= MAX_FRAMES_IN_FLIGHT;
}
