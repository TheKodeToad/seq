#pragma once

#include <stddef.h>

#include "src/misc/string.hpp"

struct Resource {
	ZString name;
	String data;
};

extern const Resource editor_resources[];
extern size_t editor_resources_count;
