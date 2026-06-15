#pragma once

#include <cstdint>
#include <limits>

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i8 = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;
using usize = std::size_t;
using iptrdiff = std::ptrdiff_t;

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

// AT_SCOPE_END specifies a function to be invoked at the end of the current scope.
#define AT_SCOPE_END(func) \
	ScopeGuard AT_SCOPE_END_VARNAME_(__COUNTER__) { func }
#define AT_SCOPE_END_JOIN_(a, b)      a##b
#define AT_SCOPE_END_VARNAME_(suffix) AT_SCOPE_END_JOIN_(scope_guard_, suffix)

template <typename T>
static T add_saturating(T left, T right) {
	if (left > std::numeric_limits<T>::max() - right) {
		return std::numeric_limits<T>::max();
	} else {
		return T(left + right);
	}
}
