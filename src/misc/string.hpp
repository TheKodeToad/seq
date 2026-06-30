#pragma once

#include <stddef.h>
#include <stdint.h>

// String represents a range of characters in memory.
// chars[len] is not guaranteed to be a null terminator, or even legal to access.
// For documentation purposes, the ZString type can be used to indicate a consistent null terminator.
typedef struct String {
	size_t len;
	char *chars;
} String;

// ZString represents a String where chars[len] == '\0', for documentation purposes.
typedef String ZString;

// clang-format off
#define STRING_LITERAL(literal) ZString{sizeof (literal "") - 1, (char *)(literal "")}
#define STRING_NULL             String{0, NULL}
// clang-format on

ZString string_alloc_fmt(const char *fmt, ...);

String string_alloc_clone(String str);

bool string_equal(String left, String right);

#define STRING_EQUAL_LITERAL(left, literal) string_equal((left), STRING_LITERAL(literal))

String string_slice(String str, size_t start, size_t end);

uint32_t string_digest_32(String str);
