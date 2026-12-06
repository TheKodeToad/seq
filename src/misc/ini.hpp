#pragma once

#include <cstddef>
#include <iosfwd>
#include <string>
#include <string_view>

#include <tl/expected.hpp>

namespace seq::misc {
struct INIReader {
	std::string_view src;
	std::size_t cursor = 0;
	std::string_view current_section;

	INIReader(std::string_view src) : src(src) {}

	struct Entry {
		std::string_view key;
		std::string value;
	};

	enum class Error {
		eof,
		unclosed_section_header,
		empty_section_name,
		section_name_contains_newline,
		empty_key,
		entry_missing_value,
		invalid_escape_sequence,
		missing_end_quote,
		quoted_value_contains_newline,
	};

	static std::string_view error_msg(Error err);

	tl::expected<Entry, Error> next();

private:
	bool skip_whitespace();

	bool skip_comment();

	tl::expected<bool, Error> process_section();

	tl::expected<std::string, Error> read_quoted_string();

	bool at_end() const;
};

struct INIString {
	std::string_view s;
};

struct INIStringQuoted {
	std::string_view s;
};

void write_ini_string(std::ostream &out, std::string_view str, bool quoted);

inline std::ostream &operator<<(std::ostream &out, INIString str) {
	write_ini_string(out, str.s, false);
	return out;
}

inline std::ostream &operator<<(std::ostream &out, INIStringQuoted str) {
	write_ini_string(out, str.s, true);
	return out;
}
} // namespace seq::misc
