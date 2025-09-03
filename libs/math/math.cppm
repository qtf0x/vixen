export module vxn.math;

import std;

export namespace vxn {

/* -- Types -- */

using u32 = std::uint32_t;
static_assert(sizeof(u32) == 4uz,
              "Target platform must support a 32-bit unsigned integral type!");

/* -- Functions -- */

double sin(double angle_rads);

} // namespace vxn
