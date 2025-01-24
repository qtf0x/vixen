#include "Utils.hpp"

#include <fstream>   // for ifstream
#include <ios>       // for ate, binary
#include <stdexcept> // for runtime_error

#include <cstddef> // for size_t

namespace vxn {

namespace utils {

std::vector<std::byte> slurp_bytes(const std::filesystem::path& fileloc) {
    // start at the end of the file, open as binary
    std::ifstream file(fileloc, std::ios::ate | std::ios::binary);

    if (!file.is_open()) {
        throw std::runtime_error("Failed to open file!");
    }

    // from the end, we can allocate a buffer first!
    std::size_t fileSize = static_cast<std::size_t>(file.tellg());
    std::vector<std::byte> buffer(fileSize);

    // seek back to the beginning, read all bytes at once
    file.seekg(0);
    file.read(reinterpret_cast<char*>(buffer.data()), fileSize);

    return buffer;
}

}; // namespace utils

}; // namespace vxn
