#!/usr/bin/env bash

glslc --target-env=vulkan1.3 -o vert.spv shader.vert
glslc --target-env=vulkan1.3 -o frag.spv shader.frag
