#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "string.hpp"

String string_alloc_clone(String str) {
	String result = {str.len, (char *)malloc(str.len)};
	memcpy(result.chars, str.chars, str.len);
	return result;
}

ZString string_alloc_fmt(const char *fmt, ...) {
	va_list ap;

	va_start(ap, fmt);
	int len = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);

	char *buf = (char *)malloc(len + 1);

	va_start(ap, fmt);
	vsnprintf(buf, len + 1, fmt, ap);
	va_end(ap);

	return String{(size_t)len, buf};
}

bool string_equal(String left, String right) {
	if (left.len != right.len) {
		return false;
	}
	if (left.len == 0) {
		return true;
	}

	return memcmp(left.chars, right.chars, left.len) == 0;
}

String string_slice(String str, size_t start, size_t end) {
	assert(start <= str.len);
	assert(end <= str.len);
	assert(start <= end);

	if (start == end) {
		return STRING_NULL;
	}

	return String{end - start, str.chars + start};
}

#define FNV_PRIME_32        16777619
#define FNV_OFFSET_BASIS_32 2166136261

uint32_t string_digest_32(String str) {
	uint32_t result = FNV_OFFSET_BASIS_32;

	for (size_t i = 0; i < str.len; ++i) {
		result ^= (uint32_t)str.chars[i];
		result *= FNV_PRIME_32;
	}

	return result;
}

