#pragma once

#include <fstream>
#include <vector>

#include "src/core/sound.hpp"

namespace seq::editor {
class Project;

std::vector<SampleInt> export_samples(const Project &project, int samples_per_sec);

bool export_wav(std::ofstream &out, const Project &project, int samples_per_sec);
} // namespace seq::editor