#include "HelloTriangleApplication.hpp"

#include <iostream> // for cerr
#include <vector>

static constexpr uint32_t WIDTH = 800, HEIGHT = 600;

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

void HelloTriangleApplication::createInstance(void) {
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
  if (!extensionRequirementsMet(glfwExtensionCount, glfwExtensions)) {
    throw std::runtime_error("GLFW extension requirements not met!");
  }

  /* this one is ~not~ optional
   * choose global extensions and validation layers */
  VkInstanceCreateInfo createInfo{
      .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo = &appInfo,

      // global validation layers to enable
      .enabledLayerCount = 0,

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

void HelloTriangleApplication::initVulkan(void) { this->createInstance(); }

void HelloTriangleApplication::mainLoop(void) {
  // keep the window open, until it shouldn't be
  while (!glfwWindowShouldClose(this->window)) {
    glfwPollEvents();
  }
}

void HelloTriangleApplication::cleanup(void) {
  // instance only gets destroyed right before exit
  vkDestroyInstance(this->instance, nullptr);

  glfwDestroyWindow(this->window); // destroy internal resources
  glfwTerminate();
}

bool HelloTriangleApplication::extensionRequirementsMet(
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

  std::cout << "Available extensions:\n";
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
