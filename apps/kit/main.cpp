/**
 * Part of the VixEn game engine.
 * Copyright (C) 2025  Aster Marias <aster@bitangent.org>
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 * 
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <cassert>
#include <cstdlib>
#include <cstdio>

import vxn;
import std;

int main()
{
	std::println("Hello, world! \N{CAT FACE}");
	assert(sizeof(vxn::u32) == 4uz);
	std::putc('\n', stdout);

	const double result { vxn::sin(std::numbers::pi) };
	std::print("Math result: {}\n", result);

	return EXIT_SUCCESS;
}
