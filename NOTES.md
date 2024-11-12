# 11/08/2024

## Timeline - Big picture

- There are about 4 1/2 weeks left of the semester, and I'll be working hard
  through that whole time
    - That said, I then have about 5 weeks of Winter break, during which I will
      be basically do nothing but work on the project
    - In that time (before the new year) I want to base engine systems up and
      running (windows, GUI, math library, memory allocators, unit testing, the
      resource manager, and for the renderer, basic model loading, lighting, and
      manipulation)
- Next semester, I'm only taking three classes, so I'll be focusing heavily on
  the project. I want that semester to be all about rendering (lighting,
  textures, materials, post process effects, particles, and lots and lots of
  shaders)
    - I should at that point have a solid foundational framework that allows me
      to quickly implement, experiment, and iterate on different algorithms and
      techniques, which in the end is the real purpose of the "game engine".

## Timeline - The next 4 weeks

Week 1 (11/11 - 11/17)
- GUI setup
- Testing framework
- Class/Object design and hierarchy

Week 2 (11/18 - 11/24)
- Math library
- Interfaces for renderer, GUI manager, resource manager modules
- Write tests for math library, resource manager

Week 3 (11/25 - 12/01)
- Work on the resource manager

Week 4 (12/02 - 12/08) FINALS WEEK
- Maybe start working on model loading

## Timeline - The rest of the year

- Finish the book

TBD


## Meeting 1

- Non-euclidean geometry?
- Ortho and perspective in same scene
- What *kind* of games do you want your engine to be capable of making?
    - Generic like Unity or more specific like Unreal?
- Read the source code for imgui, figure out how it actually works

## OpenGL Function Loading

- Just something I was curious about that I never understood when I used to
  work with OpenGL

# 11/11/2024

- I got the GitLab repo setup and ready to go:
  <https://gitlab.freedesktop.org/qtf0x/piXle>
- Also pulled both versions of Ogre and built one of them
    - The code looks like it'll be really helpful, but the older version (the
      one that I think the book is referring to) is MASSIVE, like over a
      million lines of code
    - When I built the examples, everything is also kind of janky
    - I don't think it has a GUI??? Is it really just a library you link in to
      your applciation?
    - The newer version is a much more manageable size, though, and I'll
      definitely be poking around in there
- Pulled imgui and built the examples
    - The Vulkan one seems to work right out of the box
    - Just like I thought, it provides literally nothing except the vertex
      buffers and an API to push/pull data to/from the widgets
    - You still have to wire up I/O yourself
    - I'm thinking of using GLFW, at least at first, to get something up and
      running; I can throw an abstraction layer over it so that I can go in and
      replace it with my own code after
    - In fact, I can do that with other things as well, like window creation
- Found my old notes from 441, and pulled down all the lecture slides
    - I took more notes than I had thought, they should be a good resource
    - Could also look at my old code, but that might be kind of pointless

## Planning Brainstorm

- Trying to still stick the schedule above, at least as a rough heuristic
- I need to just dump out all my thoughts here, mostly just so that they're not
  in my head anymore :)
- Will start writing code tomorrow, I swear
    - I'll read through the imgui docs and start wiring something up with GLFW
    - Also start just fucking around with Vulkan; I *need* to know how it
      works, and as soon as possible

### Pillar 0: Research

#### Other Projects

- OGRE
    - <https://ogrecave.github.io/ogre/api/latest/index.html>

#### Design

- "Game Engine Architecture"
- "Game Programming Patterns"

#### Rendering

- "Real-Time Rendering"
- "Physically-Based Rendering"

#### Math

- "Essential Mathematics for Games and Interactive Applications"

#### Concurrency

- "The Little Book of Semaphores"
- "C++ Concurrency in Action"

### Pillar 1: Development

#### Tools

- (Neo)Vim
- Git
    - <https://git-scm.com/book/en/v2>
- Kitty
- C++
    - <https://www.learncpp.com/>
- Make

#### APIs

- Vulkan
    - <https://registry.khronos.org/vulkan/specs/1.3-extensions/html/index.html>
    - <https://vulkan.lunarg.com/doc/sdk>
- Wayland
    - <https://wayland.freedesktop.org/architecture.html>
    - <https://wayland.freedesktop.org/faq.html>
    - <https://wayland.freedesktop.org/docs/html/>
- Linux input drivers

#### Dependencies

- imgui
- GLFW
- assimp

#### Milestones

1. Minimal proof of concept (due 11/15 @1pm)
    - Wire up GLFW to Vulkan
    - Use GLFW to open a Wayland window
    - Draw a triangle into the window (use bootstrap if you need to)
    - Wire up imgui with the Vulkan backend
    - Draw a simple gui to the screen, a color selector for the vertices of the
      triangle

2. Model viewer (due 11/22 @1pm)
    - Use assimp to load a provided mesh
    - Parse the assimp data structure returned as needed
    - Render the model to the screen
    - Use imgui to control the rotation/zoom of the (arcball) camera

3. The great big refactor (due 12/6 @1pm)
    - Refactor previous code in anticipation of the full engine
    - Most/All of it will end up in the LowLevelRenderer component
    - Mock up as much of the GUI as possible, figure out fixed window layout

4. Beyond
    - This is Winter break
    - By the start of next semester, I want a solid base on which I can quickly
      iterate on rendering algorithms
