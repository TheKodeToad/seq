#pragma once

#include <limits>
#include <string_view>
#include <vector>

namespace seq::misc {
struct Unit {};

template <typename T>
class ScopeGuard {
public:
	explicit ScopeGuard(T func) : _func{func} {}

	ScopeGuard(const ScopeGuard &) = delete;

	ScopeGuard(ScopeGuard &&) = delete;

	~ScopeGuard() {
		_func();
	}

	ScopeGuard operator=(const ScopeGuard &) = delete;

	ScopeGuard &operator=(ScopeGuard &&) = delete;

private:
	T _func;
};

template <typename T>
static T add_saturating(T left, T right) {
	if (right < 0) {
		if (left < std::numeric_limits<T>::min() - right) {
			return std::numeric_limits<T>::min();
		}
	} else {
		if (left > std::numeric_limits<T>::max() - right) {
			return std::numeric_limits<T>::max();
		}
	}
	return T(left + right);
}

inline std::string_view u8_to_char_string_view(std::u8string_view view) {
	return {reinterpret_cast<const char *>(view.data()), view.length()};
}

inline std::u8string_view char_to_u8_string_view(std::string_view view) {
	// FIXME: possibly undefined behaviour
	// however, the GNU implementation of std::filesystem::u8path suggests using this approach in the deprecation warning
	// not sure what the best solution is
	return {reinterpret_cast<const char8_t *>(view.data()), view.length()};
}

template <typename TContainer, typename TItem>
bool contains(const TContainer &haystack, const TItem &needle) {
	for (const auto &item : haystack) {
		if (item == needle) {
			return true;
		}
	}

	return false;
}

template <typename TContainer, typename TItem>
bool any(const TContainer &container, bool (TItem::*test)() const) {
	for (const auto &item : container) {
		if ((item.*test)()) {
			return true;
		}
	}

	return false;
}

double step_anim(double current, double target, double delta);
} // namespace seq::misc
