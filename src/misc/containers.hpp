#pragma once

#define DynArray(T)                \
	struct {                   \
		T *items;          \
		size_t count, cap; \
	}

#define DYN_ARRAY_GROW(arr)                                                                                                 \
	do {                                                                                                                \
		if ((arr)->cap < (arr)->count) {                                                                            \
			if ((arr)->cap == 0) {                                                                              \
				(arr)->cap = 4096;                                                                          \
			}                                                                                                   \
                                                                                                                            \
			while ((arr)->cap < (arr)->count) {                                                                 \
				(arr)->cap *= 1.6;                                                                          \
			}                                                                                                   \
                                                                                                                            \
			(arr)->items = (decltype((arr)->items))realloc((arr)->items, (arr)->cap * sizeof(arr)->items[0]); \
		}                                                                                                           \
	} while (0)

#define DYN_ARRAY_PUSH(arr, ...)                                \
	do {                                                    \
		++(arr)->count;                                 \
		DYN_ARRAY_GROW(arr);                            \
		(arr)->items[(arr)->count - 1] = (__VA_ARGS__); \
	} while (0)
