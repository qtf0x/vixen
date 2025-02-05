/**
 * @file SceneLoader.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of VixEn.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "SceneLoader.hpp"

#include <stb/stb_image.h>

#include <fastgltf/core.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <fastgltf/tools.hpp>

#include <iomanip>  // for quoted
#include <iostream> // for clog

namespace vxn {

std::optional<std::vector<std::shared_ptr<vkutils::Mesh>>>
SceneLoader::load_gltf_from_file(
    const std::filesystem::path& file,
    const std::function<vkutils::GPUMeshBuffers(
        const std::span<const uint32_t> indices,
        const std::span<const vkutils::Vertex> vertices)>& upload_mesh) {
    /* -- Load the file -- */

    std::clog << "Loading binary glTF " << std::quoted(file.string()) << "\n";

    // choose glTF extensions
    // static constexpr auto supportedExtensions =
    //     fastgltf::Extensions::KHR_lights_punctual |
    //     fastgltf::Extensions::KHR_materials_specular;

    fastgltf::Parser parser /*(supportedExtensions)*/;

    // TODO: Remove these, do buffer loading manually
    constexpr auto gltfOptions = fastgltf::Options::LoadExternalBuffers |
                                 fastgltf::Options::GenerateMeshIndices;

    // memory-map the file
    auto gltfFile = fastgltf::MappedGltfFile::FromPath(file);
    if (!gltfFile) {
        std::cerr << "Failed to open glTF file: "
                  << fastgltf::getErrorMessage(gltfFile.error()) << "\n";
        return {};
    }

    // parse the glTF structure
    auto asset =
        parser.loadGltfBinary(gltfFile.get(), file.parent_path(), gltfOptions);
    if (asset.error() != fastgltf::Error::None) {
        std::cerr << "Failed to load binary glTF: "
                  << fastgltf::getErrorMessage(asset.error()) << "\n";
        return {};
    }

    /* -- Parse contents into meshes -- */
    // TODO: This sucks. All of it. Fix it.

    std::vector<std::shared_ptr<vkutils::Mesh>> meshes;
    meshes.reserve(asset->meshes.size());

    // use the same vectors for all meshes so the memory doesn't reallocate as
    // often
    std::vector<uint32_t> indices;
    std::vector<vkutils::Vertex> vertices;

    // load every mesh in the scene
    for (auto& meshData : asset->meshes) {
        vkutils::Mesh mesh = {.name = static_cast<std::string>(meshData.name)};

        // clear, do not shrink capacity
        indices.clear();
        vertices.clear();

        // all surface data goes in same buffers, we just have views into them
        for (auto&& surfaceData : meshData.primitives) {
            mesh.surfaces.push_back({
                .startIdx = static_cast<uint32_t>(indices.size()),
                .count = static_cast<uint32_t>(
                    asset->accessors.at(surfaceData.indicesAccessor.value())
                        .count),
            });

            const auto initialVtx = vertices.size(); // offset into vtx buffer

            { // indices
                auto idxAccessor =
                    asset->accessors.at(surfaceData.indicesAccessor.value());
                // indices.reserve(indices.size() + idxAccessor.count);

                fastgltf::iterateAccessor<uint32_t>(
                    asset.get(), idxAccessor,
                    [&indices, initialVtx](const uint32_t idx) {
                        indices.push_back(initialVtx + idx);
                    });
            }

            { // positions
                auto& posAccessor = asset->accessors.at(
                    surfaceData.findAttribute("POSITION")->accessorIndex);
                // vertices.reserve(vertices.size() + posAccessor.count);

                fastgltf::iterateAccessor<glm::vec3>(
                    asset.get(), posAccessor, [&vertices](const glm::vec3 pos) {
                        vertices.push_back({
                            .pos = pos,
                            // default other values
                        });
                    });
            }

            { // normals
                if (const auto* normAttrib =
                        surfaceData.findAttribute("NORMAL");
                    normAttrib != surfaceData.attributes.end()) {
                    auto& normAccessor =
                        asset->accessors.at(normAttrib->accessorIndex);

                    fastgltf::iterateAccessorWithIndex<glm::vec3>(
                        asset.get(), normAccessor,
                        [&vertices, initialVtx](const glm::vec3 norm,
                                                const std::size_t idx) {
                            vertices.at(initialVtx + idx).normal = norm;
                        });
                }
            }

            { // texture coordinates
                if (const auto* uvAttrib =
                        surfaceData.findAttribute("TEXCOORD_0");
                    uvAttrib != surfaceData.attributes.end()) {
                    auto& uvAccessor =
                        asset->accessors.at(uvAttrib->accessorIndex);

                    fastgltf::iterateAccessorWithIndex<glm::vec2>(
                        asset.get(), uvAccessor,
                        [&vertices, initialVtx](const glm::vec2 uv,
                                                const std::size_t idx) {
                            vertices.at(initialVtx + idx).uv_x = uv.x;
                            vertices.at(initialVtx + idx).uv_y = uv.y;
                        });
                }
            }

            { // vertex colors
                if (const auto* colorAttrib =
                        surfaceData.findAttribute("COLOR_0");
                    colorAttrib != surfaceData.attributes.end()) {
                    auto& colorAccessor =
                        asset->accessors.at(colorAttrib->accessorIndex);

                    fastgltf::iterateAccessorWithIndex<glm::vec4>(
                        asset.get(), colorAccessor,
                        [&vertices, initialVtx](const glm::vec4 color,
                                                const std::size_t idx) {
                            vertices.at(initialVtx + idx).color = color;
                        });
                }
            }
        } // surfaces loop

        // display the vertex normals
        static constexpr auto OVERRIDE_COLORS = false;
        if (OVERRIDE_COLORS) {
            for (auto& vtx : vertices) {
                vtx.color = glm::vec4(vtx.normal, 1.f);
            }
        }

        // ask engine for buffers, save mesh
        mesh.buffers = upload_mesh(indices, vertices);
        meshes.push_back(std::make_shared<vkutils::Mesh>(std::move(mesh)));
    } // meshes loop

    return meshes;
} // vxn::SceneLoader::load_gltf_from_file

} // namespace vxn
