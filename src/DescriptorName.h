#pragma once

#include <string_view>

namespace icarus::protocol
{

	// A name that a generated descriptor holds, such as a field's full name,
	// as a std::string_view. Generated descriptors live as long as the
	// program, so the view never dangles.
	template <typename Name> std::string_view DescriptorName(const Name &name)
	{
		return { name.data(), name.size() };
	}

} // namespace icarus::protocol
