#pragma once

#include <filesystem> // for path
#include <vector>

#include <cstddef> // for byte

namespace vxn {

namespace utils {

/**
 * Helper function to load binary data from files.
 */
std::vector<std::byte> slurp_bytes(const std::filesystem::path& fileloc);

}; // namespace utils

}; // namespace vxn
