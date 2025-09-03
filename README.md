### Vixen 🦊

A physically-based, real-time 3D rendering engine built from scratch using
Vulkan.

- Proper PBR lighting and materials pipeline
- HDR image-based lighting (generates all LUTs on the fly, using compute
  shaders, from Radiance HDR images)
- Vulkan abstraction layer API for managing host and device data structures
- Immediate-mode graphical user interface using [Dear
  ImGui](https://github.com/ocornut/imgui/)
- Supports importing scenes in the glTF 2.0 format

![Screenshot of running application window. Rendering controls are displayed to
the user along the side and bottom, and a viewport window shows the rendered
scene. In it, a sci-fi helmet with shiny metal and dull non-metal parts is
displayed, reflecting ambient and direct light from its
environment.](images/vixen.webp "Vixen rendering engine")

Importantly, I __taught myself__ Vulkan, physically-based shading, and modern
C++ using this project, and it's still very much under development 🚧.
