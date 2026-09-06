#pragma once

#include <bit>
#include <istream>
#include <ostream>
#include <span>

#include "misc.hpp"
#include "result.hpp"

namespace seq::misc {
template <std::streamsize N>
[[nodiscard]]
static Result<std::array<char, N>, Unit> read_n(std::istream &in) {
	std::array<char, N> result{};
	in.read(result.data(), result.size());
	if (in.fail()) {
		return misc::err(misc::Unit{});
	}
	return result;
}

template <typename T>
[[nodiscard]]
static misc::Result<T, misc::Unit> read_little_endian(std::istream &in) {
	if constexpr (std::endian::native == std::endian::little) {
		// TODO: check whether this is actually safe
		T result;
		in.read(reinterpret_cast<char *>(&result), sizeof result);
		if (in.fail()) {
			return misc::err(misc::Unit{});
		}
		return result;

	} else {
		auto read = read_n<sizeof(T)>(in);
		if (!read.is_ok()) {
			return misc::err(misc::Unit{});
		}

		T result = 0;
		for (std::size_t i = 0; i < read.value().size(); ++i) {
			result |= T(read.value()[i]) << i * 8;
		}
		return result;
	}
}

[[nodiscard]]
bool write(std::ostream &out, std::span<const char> chars);

template <typename T>
[[nodiscard]]
bool write_little_endian(std::ostream &out, T value) {
	if constexpr (std::endian::native == std::endian::little) {
		out.write(reinterpret_cast<char *>(&value), sizeof value);
		return !out.fail();
	} else {
		std::array<char, sizeof(T)> buf;

		for (std::size_t i = 0; i < buf.size(); ++i) {
			buf[i] = value & (T(0xFF) << i * 8);
		}

		return write(out, std::span{buf});
	}
}
} // namespace seq::misc