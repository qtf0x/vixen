#include "DescriptorSetLayoutBuilder.hpp"

namespace vxn::vkutils {

VkDescriptorSetLayout DescriptorSetLayoutBuilder::build() const {
    // attempt to create object
    VkDescriptorSetLayout layout = VK_NULL_HANDLE;
    const auto result = vkCreateDescriptorSetLayout(
        this->_device, &this->_createInfo, this->_allocator, &layout);

    if (result != VK_SUCCESS) {
        throw std::runtime_error(
            std::format("Failed to create descriptor set layout [{}]",
                        string_VkResult(result)));
    }

    // push delete functor
    if (this->_manager) {
        this->_manager->register_deletor([device = this->_device,
                                          layout = layout,
                                          allocator = this->_allocator] {
            vkDestroyDescriptorSetLayout(device, layout, allocator);
        });
    }

    return layout;
}

DescriptorSetLayoutBuilder&
DescriptorSetLayoutBuilder::allocator(const VkAllocationCallbacks* allocator) {
    this->_allocator = allocator;
    return *this;
}

DescriptorSetLayoutBuilder& DescriptorSetLayoutBuilder::managed_by(
    const std::shared_ptr<ObjectManager> manager) {
    this->_manager = manager;
    return *this;
}

/* Create Info ---------------------------------------------------------- */

DescriptorSetLayoutBuilder&
DescriptorSetLayoutBuilder::pNext(const void* pNext) {
    this->_createInfo.pNext = pNext;
    return *this;
}

DescriptorSetLayoutBuilder& DescriptorSetLayoutBuilder::flags(
    const VkDescriptorSetLayoutCreateFlags flags) {
    this->_createInfo.flags = flags;
    return *this;
}

DescriptorSetLayoutBuilder& DescriptorSetLayoutBuilder::flag(
    const VkDescriptorSetLayoutCreateFlagBits flag_bit) {
    this->_createInfo.flags |= flag_bit;
    return *this;
}

void DescriptorSetLayoutBuilder::_update_bindings() {
    this->_createInfo.bindingCount =
        static_cast<uint32_t>(this->_bindings.size());
    this->_createInfo.pBindings = this->_bindings.data();
}

DescriptorSetLayoutBuilder& DescriptorSetLayoutBuilder::bindings(
    const std::vector<VkDescriptorSetLayoutBinding> bindings) {
    this->_bindings.insert(this->_bindings.end(), bindings.cbegin(),
                           bindings.cend());
    this->_update_bindings();

    return *this;
}

DescriptorSetLayoutBuilder& DescriptorSetLayoutBuilder::add_binding(
    const VkDescriptorSetLayoutBinding binding) {
    this->_bindings.push_back(binding);
    this->_update_bindings();

    return *this;
}

DescriptorSetLayoutBuilder& DescriptorSetLayoutBuilder::add_binding(
    const uint32_t binding, const VkDescriptorType descriptorType,
    const VkShaderStageFlags stageFlags /*= VK_SHADER_STAGE_ALL*/,
    const uint32_t descriptorCount /*= 1*/,
    const VkSampler* pImmutableSamplers /*= VK_NULL_HANDLE*/) {
    this->_bindings.push_back({
        .binding = binding,
        .descriptorType = descriptorType,
        .descriptorCount = descriptorCount,
        .stageFlags = stageFlags,
        .pImmutableSamplers = pImmutableSamplers,
    });
    this->_update_bindings();

    return *this;
}

DescriptorSetLayoutBuilder& DescriptorSetLayoutBuilder::clear_bindings() {
    this->_bindings.clear();
    this->_update_bindings();

    return *this;
}

} // namespace vxn::vkutils
