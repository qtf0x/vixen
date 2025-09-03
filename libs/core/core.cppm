/* SPDX-License-Identifier: AGPL-3.0-only */

/**
 * @author    Aster Marias <aster@bitangent.org>
 * @copyright Copyright (C) 2024-2025  BiTangent Games Ltd.
 *
 * @brief
 * @details
 */

export module vxn.core;
export import :Application;

import std;

namespace vxn
{

constexpr bool debug { false };

export void log(const std::string& s);

} // namespace vxn
