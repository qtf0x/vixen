/**
 * @author qtf0x <qtf0x@proton.me>
 * @date 11/13/2024
 *
 * Hello, triangle! in Vulkan. See [https://vulkan-tutorial.com/].
 */

// #include <vulkan/vulkan.h> // Vulkan C header (switch to newer C++ wrapper)
//                            // defines *all* functions, enums, and structs

#define GLFW_INCLUDE_VULKAN // GLFW will include vulkan.h itself
#include <GLFW/glfw3.h>

#include <iostream> // for cerr
#include <unordered_set>
#include <vector>
// #include <stdexcept>

#include <cstdint> // for uint32_t
#include <cstdlib> // for EXIT_(FAILURE|SUCCESS)

static constexpr uint32_t WIDTH = 800, HEIGHT = 600;

class HelloTriangleApplication {
public:
  void run() {
    this->initWindow();
    this->initVulkan();
    this->mainLoop();
    this->cleanup();
  }

  /**
   * Determines whether the list of requested extensions is present in the list
   * of available extensions given by the hardware.
   */
  static bool extensionRequirementsMet(const uint32_t requestedCnt,
                                       const char **const requested) {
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

private:
  GLFWwindow *window;  // the actual window
  VkInstance instance; // contains all state for app interaction with driver

private:
  /**
   * Initialize GLFW and create a window.
   */
  void initWindow() {
    glfwInit(); // initializes the library (big suprise)

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API); // don't create OpenGL context
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);   // disable window resize

    this->window =
        glfwCreateWindow(WIDTH, HEIGHT, "Hello, triangle!", nullptr, nullptr);
  }

  /**
   * Creat Vulkan instance for entire app.
   */
  void createInstance() {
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

        // global extensions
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

  /**
   * Call initializers for Vulkan objects.
   */
  void initVulkan() { this->createInstance(); }

  /**
   * Render frames until the window closes.
   */
  void mainLoop() {
    // keep the window open, until it shouldn't be
    while (!glfwWindowShouldClose(this->window)) {
      glfwPollEvents();
    }
  }

  /**
   * Deallocate any resources used, in reverse order of creation, preferablly.
   */
  void cleanup() {
    // instance only gets destroyed right before exit
    vkDestroyInstance(this->instance, nullptr);

    glfwDestroyWindow(this->window); // destroy internal resources
    glfwTerminate();
  }
};

int main(void) {
  HelloTriangleApplication app;

  try {
    app.run();
  } catch (const std::exception &e) { // any runtime error
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
