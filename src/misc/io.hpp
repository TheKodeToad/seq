#pragma once

#include <bit>
#include <cstdint>
#include <istream>
#include <optional>
#include <ostream>
#include <span>

#include <tl/expected.hpp>

namespace seq::misc {
template <std::streamsize N>
[[nodiscard]]
static std::optional<std::array<char, N>> read_n(std::istream &in) {
	std::array<char, N> result{};
	in.read(result.data(), result.size());
	if (in.fail()) {
		return std::nullopt;
	}
	return result;
}

template <typename T>
[[nodiscard]]
static std::optional<T> read_little_endian(std::istream &in) {
	if constexpr (std::endian::native == std::endian::little) {
		// TODO: check whether this is actually safe
		T result;
		in.read(reinterpret_cast<char *>(&result), sizeof result);
		if (in.fail()) {
			return std::nullopt;
		}
		return result;

	} else {
		auto read = read_n<sizeof(T)>(in);
		if (!read.has_value()) {
			return std::nullopt;
		}

		T result = 0;
		for (std::size_t i = 0; i < read.value().size(); ++i) {
			result |= T(read.value()[i]) << i * 8;
		}
		return result;
	}
}

[[nodiscard]]
static std::optional<bool> read_little_endian(std::istream &in) {
	auto result = read_little_endian<std::uint8_t>(in);
	if (!result.has_value()) {
		return result;
	}

	// NOTE: avoiding weird behaviour when reading into a bool var (such as it no longer containing 0 or 1)
	return result.value();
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
