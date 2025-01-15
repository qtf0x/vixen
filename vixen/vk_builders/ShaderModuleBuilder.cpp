#include "ShaderModuleBuilder.hpp"

#include "../Utils.hpp"

#include <format>
#include <functional> // for function, bind
#include <stdexcept>  // for logic_error, runtime_error

namespace vxn::vkutils {

VkShaderModule ShaderModuleBuilder::build() const {
    // attempt to create object
    VkShaderModule shaderModule = VK_NULL_HANDLE;
    const auto result = vkCreateShaderModule(this->_device, &this->_createInfo,
                                             this->_allocator, &shaderModule);
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::format(
            "Failed to create shader module [{}]", string_VkResult(result)));
    }

    // push delete functor
    if (this->_deletors) {
        this->_deletors->push(std::bind(vkDestroyShaderModule, this->_device,
                                        shaderModule, this->_allocator));
    }

    return shaderModule;
}

/* Option Setters ----------------------------------------------------------- */

ShaderModuleBuilder&
ShaderModuleBuilder::allocator(const VkAllocationCallbacks* allocator) {
    this->_allocator = allocator;
    return *this;
}

ShaderModuleBuilder& ShaderModuleBuilder::deletion_stack(
    std::shared_ptr<std::stack<std::function<void()>>> deletors) {
    this->_deletors = deletors;
    return *this;
}

ShaderModuleBuilder& ShaderModuleBuilder::pNext(const void* pNext) {
    this->_createInfo.pNext = pNext;
    return *this;
}

ShaderModuleBuilder&
ShaderModuleBuilder::spirvLoc(const std::filesystem::path& spirvLoc) {
    this->_spirvLoc = spirvLoc;
    this->_update_shader_code();

    return *this;
}

// private helper
void ShaderModuleBuilder::_update_shader_code() {
    // load the bytecode from the shader
    this->_shaderCode = vxn::utils::slurp_bytes(this->_spirvLoc);

    // size specified in bytes, buffer viewed as uint32_t*
    this->_createInfo.codeSize = this->_shaderCode.size();
    this->_createInfo.pCode =
        reinterpret_cast<const uint32_t*>(this->_shaderCode.data());
}

} // namespace vxn::vkutils
