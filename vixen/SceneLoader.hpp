/**
 * @file SceneLoader.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of VixEn.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "LoadedGLTF.hpp"
#include "vk_types.hpp"

#include <fastgltf/core.hpp>
#include <filesystem> // for path
#include <functional> // for function
#include <memory>     // for shared_ptr
#include <optional>
#include <span>
#include <unordered_map>

namespace vxn {

class VulkanEngine; // forward declaration

struct Scene; // forward declaration

class SceneLoader {
  public:
    auto loadGLTF(VulkanEngine* engine, const std::filesystem::path& file)
        -> std::optional<std::shared_ptr<LoadedGLTF>>;

    // TODO: Have SceneLoader handle resource management in an opaque manner
    // (see Scene struct above).
    auto unload(std::shared_ptr<Scene> scene) -> void;

    auto cleanup() -> void;

  private:
    vkutils::ObjectManager _manager = {};

    auto _loadImage(VulkanEngine* engine, fastgltf::Asset& asset,
                    const fastgltf::Image& image)
        -> std::optional<vkutils::AllocatedImage>;

    // glTF uses sampler format from OpenGL, must convert to Vulkan
    static auto _splitFilterMipmapMode(fastgltf::Filter filter)
        -> std::pair<VkFilter, VkSamplerMipmapMode>;

    static auto _selectWrapMode(fastgltf::Wrap wrap) -> VkSamplerAddressMode;
};

} // namespace vxn
