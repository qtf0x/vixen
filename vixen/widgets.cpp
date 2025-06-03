/**
 * @file widgets.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the ViXEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include <vixen/vk_images.hpp> // sampleCountStr
#include <vixen/widgets.hpp>

#include <imgui.h>
#include <imgui_internal.h>

#include <nfd.h>

#include <algorithm> // fold_left_first
#include <array>
#include <cmath>    // ceil
#include <iostream> // cerr
#include <map>
#include <print>

namespace vxn::gui {

template <typename T>
void drawDropDownMenu(const DropDownMenuInfo<T>& info) {
    assert(ImGui::GetCurrentContext());
    assert(ImGui::GetCurrentWindow());

    const auto [label, options, controlled, toString] = info;

    if (ImGui::BeginCombo(label.c_str(), toString(*controlled).c_str(), 0)) {
        for (const auto& option : options) {
            const bool selected = (option == *controlled);

            if (ImGui::Selectable(toString(option).c_str(), selected)) {
                *controlled = option;
            }

            if (selected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
}

bool drawFileSelectButton(const FileSelectButtonInfo& info) {
    assert(ImGui::GetCurrentContext());
    assert(ImGui::GetCurrentWindow());

    const auto [label, startingPath, fileExtensionFilters, pSelectedPath] =
        info;

    if (ImGui::Button(label.c_str())) {
        // need to append the '/' for NFD to work :/
        const std::filesystem::path currentPath =
            startingPath.string() + std::filesystem::path::preferred_separator;

        // NFD wants filters like "png,jpg;psd" where ';' separates groups
        const std::string filterList =
            std::ranges::fold_left_first(fileExtensionFilters,
                                         [](const std::filesystem::path& accum,
                                            const std::filesystem::path& elem) {
                                             return accum.string() + "," +
                                                    elem.string();
                                         })
                .value_or("");

        // user selected path
        nfdchar_t* outPath = nullptr;

        const nfdresult_t res =
            NFD_OpenDialog(filterList.c_str(), currentPath.c_str(), &outPath);

        // check result
        if (res == NFD_OKAY) {
            *pSelectedPath = std::filesystem::path(outPath);
            free(outPath);
            outPath = nullptr;
        } else if (res == NFD_CANCEL) {
            outPath = nullptr;
        } else {
            std::print(std::cerr, "File error: {:s}\n", NFD_GetError());
            return false;
        }
    }

    return true;
}

void drawRenderSettingsWidget(const RenderSettingsWidgetInfo& info) {
    assert(ImGui::GetCurrentContext());

    const auto [pInternalResolutionScale, msaaSampleCountsAvailable,
                pMsaaSampleCount, pSampleShadingEnable,
                sampleShadingMinimumFraction, pLightAttenuationEnable,
                pToneMappingOperator] = info;

    if (ImGui::Begin("Renderer settings")) {
        ImGui::SliderFloat("Resolution scale",
                           reinterpret_cast<float*>(pInternalResolutionScale),
                           0.25f, 1.f);

        drawDropDownMenu<VkSampleCountFlagBits>({
            .label = "MSAA",
            .options = msaaSampleCountsAvailable,
            .controlled = pMsaaSampleCount,
            .toString = vkutils::sampleCountStr,
        });

        ImGui::Checkbox(std::format("Sample-rate shading (minimum {:.2f})",
                                    sampleShadingMinimumFraction)
                            .c_str(),
                        pSampleShadingEnable);
        ImGui::Checkbox("Direct light attenuation (inverse-square law)",
                        pLightAttenuationEnable);

        std::map<u32, std::string> tmos = {
            {0, "Uncharted 2"}, {1, "Reinhard"}, {2, "ACES Fitted"}};
        std::string tmo = tmos.at(*pToneMappingOperator);
        if (ImGui::BeginCombo("HDR Tone Mapping Operator", tmo.c_str(), 0)) {
            for (const auto& option : tmos) {
                const bool selected = (option.first == *pToneMappingOperator);

                if (ImGui::Selectable(option.second.c_str(), selected)) {
                    *pToneMappingOperator = option.first;
                }

                if (selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
    }
    ImGui::End();
};

void drawEngineSettingsWidget(const EngineSettingsWidgetInfo& info) {
    assert(ImGui::GetCurrentContext());

    const auto [pInfiniteGridEnable, pCameraProjection, pAlbedoMapEnable,
                pRoughnessMapEnable, pMetallicMapEnable, pOcclusionMapEnable,
                pEmissiveMapEnable, pNormalMapEnable] = info;

    if (ImGui::Begin("Engine settings")) {
        ImGui::Checkbox("Infinite background grid", pInfiniteGridEnable);

        ImGui::Text("Camera projection technique:");
        ImGui::RadioButton("Perspective",
                           reinterpret_cast<int*>(pCameraProjection),
                           static_cast<int>(ProjectionType::PERSPECTIVE));
        ImGui::SameLine();
        ImGui::RadioButton("Orthographic",
                           reinterpret_cast<int*>(pCameraProjection),
                           static_cast<int>(ProjectionType::ORTHOGRAPHIC));

        ImGui::Spacing();
        ImGui::Checkbox("Albedo map", pAlbedoMapEnable);
        ImGui::Checkbox("Roughness map", pRoughnessMapEnable);
        ImGui::Checkbox("Metallic map", pMetallicMapEnable);
        ImGui::Checkbox("Occlusion map", pOcclusionMapEnable);
        ImGui::Checkbox("Emissive map", pEmissiveMapEnable);
        ImGui::Checkbox("Normal map", pNormalMapEnable);
    }
    ImGui::End();
}

void drawEngineStatsWidget(const EngineStatsWidgetInfo& info) {
    assert(ImGui::GetCurrentContext());

    const auto [lastFrameTime, triangleCount, drawCallCount,
                lastSceneUpdateTime, lastDrawTime] = info;

    // ms/frame -> frame/s
    const u32 fps = std::ceil(1'000.f / static_cast<float>(lastFrameTime));

    if (ImGui::Begin("Engine stats")) {
        ImGui::Text("Frametime %.3f ms (%u FPS)",
                    static_cast<float>(lastFrameTime), fps);
        ImGui::Text("Draw time %.3f ms", static_cast<float>(lastDrawTime));
        ImGui::Text("Update time %.3f ms",
                    static_cast<float>(lastSceneUpdateTime));
        ImGui::Text("Triangles %u", triangleCount);
        ImGui::Text("Draw calls %u", drawCallCount);
    }
    ImGui::End();
}

void drawSceneWidget(const SceneWidgetInfo& info) {
    assert(ImGui::GetCurrentContext());

    const auto [pSelectedSceneFile, pLoadedSceneFiles, pSelectedEnvFile,
                pLoadedEnvFiles, pModelScale] = info;

    if (ImGui::Begin("Scene")) {
        const std::array<std::filesystem::path, 2> fileExtensionFiltersGltf = {
            "gltf", "glb"};
        const std::array<std::filesystem::path, 2> fileExtensionFiltersHdr = {
            "hdr"};

        drawFileSelectButton({
            .label = "Load glTF scene from file",
            .startingPath =
                std::filesystem::current_path().string() + "/assets/models",
            .fileExtensionFilters = fileExtensionFiltersGltf,
            .pSelectedPath = pSelectedSceneFile,
        });

        drawFileSelectButton({
            .label = "Load Radiance HDR environment map",
            .startingPath =
                std::filesystem::current_path().string() + "/assets/textures",
            .fileExtensionFilters = fileExtensionFiltersHdr,
            .pSelectedPath = pSelectedEnvFile,
        });

        ImGui::SliderFloat("Model Scale", pModelScale, 0.001f, 20.f);
    }
    ImGui::End();
}

} // namespace vxn::gui
