#pragma once

#include <limits>
#include <string_view>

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

#define CONCAT_(a, b) a##b
#define CONCAT(a, b) CONCAT_(a, b)

#define STRINGIFY_(x) #x
#define STRINGIFY(x) STRINGIFY_(x)

// AT_SCOPE_END specifies a function to be invoked at the end of the current scope.
#define AT_SCOPE_END(func) \
	ScopeGuard CONCAT(scope_guard, __COUNTER__) { func }

template <typename T>
static T add_saturating(T left, T right) {
	if (left > std::numeric_limits<T>::max() - right) {
		return std::numeric_limits<T>::max();
	} else {
		return T(left + right);
	}
}

inline std::string_view u8_to_char_string_view(std::u8string_view view) {
	return {reinterpret_cast<const char *>(view.data()), view.length()};
}

inline std::u8string_view char_to_u8_string_view(std::string_view view) {
	return {reinterpret_cast<const char8_t *>(view.data()), view.length()};
}
