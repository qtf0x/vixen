#pragma once

#include "../vk_types.hpp"

#include <functional> // for function
#include <stack>

namespace vxn::vkutils {

/**
 * Tracks objects that need to be explicitly deleted in order, but which are
 * externally managed or have long lifetimes and are thus not good candidates
 * for RAII.
 */
class ObjectManager {
  public:
    ObjectManager() = default;
    ~ObjectManager();

    // prevent copying
    ObjectManager(const ObjectManager&) = delete;
    ObjectManager& operator=(const ObjectManager&) = delete;

    /**
     * Registers a functor to be called for object deletion.
     */
    void register_deletor(std::function<void()>&& deletor);

    /**
     * Deletes all tracked objects.
     */
    void flush();

  private:
    std::stack<std::function<void()>> _objectDeletors;
};

} // namespace vxn::vkutils
