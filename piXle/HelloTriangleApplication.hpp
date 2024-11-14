#ifndef PIXLE_HELLO_TRIANGLE_APPLICATION_HPP
#define PIXLE_HELLO_TRIANGLE_APPLICATION_HPP

#define GLFW_INCLUDE_VULKAN // GLFW will include vulkan.h itself
#include <GLFW/glfw3.h>

#include <cstdint> // for uint32_t
#include <cstdlib> // for EXIT_(FAILURE|SUCCESS)

class HelloTriangleApplication {
public:
  void run(void);

private:
  GLFWwindow *window;  // the actual window
  VkInstance instance; // contains all state for app interaction with driver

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
   * Render frames until the window closes.
   */
  void mainLoop(void);

  /**
   * Deallocate any resources used, in reverse order of creation, preferablly.
   */
  void cleanup(void);

  /**
   * Create Vulkan instance for entire app.
   */
  void createInstance(void);

  /**
   * Determines whether the list of requested extensions is present in the list
   * of available extensions given by the hardware.
   */
  bool checkExtensionSupport(const uint32_t requestedCnt,
                             const char **const requested);

  /**
   * Determines whether the requested validation layers are supported by the
   * driver.
   */
  bool checkValidationLayerSupport(void);
};

#endif // PIXLE_HELLO_TRIANGLE_APPLICATION_HPP
