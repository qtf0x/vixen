#ifndef PIXLE_HELLO_TRIANGLE_APPLICATION_HPP
#define PIXLE_HELLO_TRIANGLE_APPLICATION_HPP

#define VK_USE_PLATFORM_WAYLAND_KHR
#define GLFW_INCLUDE_VULKAN // GLFW will include vulkan.h itself
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WAYLAND
#include <GLFW/glfw3native.h>

#include <optional>

#include <cstdint> // for uint32_t
#include <cstdlib> // for EXIT_(FAILURE|SUCCESS)

class HelloTriangleApplication {
public:
  void run(void);

private:
  GLFWwindow *window = nullptr; // the actual window

  VkInstance instance =
      VK_NULL_HANDLE; // contains all state for interaction with driver
  VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
  VkDevice logicalDevice = VK_NULL_HANDLE;
  VkQueue graphicsQueue = VK_NULL_HANDLE;
  VkQueue presentQueue = VK_NULL_HANDLE;

  VkSurfaceKHR surface = VK_NULL_HANDLE;

  /**
   * Stores indices for each of the available queue families, if any.
   */
  struct QueueFamilyIndices {
    // 0 is obviously a valid queue family index, no guarantees on upper bound
    // => just use optional
    std::optional<uint32_t> graphicsFamily;
    // it's possible the familes that support drawing and presentation are
    // different
    std::optional<uint32_t> presentFamily;

    /**
     * It's likely these will be the same, but we'll treat them as if they
     * could be different.
     */
    bool isComplete(void) const {
      return this->graphicsFamily.has_value() and
             this->presentFamily.has_value();
    }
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
   * Determine if a given physical device is suitable for the operations we want
   * to perform.
   */
  bool isDeviceSuitable(const VkPhysicalDevice &device);

  /**
   * Check which queue families are supported by the device.
   */
  struct QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device);

  /**
   * Create logical device to interface with chose physical device.
   */
  void createLogicalDevice(void);
};

#endif // PIXLE_HELLO_TRIANGLE_APPLICATION_HPP
