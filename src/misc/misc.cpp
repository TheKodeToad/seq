#include <cmath>

#include "misc.hpp"

namespace seq::misc {
double step_anim(double current, double target, double delta) {
	// https://stackoverflow.com/a/2666355
	double factor = std::pow(.75, delta * 60);
	return ((current - target) * factor) + target;
}
} // namespace seq::misc
