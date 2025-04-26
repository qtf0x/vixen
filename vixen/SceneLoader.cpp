/**
 * @file SceneLoader.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of VixEn.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "SceneLoader.hpp"

#include "VulkanEngine.hpp"
#include "scene_graph/MeshNode.hpp"
#include "vk_builders/BufferBuilder.hpp"
#include "vk_builders/SamplerBuilder.hpp"
#include "vk_builders/TextureBuilder.hpp"

#include <stb/stb_image.h>

#include <fastgltf/core.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <fastgltf/tools.hpp>

#include <iostream> // for clog, cerr
#include <print>

namespace vxn {

auto SceneLoader::loadGLTF(VulkanEngine* const engine,
                           const std::filesystem::path& file)
    -> std::optional<std::shared_ptr<LoadedGLTF>> {
    if (std::filesystem::exists(file)) {
        std::print(std::clog, "Loading glTF from file: {}\n", file.string());
    } else {
        std::print(std::cerr, "Failed to find glTF file {}\n", file.string());
        return {};
    }

    // choose glTF extensions
    // static constexpr auto supportedExtensions =
    //     fastgltf::Extensions::KHR_lights_punctual |
    //     fastgltf::Extensions::KHR_materials_specular;

    fastgltf::Parser parser /*(supportedExtensions)*/;

    constexpr auto gltfOptions =
        fastgltf::Options::DontRequireValidAssetMember |
        // fastgltf::Options::AllowDouble |
        fastgltf::Options::LoadExternalImages |
        fastgltf::Options::LoadExternalBuffers |
        fastgltf::Options::GenerateMeshIndices;

    // memory-map the file
    auto gltfFile = fastgltf::MappedGltfFile::FromPath(file);
    if (!gltfFile) {
        std::print(std::cerr, "Failed to open glTF file: {}\n",
                   fastgltf::getErrorMessage(gltfFile.error()));
        return {};
    }

    // parse the glTF structure
    auto asset =
        parser.loadGltf(gltfFile.get(), file.parent_path(), gltfOptions);
    if (asset.error() != fastgltf::Error::None) {
        std::print(std::cerr, "Failed to load glTF file: {}\n",
                   fastgltf::getErrorMessage(asset.error()));
        return {};
    }

    // we will store data from glTF in a single scene
    auto scene = std::make_shared<LoadedGLTF>();
    scene->setCreator(engine);

    // rough estimate of descriptors we will need
    {
        constexpr vkutils::DescriptorAllocatorGrowable::PoolSizeRatio
            poolSizes[] = {
                {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 3},
                {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 3},
                {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 3},
                {VK_DESCRIPTOR_TYPE_SAMPLER, 4},
                {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 4},
            };
        scene->getAllocator().init(engine->get_logical_device(), 1'000,
                                   poolSizes, this->_manager);
    }

    // load samplers
    for (auto& sampler : asset->samplers) {
        const auto [magFilter, mipMode] = _splitFilterMipmapMode(
            sampler.magFilter.value_or(fastgltf::Filter::Nearest));
        const auto [minFilter, _] = _splitFilterMipmapMode(
            sampler.minFilter.value_or(fastgltf::Filter::Nearest));

        const auto wrapS = SceneLoader::_selectWrapMode(sampler.wrapS);
        const auto wrapT = SceneLoader::_selectWrapMode(sampler.wrapT);

        scene->addSampler(vkutils::SamplerBuilder(engine->get_logical_device(),
                                                  engine->get_physical_device())
                              .filters(magFilter, minFilter)
                              .mipmap_mode(mipMode)
                              .texture_wrap(wrapS, wrapT)
                              .managed_by(this->_manager)
                              .build());
    }

    // temporary arrays for all nodes to use during loading
    std::vector<std::shared_ptr<vkutils::Mesh>> tmpMeshes;
    std::vector<std::shared_ptr<sg::Node>> tmpNodes;
    // std::vector<vkutils::AllocatedImage> tmpTextures;
    std::vector<std::shared_ptr<vkutils::MaterialInstance>> tmpMaterials;

    // be sure to load in dependency order: textures, materials, meshes

    // load textures
    // for (auto& loadedTexture : asset->images) {
    //     const auto texture =
    //         this->_loadImage(engine, asset.get(), loadedTexture, TODO);
    //
    //     if (!texture.has_value()) {
    //         std::print(std::cerr, "Failed to load texture \"{}\"\n",
    //                    loadedTexture.name);
    //     } else {
    //         std::print(std::clog, "Loaded texture \"{}\"\n",
    //                    loadedTexture.name);
    //     }
    //
    //     // show the error texture for any that fail to load
    //     tmpTextures.push_back(texture.value_or(engine->getErrorTexture()));
    // }

    // create one giant buffer to hold all material data
    scene->setMaterialBuffer(
        vkutils::BufferBuilder(engine->getGlobalAllocator())
            // only one material type, all the same size
            .size(sizeof(GLTFMetallicRoughness::ConstantsUBO) *
                  asset->materials.size())
            .usage(VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)
            .memory_usage(VMA_MEMORY_USAGE_CPU_TO_GPU)
            .alloc_flags(VMA_ALLOCATION_CREATE_MAPPED_BIT)
            .managed_by(this->_manager)
            .build());

    const auto materialConstantsMapped =
        static_cast<GLTFMetallicRoughness::ConstantsUBO*>(
            scene->getMaterialBuffer().allocationInfo.pMappedData);

    {
        // load materials
        std::size_t i = 0;
        for (auto& loadedMaterial : asset->materials) {
            // create new material struct, store it in scene and for indexing
            const auto newMaterial =
                std::make_shared<vkutils::MaterialInstance>();
            tmpMaterials.push_back(newMaterial);
            scene->addMaterial(static_cast<std::string>(loadedMaterial.name),
                               newMaterial);

            // extract PBR dat and write to uniform buffer
            materialConstantsMapped[i] = {
                .colorFactors =
                    {
                        loadedMaterial.pbrData.baseColorFactor[0],
                        loadedMaterial.pbrData.baseColorFactor[1],
                        loadedMaterial.pbrData.baseColorFactor[2],
                        loadedMaterial.pbrData.baseColorFactor[3],
                    },
                .metalRoughFactors =
                    {
                        0,
                        loadedMaterial.pbrData.roughnessFactor,
                        loadedMaterial.pbrData.metallicFactor,
                        0,
                    },
            };

            // set up descriptors for material to bind
            GLTFMetallicRoughness::Resources resources = {
                .colorImage = engine->getDefaultTexture(),
                .colorSampler = engine->getDefaultSampler(),

                .metalRoughImage = engine->getDefaultTexture(),
                .metalRoughSampler = engine->getDefaultSampler(),

                .occlusionImage = engine->getDefaultTexture(),
                .occlusionSampler = engine->getDefaultSampler(),

                .normalImage = engine->getDefaultTexture(),
                .normalSampler = engine->getDefaultSampler(),

                .emissiveImage = engine->getDefaultEmissiveTexture(),
                .emissiveSampler = engine->getDefaultSampler(),

                // careful - offset into large buffer!
                .uniformBuffer = scene->getMaterialBuffer().buffer,
                .uniformBufferOffset = static_cast<uint32_t>(
                    i * sizeof(GLTFMetallicRoughness::ConstantsUBO)),
            };

            // materials are not required to have textures, so we check
            if (loadedMaterial.pbrData.baseColorTexture.has_value()) {
                const auto loadedTexture =
                    asset->textures[loadedMaterial.pbrData.baseColorTexture
                                        .value()
                                        .textureIndex];

                resources.colorImage = this->_loadImage(
                    engine, asset.get(), loadedTexture.imageIndex.value(),
                    VK_FORMAT_R8G8B8A8_SRGB);
                resources.colorSampler =
                    scene->getSampler(loadedTexture.samplerIndex.value());
            }

            if (loadedMaterial.pbrData.metallicRoughnessTexture.has_value()) {
                const auto loadedTexture =
                    asset->textures[loadedMaterial.pbrData
                                        .metallicRoughnessTexture.value()
                                        .textureIndex];

                resources.metalRoughImage = this->_loadImage(
                    engine, asset.get(), loadedTexture.imageIndex.value(),
                    VK_FORMAT_R8G8B8A8_UNORM);
                resources.metalRoughSampler =
                    scene->getSampler(loadedTexture.samplerIndex.value());
            }

            if (loadedMaterial.occlusionTexture.has_value()) {
                const auto loadedTexture =
                    asset->textures[loadedMaterial.occlusionTexture.value()
                                        .textureIndex];

                resources.occlusionImage = this->_loadImage(
                    engine, asset.get(), loadedTexture.imageIndex.value(),
                    VK_FORMAT_R8G8B8A8_UNORM);
                resources.occlusionSampler =
                    scene->getSampler(loadedTexture.samplerIndex.value());
            }

            if (loadedMaterial.normalTexture.has_value()) {
                const auto loadedTexture =
                    asset->textures[loadedMaterial.normalTexture.value()
                                        .textureIndex];

                resources.normalImage = this->_loadImage(
                    engine, asset.get(), loadedTexture.imageIndex.value(),
                    VK_FORMAT_R8G8B8A8_UNORM);
                resources.normalSampler =
                    scene->getSampler(loadedTexture.samplerIndex.value());
            }

            if (loadedMaterial.emissiveTexture.has_value()) {
                const auto loadedTexture =
                    asset->textures[loadedMaterial.emissiveTexture.value()
                                        .textureIndex];

                resources.emissiveImage = this->_loadImage(
                    engine, asset.get(), loadedTexture.imageIndex.value(),
                    VK_FORMAT_R8G8B8A8_SRGB);
                resources.emissiveSampler =
                    scene->getSampler(loadedTexture.samplerIndex.value());
            }

            // translate alpha mode to material pass type
            const auto passType =
                loadedMaterial.alphaMode == fastgltf::AlphaMode::Blend
                    ? vkutils::MaterialPass::TRANSPARENT
                    : vkutils::MaterialPass::OPAQUE;

            // build the material
            *newMaterial = engine->uploadMaterial(passType, resources,
                                                  scene->getAllocator());

            ++i;
        }
    }

    { // flush once after all writes are complete
        const auto [_, alloc, allocInfo] = scene->getMaterialBuffer();
        VK_CHECK(vmaFlushAllocation(engine->getGlobalAllocator(), alloc,
                                    allocInfo.offset, allocInfo.size));
    }

    {
        // use same vectors for all meshes, memory doesn't reallocate as often
        std::vector<uint32_t> indices;
        std::vector<vkutils::Vertex> vertices;

        // load  meshes
        for (auto& loadedMesh : asset->meshes) {
            // create new mesh struct, store it in scene and for indexing
            const auto newMesh = std::make_shared<vkutils::Mesh>();
            tmpMeshes.push_back(newMesh);
            scene->addMesh(static_cast<std::string>(loadedMesh.name), newMesh);

            newMesh->name = loadedMesh.name;

            // clear, do not shrink capacity
            indices.clear();
            vertices.clear();

            // all surface data goes in same buffers, we just have views into
            // them
            for (auto&& loadedSurface : loadedMesh.primitives) {
                // create new surface to extract loaded data
                vkutils::Surface newSurface = {
                    .startIdx = static_cast<uint32_t>(indices.size()),
                    .count = static_cast<uint32_t>(
                        asset->accessors
                            .at(loadedSurface.indicesAccessor.value())
                            .count),
                };

                const auto initialVtx =
                    vertices.size(); // offset into vtx buffer

                { // indices
                    auto& idxAccessor = asset->accessors.at(
                        loadedSurface.indicesAccessor.value());

                    fastgltf::iterateAccessor<uint32_t>(
                        asset.get(), idxAccessor,
                        [&indices, initialVtx](const uint32_t idx) {
                            // indices relative to individual surface, but we
                            // pack
                            indices.push_back(initialVtx + idx);
                        });
                }

                { // positions
                    auto& posAccessor = asset->accessors.at(
                        loadedSurface.findAttribute("POSITION")->accessorIndex);

                    fastgltf::iterateAccessor<glm::vec3>(
                        asset.get(), posAccessor,
                        [&vertices](const glm::vec3 pos) {
                            vertices.push_back({
                                .pos = pos,
                                // default other values
                            });
                        });
                }

                { // normals
                    if (const auto normAttrib =
                            loadedSurface.findAttribute("NORMAL");
                        normAttrib != loadedSurface.attributes.end()) {
                        auto& normAccessor =
                            asset->accessors.at(normAttrib->accessorIndex);

                        fastgltf::iterateAccessorWithIndex<glm::vec3>(
                            asset.get(), normAccessor,
                            [&vertices, initialVtx](const glm::vec3 nrm,
                                                    const std::size_t idx) {
                                vertices.at(initialVtx + idx).normal = nrm;
                            });
                    }
                }

                { // tangent vectors (very much optional)
                    if (const auto tangAttrib =
                            loadedSurface.findAttribute("TANGENT");
                        tangAttrib != loadedSurface.attributes.end()) {
                        auto& tangAccessor =
                            asset->accessors.at(tangAttrib->accessorIndex);

                        fastgltf::iterateAccessorWithIndex<glm::vec4>(
                            asset.get(), tangAccessor,
                            [&vertices, initialVtx](const glm::vec4 tan,
                                                    const std::size_t idx) {
                                vertices.at(initialVtx + idx).tangent = tan;
                            });
                    }
                }

                { // texture coordinates
                    if (const auto uvAttrib =
                            loadedSurface.findAttribute("TEXCOORD_0");
                        uvAttrib != loadedSurface.attributes.end()) {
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
                    if (const auto colorAttrib =
                            loadedSurface.findAttribute("COLOR_0");
                        colorAttrib != loadedSurface.attributes.end()) {
                        auto& colorAccessor =
                            asset->accessors.at(colorAttrib->accessorIndex);

                        fastgltf::iterateAccessorWithIndex<glm::vec4>(
                            asset.get(), colorAccessor,
                            [&vertices, initialVtx](const glm::vec4 clr,
                                                    const std::size_t idx) {
                                vertices.at(initialVtx + idx).color = clr;
                            });
                    }
                }

                // a surface does NOT need to have a material associated w/ it
                // if it doesn't, we'll default to the FIRST material in the
                // file
                newSurface.material =
                    tmpMaterials.at(loadedSurface.materialIndex.value_or(0));

                // finally, add surface to mesh!
                newMesh->surfaces.push_back(newSurface);
            } // surfaces loop

            // ask engine for buffers
            newMesh->buffers = engine->upload_mesh(indices, vertices);
        } // meshes loop
    }

    // load nodes (and hook to meshes as needed)
    for (auto& loadedNode : asset->nodes) {
        std::shared_ptr<sg::Node> newNode = {};

        // if node has a mesh, we use further derived MeshNode class and grab it
        if (loadedNode.meshIndex.has_value()) {
            newNode = std::make_shared<sg::MeshNode>();
            dynamic_cast<sg::MeshNode*>(newNode.get())
                ->set_mesh(tmpMeshes.at(loadedNode.meshIndex.value()));
        } else {
            newNode = std::make_shared<sg::Node>();
        }

        // save new node in scene and for indexing
        tmpNodes.push_back(newNode);
        scene->addNode(static_cast<std::string>(loadedNode.name), newNode);

        // pull out the model transform
        std::visit(
            fastgltf::visitor{
                [&newNode](const fastgltf::math::fmat4x4& mtx) {
                    newNode->setModelTransform({
                        // why are you looking at me like that? -_-
                        {mtx[0][0], mtx[0][1], mtx[0][2], mtx[0][3]},
                        {mtx[1][0], mtx[1][1], mtx[1][2], mtx[1][3]},
                        {mtx[2][0], mtx[2][1], mtx[2][2], mtx[2][3]},
                        {mtx[3][0], mtx[3][1], mtx[3][2], mtx[3][3]},
                    });
                },
                [&newNode](const fastgltf::TRS& trs) {
                    const glm::vec3 transVec = {
                        trs.translation[0],
                        trs.translation[1],
                        trs.translation[2],
                    };
                    const glm::quat rotQuat = {
                        trs.rotation[3],
                        trs.rotation[0],
                        trs.rotation[1],
                        trs.rotation[2],
                    };
                    const glm::vec3 scaleVec = {
                        trs.scale[0],
                        trs.scale[1],
                        trs.scale[2],
                    };

                    const auto transMtx =
                        glm::translate(glm::mat4(1.f), transVec);
                    const auto rotMtx = glm::toMat4(rotQuat);
                    const auto scaleMtx = glm::scale(glm::mat4(1.f), scaleVec);

                    newNode->setModelTransform(transMtx * rotMtx * scaleMtx);
                }},
            loadedNode.transform);
    }

    // loop again to setup node hierarchy
    for (std::size_t i = 0; i < tmpNodes.size(); ++i) {
        const auto& loadedNode = asset->nodes.at(i);
        const auto& node = tmpNodes.at(i);

        for (const auto& childIdx : loadedNode.children) {
            node->addChild(tmpNodes.at(childIdx));
            tmpNodes.at(childIdx)->setParent(node);
        }
    }

    // one more time, to find the root nodes, with no parents
    for (const auto& node : tmpNodes) {
        // checks if the weak_ptr is expired OR empty
        if (node->getParent().lock() == nullptr) {
            scene->addRootNode(node);
        }
    }

    return scene;
} // vxn::SceneLoader::loadGLTF

auto SceneLoader::cleanup() -> void { this->_manager.flush(); }

/* Private Helpers ---------------------------------------------------------- */

auto SceneLoader::_loadImage(VulkanEngine* engine, fastgltf::Asset& asset,
                             const std::size_t idx, const VkFormat fmt)
    -> vkutils::AllocatedImage {
    auto builder =
        vkutils::TextureBuilder(
            engine->get_logical_device(), engine->get_physical_device(),
            engine->getGlobalAllocator(),
            [engine]<typename T0, typename T1>(T0&& type, T1&& cmdBuffer) {
                engine->immediate_submit(std::forward<T0>(type),
                                         std::forward<T1>(cmdBuffer));
            },
            engine->getQueueFamilies())
            .mip_mapped()
            .format(fmt)
            .managed_by(this->_manager);

    // pull image source
    const auto [imgData, imgName] = asset.images.at(idx);

    // load from source
    std::visit(
        fastgltf::visitor{
            // load from external file
            [&](fastgltf::sources::URI file) {
                assert(file.fileByteOffset == 0); // don't support offset
                assert(file.uri.isLocalPath());   // only local files

                builder = builder.from_file(file.uri.fspath());
            },

            // already loaded (as with LoadExternalImages)
            [&](fastgltf::sources::Array vec) {
                builder = builder.from_buffer(vec.bytes, 0, vec.bytes.size());
            },

            // load from BufferView (embedded in binary GLB file)
            [&](fastgltf::sources::BufferView view) {
                auto& bufferView = asset.bufferViews.at(view.bufferViewIndex);
                auto& buffer = asset.buffers.at(bufferView.bufferIndex);

                // we use LoadExternalBuffers, so that's all we care abt
                std::visit(
                    fastgltf::visitor{
                        [&](fastgltf::sources::Array& vec) {
                            builder = builder.from_buffer(
                                vec.bytes, bufferView.byteOffset,
                                bufferView.byteLength);
                        },

                        [](auto& arg) {
                            /* catch other variant types */
                            std::print(
                                std::cerr,
                                "Could not resolve BufferView source type!\n");
                        },
                    },
                    buffer.data);
            },

            [](auto& arg) {
                /* catch other variant types*/
                std::print(std::cerr,
                           "Could not resolve texture source type!\n");
            },
        },
        imgData);

    if (!builder.hasSource()) {
        std::print(std::cerr, "Failed to load texture \"{}\"\n", imgName);

        // show the error texture for any that fail to load
        return engine->getErrorTexture();
    }

    std::print(std::clog, "Loaded texture \"{}\"\n", imgName);
    return builder.build();
}

auto SceneLoader::_splitFilterMipmapMode(const fastgltf::Filter filter)
    -> std::pair<VkFilter, VkSamplerMipmapMode> {
    std::pair<VkFilter, VkSamplerMipmapMode> result = {};

    result.second = VK_SAMPLER_MIPMAP_MODE_LINEAR; // most common

    switch (filter) {
    case fastgltf::Filter::NearestMipMapNearest:
        result.second = VK_SAMPLER_MIPMAP_MODE_NEAREST;

    case fastgltf::Filter::Nearest:
    case fastgltf::Filter::NearestMipMapLinear:
        result.first = VK_FILTER_NEAREST;
        break;

    case fastgltf::Filter::LinearMipMapNearest:
        result.second = VK_SAMPLER_MIPMAP_MODE_NEAREST;

    case fastgltf::Filter::Linear:
    case fastgltf::Filter::LinearMipMapLinear:
        result.first = VK_FILTER_LINEAR;
        break;
    }

    return result;
} // vxn::SceneLoader::_splitFilterMipmapMode

auto SceneLoader::_selectWrapMode(fastgltf::Wrap wrap) -> VkSamplerAddressMode {
    switch (wrap) {
    case fastgltf::Wrap::Repeat:
        return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    case fastgltf::Wrap::MirroredRepeat:
        return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    case fastgltf::Wrap::ClampToEdge:
    default:
        return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    }
} // SceneLoader::_selectWrapMode

} // namespace vxn
