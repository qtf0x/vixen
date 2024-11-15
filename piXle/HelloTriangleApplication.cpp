#include "HelloTriangleApplication.hpp"

#include <iomanip>
#include <iostream> // for cerr
#include <set>
#include <string>
#include <vector>

static constexpr uint32_t WIDTH = 800, HEIGHT = 600;

static const std::vector<const char *> validationLayers = {
    "VK_LAYER_KHRONOS_validation",
};

#ifdef NDEBUG
#define ENABLE_VALIDATION_LAYERS 0
#else
#define ENABLE_VALIDATION_LAYERS 1
#endif

void HelloTriangleApplication::run(void) {
  this->initWindow();
  this->initVulkan();
  this->mainLoop();
  this->cleanup();
}

void HelloTriangleApplication::initWindow(void) {
  glfwInit(); // initializes the library (big suprise)

  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API); // don't create OpenGL context
  glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);   // disable window resize

  this->window =
      glfwCreateWindow(WIDTH, HEIGHT, "Hello, triangle!", nullptr, nullptr);
}

void HelloTriangleApplication::initVulkan(void) {
  this->createInstance();
  this->createSurface();
  this->pickPhysicalDevice();
  this->createLogicalDevice();
}

void HelloTriangleApplication::mainLoop(void) {
  // keep the window open, until it shouldn't be
  while (!glfwWindowShouldClose(this->window)) {
    glfwPollEvents();
  }
}

void HelloTriangleApplication::cleanup(void) {
  // logical device doesn't interact directly with instance; need to destroy it
  // separately
  // note: queues are implicitly destroyed with device
  vkDestroyDevice(this->logicalDevice, nullptr);

  // doesn't matter which platform, all use the same surface destroy
  vkDestroySurfaceKHR(this->instance, this->surface, nullptr);

  // instance only gets destroyed right before exit
  // note: physicalDevice implicitly destroyed with instance
  vkDestroyInstance(this->instance, nullptr);

  glfwDestroyWindow(this->window); // destroy internal resources
  glfwTerminate();
}

void HelloTriangleApplication::createInstance(void) {
#if ENABLE_VALIDATION_LAYERS
  if (!this->checkValidationLayerSupport()) {
    throw std::runtime_error("validation layers requested, but not available!");
  }
#endif

  /* this is all technically optional, but providing this info could allow the
   * driver to do some optimizations */
  VkApplicationInfo appInfo{
      .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
      .pApplicationName = "Hello Triangle",
      .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
      .pEngineName = "No Engine",
      .engineVersion = VK_MAKE_VERSION(1, 0, 0),
      .apiVersion = VK_API_VERSION_1_0,
  };

  // need to ask GLFW which extensions in wants
  uint32_t glfwExtensionCount = 0;
  const char **glfwExtensions =
      glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

  // check if the driver can support the extensions GLFW wants
  if (!this->checkExtensionSupport(glfwExtensionCount, glfwExtensions)) {
    throw std::runtime_error("GLFW extension requirements not met!");
  }

  /* this one is ~not~ optional
   * choose global extensions and validation layers */
  VkInstanceCreateInfo createInfo{
      .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo = &appInfo,

  // global validation layers to enable
#if ENABLE_VALIDATION_LAYERS
      .enabledLayerCount = static_cast<uint32_t>(validationLayers.size()),
      .ppEnabledLayerNames = validationLayers.data(),
#else
      .enabledLayerCount = 0,
#endif

      // global extensions to enable
      .enabledExtensionCount = glfwExtensionCount,
      .ppEnabledExtensionNames = glfwExtensions,
  };

  // finally, create the instance
  const VkResult result = vkCreateInstance(
      &createInfo, /* allocater callback */ nullptr, &this->instance);

  if (result != VK_SUCCESS) {
    throw std::runtime_error("failed to create instance!");
  }
}

bool HelloTriangleApplication::checkExtensionSupport(
    const uint32_t requestedCnt, const char **const requested) {
  uint32_t availableExtensionCnt = 0;
  /* leave last parameter empty to get just the count so we can allocate a
   * buffer */
  vkEnumerateInstanceExtensionProperties(nullptr, &availableExtensionCnt,
                                         nullptr);

  // determine which extensions are available
  std::vector<VkExtensionProperties> availableExtensions(availableExtensionCnt);
  vkEnumerateInstanceExtensionProperties(nullptr, &availableExtensionCnt,
                                         availableExtensions.data());

  std::cout << "\nAvailable extensions:\n";
  for (const auto &ext : availableExtensions) {
    std::cout << '\t' << ext.extensionName << '\n';
  }

  // requested probably smaller than available
  std::cout << "\nExtensions requested by GLFW:\n";
  for (std::size_t i = 0; i < requestedCnt; ++i) {
    std::cout << '\t' << requested[i];

    bool found = false;
    for (const auto &ext : availableExtensions) {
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

bool HelloTriangleApplication::checkValidationLayerSupport(void) {
  // determine which layers are available
  uint32_t layerCnt = 0;
  vkEnumerateInstanceLayerProperties(&layerCnt, nullptr);

  std::vector<VkLayerProperties> availableLayers(layerCnt);
  vkEnumerateInstanceLayerProperties(&layerCnt, availableLayers.data());

  std::cout << "\nAvailable validation layers:\n";
  for (const auto &layer : availableLayers) {
    std::cout << '\t' << layer.layerName << '\n';
  }

  // requested probably smaller than available
  std::cout << "\nValidation layers requested:\n";
  for (const auto &layer : validationLayers) {
    std::cout << '\t' << layer;

    bool found = false;
    for (const auto &avail : availableLayers) {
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

void HelloTriangleApplication::createSurface(void) {
  // Wayland-specific code!
  VkWaylandSurfaceCreateInfoKHR createInfo = {
      .sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR,
      .display = glfwGetWaylandDisplay(),
      .surface = glfwGetWaylandWindow(this->window),
  };

  // create the actual surface object
  // note: technically this is a WSI extension function, but the standard loader
  // includes it so we don't have to explicitly load it
  if (vkCreateWaylandSurfaceKHR(this->instance, &createInfo, nullptr,
                                &this->surface) != VK_SUCCESS) {
    throw std::runtime_error("failed to create window surface!");
  }

  // Platform-agnostic code! (GLFW will do the above, but with the subtle
  // differences for the current platform
  /* if (glfwCreateWindowSurface(this->instance, this->window, nullptr,
   *                             &this->surface) != VK_SUCCESS) {
   *   throw std::runtime_error("failed to create window surface!");
   * } */
}

void HelloTriangleApplication::pickPhysicalDevice(void) {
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
  for (const auto &device : devices) {
    // just choose the first one we can use
    if (this->physicalDevice == VK_NULL_HANDLE and
        this->isDeviceSuitable(device)) {
      this->physicalDevice = device;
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

bool HelloTriangleApplication::isDeviceSuitable(
    const VkPhysicalDevice &device) {
  // query for basic properties
  // (e.g., name, type, supported Vulkan version)
  VkPhysicalDeviceProperties deviceProperties;
  vkGetPhysicalDeviceProperties(device, &deviceProperties);

  std::cout << '\t' << deviceProperties.deviceName << '\n';

  // query for optional features
  // (e.g., texture compression, 64-bit floats, multi-viewport rendering)
  VkPhysicalDeviceFeatures deviceFeatures;
  vkGetPhysicalDeviceFeatures(device, &deviceFeatures);

  // there are other things we can query
  // (e.g., device memory, queue families)
  const auto indices = this->findQueueFamilies(device);

  return indices.isComplete();
}

struct HelloTriangleApplication::QueueFamilyIndices
HelloTriangleApplication::findQueueFamilies(VkPhysicalDevice device) {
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
    if (queueFamilies.at(i).queueFlags & VK_QUEUE_GRAPHICS_BIT) {
      indices.graphicsFamily = i;
    }

    // check for present support
    VkBool32 presentSupport = VK_FALSE;
    vkGetPhysicalDeviceSurfaceSupportKHR(device, i, this->surface,
                                         &presentSupport);
    if (presentSupport) {
      indices.presentFamily = i;
    }

    // early exit if we've already found all the fams we need
    if (indices.isComplete()) {
      break;
    }
  }

  return indices;
}

void HelloTriangleApplication::createLogicalDevice(void) {
  // TODO: This seems kinda stupid, no? Why not store the indices struct as a
  // class memeber?
  const auto indices = this->findQueueFamilies(this->physicalDevice);

  // only need to create one queue per unique family (they could be the same)
  std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
  std::set<uint32_t> uniqueQueueFamilies = {indices.graphicsFamily.value(),
                                            indices.presentFamily.value()};

  // queue priority required even if there's only one queue
  float queuePriority = 1.0f;

  for (const auto queueFamily : uniqueQueueFamilies) {
    // create a single queue in each of the unique families
    queueCreateInfos.push_back(VkDeviceQueueCreateInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = queueFamily,
        .queueCount = 1,
        .pQueuePriorities = &queuePriority,
    });
  }

  // don't need any features right now
  VkPhysicalDeviceFeatures deviceFeatures = {};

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
      .enabledExtensionCount = 0,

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
  vkGetDeviceQueue(this->logicalDevice, indices.graphicsFamily.value(), 0,
                   &this->graphicsQueue);
  vkGetDeviceQueue(this->logicalDevice, indices.presentFamily.value(), 0,
                   &this->presentQueue);
}
