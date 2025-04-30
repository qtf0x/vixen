GUI
- ~~Embed everything in a dockspace~~
- ~~Use viewport size to control render area (both which part of attachment is rendered to and which part is
  displayed)~~
- ~~Camera pitch may be too sensitive~~
- ~~BUG: Render scale slider shrinks image on viewport canvas~~
- ~~BUG: "Infinite grid" button reveals ImGui ImageButton beneath (including tint/hover) and somehow moving the camera
  causes grid lines to shift around~~
- ~~IMPROVEMENT: Switch to a darker overall theme for ImGui (see example program)~~
- FEATURE: Window for viewing scene tree (see ImGui tree component)
- IMPROVEMENT: Selecting files should spawn native OS file selector
- FEATURE: Debug log console (don't use system console except for startup and fatal errors)
- FEATURE: Window for information on the currently selected object (location, transforms, material)
- FEATURE: Window for viewing material (could literally show each of the PBR textures, maybe which objects use it)
- REFACTOR: Each window can be its own class
- FEATURE: Camera control window (scene camera vs editor camera)

RENDERING
- ~~FEATURE: Write shader code to handle normal maps correctly~~
- IMPROVEMENT: Generate tangents when they aren't provided by the model
- FEATURE: Shadow maps
- ~~IMPROVEMENT: Need to make sure PBR material textures are being loaded using the correct colorspaces (see glTF spec)~~
- IMPROVEMENT: Ensure PBR functions comply with recommendations in the glTF spec
- BUG: Environments with bright parts (i.e., the Sun) create a white square in sharp specular highlights
- IMPROVEMENT: Put punctual lights in a buffer instead of hardcoding them
- FEATURE: Clustered deferred shading path (keep forward renderer)
- ~~FEATURE: Support MSAA in forward render path~~
- ~~FEATURE: Support sample-rate shading (can we do this in the deferred path?)~~
- ~~IMPROVEMENT: Allow adjusting/toggling MSAA and sample-rate shading in real-time~~

ENGINE
- FEATURE: Ability to save/export modified scene as new glTF file
- FEATURE: Picking (use simple ID buffer approach) for all objects in the scene, highlight shader
- FEATURE: Object manipulation widget(s) on selecting object (could have separate translation and rotation, scroll for
  scale)
- IMPROVEMENT: Compile shaders programmatically from code, on startup (use glslang library, check file timestamps using
  std::filesystem to see if need to recompile)
- IMPROVEMENT: Ability to load multiple models (just merge scene trees from different glTF files)
- REFACTOR: Remove commented/old/useless code
