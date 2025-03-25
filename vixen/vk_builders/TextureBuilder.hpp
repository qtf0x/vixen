/**
 * @file TextureBuilder.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "../vk_types.hpp"
#include "ObjectManager.hpp"

#include <filesystem> // for path
#include <functional>

namespace vxn::vkutils {

class TextureBuilder {
  public:
    // TODO: NEED to move queue/submission facilities to GPUDevice class.
    explicit TextureBuilder(
        VkDevice device, VkPhysicalDevice physicalDevice,
        VmaAllocator allocator,
        std::function<void(CommandType,
                           std::function<void(VkCommandBuffer)>&&)>&& immSubmit,
        const QueueFamilyIndices& queueFamilies);

    bool hasSource() const;

    AllocatedImage build();

    TextureBuilder& managed_by(ObjectManager& manager);

    TextureBuilder& from_file(const std::filesystem::path& file);
    TextureBuilder& from_buffer(std::span<const std::byte> bytes,
                                std::size_t offset, std::size_t length);
    TextureBuilder& solid_color(const glm::vec4& color);
    TextureBuilder& pattern_checkerboard(const glm::vec4& color = {1.f, 0.f,
                                                                   1.f, 1.f});

    TextureBuilder& mip_mapped();
    TextureBuilder& sample_count(VkSampleCountFlags samples);
    TextureBuilder& format(VkFormat format);

  private:
    VkDevice _device = VK_NULL_HANDLE;
    VkPhysicalDevice _physicalDevice = VK_NULL_HANDLE;
    VmaAllocator _allocator = nullptr;
    ObjectManager* _manager = nullptr;

    /* For immediate submission of commands to GPU. WILL be removed. */
    std::function<void(CommandType, std::function<void(VkCommandBuffer)>)>
        _immSubmit;
    QueueFamilyIndices _queueFamilies = {};

    enum class TextureSource : uint32_t;
    TextureSource _source = static_cast<TextureSource>(0);

    std::filesystem::path _file;
    std::vector<std::byte> _bytes;
    std::size_t _byteOffset = 0;
    std::size_t _byteLength = 0;
    glm::vec4 _color{0.f};
    AllocatedBuffer _pixelBuffer = {};

    bool _mipMapped = false;
    uint32_t _mipLevels = 1;
    VkSampleCountFlags _samples = VK_SAMPLE_COUNT_1_BIT;
    VkExtent3D _textureExtent = {0, 0, 0};
    VkFormat _format = VK_FORMAT_R8G8B8A8_SRGB;

    /* Helper methods ------------------------------------------------------- */

    void _upload_data(const void* data);

    void _load_from_file();
    void _load_from_buffer();
    void _load_solid_color();
    void _generate_checkerboard();
    void _generate_mip_maps(const AllocatedImage& texture);
};

} // namespace vxn::vkutils
