#pragma once

#include <limits>

#define PI_VAL 3.141592653589793

struct Unit {};

template <typename T>
static T add_saturating(T left, T right) {
	if (left > std::numeric_limits<T>::max() - right) {
		return std::numeric_limits<T>::max();
	} else {
		return T(left + right);
	}
}

#define COUNT_OF(arr) (sizeof(arr) / sizeof(arr)[0])
