#include "ObjectManager.hpp"

namespace vxn::vkutils {

ObjectManager::~ObjectManager() { this->flush(); }

void ObjectManager::register_deletor(std::function<void()> deletor) {
    this->_objectDeletors.push(deletor);
} // ObjectManager::register_deletor

void ObjectManager::flush() {
    while (!this->_objectDeletors.empty()) {
        this->_objectDeletors.top()();
        this->_objectDeletors.pop();
    }
}

} // namespace vxn::vkutils
