#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <optional>

#include "result.hpp"

namespace seq::misc {
struct INIReader {
	std::string_view src;
	std::size_t cursor = 0;
	std::string_view current_section;
	
	INIReader(std::string_view src): src(src) {}
	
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
	
	Result<Entry, Error> next();
	
private:
	bool skip_whitespace();
	
	bool skip_comment();
	
	Result<bool, Error> process_section();
	
	Result<std::string, Error> read_quoted_string();
	
	bool at_end() const;
};
} // namespace seq::misc