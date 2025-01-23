/**
 * @file SceneLoader.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of VixEn.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "vk_types.hpp"

#include <filesystem> // for path
#include <functional> // for function
#include <memory>     // for shared_ptr
#include <optional>
#include <span>
#include <unordered_map>

namespace vxn {

class SceneLoader {
  public:
    /** View into index buffer for a single surface/sub-mesh. */
    struct Surface {
        uint32_t startIdx = 0;
        uint32_t count = 0;
    };

    /** A single mesh, possibly with multiple surfaces. */
    struct Mesh {
        std::string name; // loaded from scene description file

        std::vector<Surface> surfaces;   // list of sub-meshes in the buffers
        vkutils::GPUMeshBuffers buffers; // index/vertex buffers
    };

    /**
     * @brief Load a binary glTF file from disk and parse into separate meshes
     * for drawing.
     * @param[in] file Location of glTF file on disk
     * @param[out] upload_mesh Functor used to upload a new mesh to the GPU by
     * providing its indices and vertices (returns the allocated buffers)
     * @return None or List of meshes loaded from file, with mesh buffers
     * allocated
     */
    static std::optional<std::vector<std::shared_ptr<SceneLoader::Mesh>>>
    load_gltf_from_file(const std::filesystem::path& file,
                        std::function<vkutils::GPUMeshBuffers(
                            const std::span<const uint32_t> indices,
                            const std::span<const vkutils::Vertex> vertices)>
                            upload_mesh);
};

} // namespace vxn
