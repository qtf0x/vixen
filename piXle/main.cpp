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

private:
  GLFWwindow *window; // the actual window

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
   * Call initializers for Vulkan objects.
   */
  void initVulkan() {}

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
   * Deallocate any resources used.
   */
  void cleanup() {
    glfwDestroyWindow(this->window); // destroy internal resources
    this->window = nullptr;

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
