/**
 * @author qtf0x <qtf0x@proton.me>
 * @date 11/13/2024
 *
 * Hello, triangle! in Vulkan. See [https://vulkan-tutorial.com/].
 */

#include <exception>
#include <iostream> // for cerr

#include <cstdlib> // for EXIT_(FAILURE|SUCCESS)

#include "LowLevelRenderer.hpp"

int main(void) {
    LowLevelRenderer app;

    try {
        app.run();
    } catch (const std::exception& e) { // any runtime error
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
