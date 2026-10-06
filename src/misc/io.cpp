#include "io.hpp"

namespace seq::misc {
bool write(std::ostream &out, std::span<const char> chars) {
	if (chars.size() > std::size_t(std::numeric_limits<std::streamsize>::max())) {
		return false;
	}

	out.write(chars.data(), chars.size());
	return !out.fail();
}
} // namespace seq::misc