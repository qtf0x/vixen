/* SPDX-License-Identifier: AGPL-3.0-only */

/**
 * @author    Aster Marias <aster@bitangent.org>
 * @copyright Copyright (C) 2024-2025  BiTangent Games Ltd.
 *
 * @brief     Main entry point for the Kit editor.
 * @details   The main function for the program prints 'Hello, world!' and
 *            tests the operation of 'import std' and using macros from the
 *            precompiled C headers included in the project's build process.
 */

import vxn.core;
import vxn.math;
import std;

using std::operator""s;

int main()
{
	std::println("Hello, world! \N{CAT FACE}");
	assert(sizeof(vxn::u32) == 4zu);
	std::putc('\n', stdout);

	const double result { vxn::sin(std::numbers::pi) };
	std::print("Math result: {}\n", result);

	vxn::Application app;
	app.setA(1'000);

	vxn::log("Goodbye, world!"s);

	return EXIT_SUCCESS;
}
