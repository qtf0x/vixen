/**
 * @file widgets.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the ViXEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include <vixen/types.hpp>    // f32
#include <vixen/vk_types.hpp> // Vulkan types

#include <filesystem>
#include <span>
#include <string>
#include <set>

namespace vxn::gui {

/* Generic elements --------------------------------------------------------- */

template <typename T>
struct DropDownMenuInfo {
    std::string label;
    std::span<const T> options;
    T* controlled;
    std::function<std::string(T)> toString;
};

/**
 * @brief Usually you want a dropdown menu to enumerate a list of options, where
 * choosing one of them changes the value of some variable.
 * @note Like all the vxn::gui functions, relies on existing ImGui context.
 * @note We're forced to use std::string instead of std::string_view b/c ImGui
 * needs memory backing them (rendering doesn't happen until later ofc).
 */
template <typename T>
void drawDropDownMenu(const DropDownMenuInfo<T>& info);

struct FileSelectButtonInfo {
    std::string label;
    std::filesystem::path startingPath;
    std::span<const std::filesystem::path> fileExtensionFilters;
    std::filesystem::path* pSelectedPath;
};

bool drawFileSelectButton(const FileSelectButtonInfo& info);

/* Renderer settings widget ------------------------------------------------- */

struct RenderSettingsWidgetInfo {
    f32* pInternalResolutionScale = nullptr;
    std::span<const VkSampleCountFlagBits> msaaSampleCountsAvailable;
    VkSampleCountFlagBits* pMsaaSampleCount = nullptr;
    bool* pSampleShadingEnable = nullptr;
    f32 sampleShadingMinimumFraction = 0.f;
    bool* pLightAttenuationEnable = nullptr;
    u32* pToneMappingOperator = 0u;
};

void drawRenderSettingsWidget(const RenderSettingsWidgetInfo& info);

/* Engine settings widget --------------------------------------------------- */

struct EngineSettingsWidgetInfo {
    bool* pInfiniteGridEnable = nullptr;
    ProjectionType* pCameraProjection = nullptr;
    bool* pAlbedoMapEnable = nullptr;
    bool* pRoughnessMapEnable = nullptr;
    bool* pMetallicMapEnable = nullptr;
    bool* pOcclusionMapEnable = nullptr;
    bool* pEmissiveMapEnable = nullptr;
    bool* pNormalMapEnable = nullptr;
};

void drawEngineSettingsWidget(const EngineSettingsWidgetInfo& info);

/* Engine stats widget ------------------------------------------------------ */

struct EngineStatsWidgetInfo {
    f32 lastFrameTime = 0.f;
    u32 triangleCount = 0u;
    u32 drawCallCount = 0u;
    f32 lastSceneUpdateTime = 0.f;
    f32 lastDrawTime = 0.f;
};

void drawEngineStatsWidget(const EngineStatsWidgetInfo& info);

/* Scene widget ------------------------------------------------------------- */

struct SceneWidgetInfo {
    std::filesystem::path* pSelectedSceneFile = nullptr;
    std::set<std::filesystem::path>* pLoadedSceneFiles = nullptr;
    std::filesystem::path* pSelectedEnvFile = nullptr;
    std::set<std::filesystem::path>* pLoadedEnvFiles = nullptr;
    float* pModelScale = nullptr;
};

void drawSceneWidget(const SceneWidgetInfo& info);

} // namespace vxn::gui
