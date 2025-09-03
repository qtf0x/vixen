/* SPDX-License-Identifier: AGPL-3.0-only */

/**
 * @author    Aster Marias <aster@bitangent.org>
 * @copyright Copyright (C) 2024-2025  BiTangent Games Ltd.
 *
 * @brief
 * @details
 */

export module vxn.core:Application;

export namespace vxn
{

class Application
{
public:
	Application() = default;
	~Application() = default;

	void setA(int a) { this->a = a; }
private:
	int a { 100 };
};

} // namespace vxn
