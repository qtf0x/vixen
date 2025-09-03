module vxn.core;

namespace vxn
{

void log(const std::string& s)
{
	if constexpr (vxn::debug)
	{
		std::println("{}", s);
	}
}

} // namespace vxn
