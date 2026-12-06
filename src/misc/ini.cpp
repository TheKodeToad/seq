#include <array>
#include <cassert>
#include <iostream>

#include <fmt/format.h>

#include "ini.hpp"

namespace seq::misc {
std::string_view INIReader::error_msg(Error err) {
	using enum Error;

	switch (err) {
	case eof:
		return "reached end of file";
	case unclosed_section_header:
		return "unclosed section header";
	case empty_section_name:
		return "empty section name";
	case section_name_contains_newline:
		return "section name includes newline character";
	case empty_key:
		return "empty key";
	case entry_missing_value:
		return "entry missing value";
	case invalid_escape_sequence:
		return "invalid escape sequence";
	case missing_end_quote:
		return "missing end quote";
	case quoted_value_contains_newline:
		return "quoted value includes newline character";
	}

	assert(false && "invalid Error encountered");
}

tl::expected<INIReader::Entry, INIReader::Error> INIReader::next() {
	using enum Error;

	while (true) {
		if (skip_whitespace()) {
			continue;
		}
		if (skip_comment()) {
			continue;
		}
		auto section_result = process_section();
		if (!section_result.has_value()) {
			return tl::unexpected(section_result.error());
		}
		if (section_result.value()) {
			continue;
		}
		break;
	}

	if (at_end()) {
		return tl::unexpected(eof);
	}

	std::size_t entry_sep = src.find('=', cursor);
	if (entry_sep == std::string_view::npos) {
		return tl::unexpected(entry_missing_value);
	}

	std::string_view key{src.begin() + cursor, src.begin() + entry_sep};
	if (key.empty()) {
		return tl::unexpected(empty_key);
	}
	if (key.find('\n') != std::string_view::npos) {
		return tl::unexpected(entry_missing_value);
	}

	cursor = entry_sep + 1;
	skip_whitespace();

	if (at_end()) {
		return Entry{key, ""};
	}

	if (src[cursor] == '"') {
		++cursor;

		auto str_result = read_quoted_string();
		if (!str_result.has_value()) {
			return tl::unexpected(str_result.error());
		}
		return Entry{key, str_result.value()};
	} else {
		std::size_t value_end = src.find('\n', entry_sep + 1);
		if (value_end < cursor) {
			return Entry{key, ""};
		}
		if (value_end == std::string_view::npos) {
			value_end = src.size();
		}

		std::string_view value{src.begin() + cursor, src.begin() + value_end};
		if (value.back() == '\r') {
			value = value.substr(0, value.size() - 1);
		}

		cursor = value_end;
		return Entry{key, std::string{value}};
	}
}

bool INIReader::skip_whitespace() {
	auto is_whitespace = [](char ch) {
		return ch == ' ' || ch == '\t' || ch == '\v' || ch == '\r' || ch == '\n';
	};

	if (at_end() || !is_whitespace(src[cursor])) {
		return false;
	}

	while (!at_end() && is_whitespace(src[cursor])) {
		++cursor;
	}

	return true;
}

bool INIReader::skip_comment() {
	if (at_end()) {
		return false;
	}

	if (src[cursor] != ';' && src[cursor] != '#') {
		return false;
	}

	std::size_t end = src.find('\n', cursor + 1);
	if (end == std::string_view::npos) {
		cursor = src.size();
	} else {
		cursor = end;
	}

	return true;
}

tl::expected<bool, INIReader::Error> INIReader::process_section() {
	using enum Error;

	if (at_end() || src[cursor] != '[') {
		return false;
	}

	// parse section header
	std::size_t end = src.find(']', cursor + 1);
	if (end == std::string_view::npos) {
		return tl::unexpected(unclosed_section_header);
	}
	std::string_view section_name = std::string_view{src.begin() + cursor + 1, src.begin() + end};
	if (section_name.empty()) {
		return tl::unexpected(empty_section_name);
	}
	if (section_name.find('\n') != std::string_view::npos) {
		return tl::unexpected(section_name_contains_newline);
	}
	current_section = section_name;

	cursor = end + 1;
	return true;
}

struct Escape {
	char src;
	char dst;
	bool required;
};

const auto escapes = std::to_array<Escape>({
	{'\\', '\\', true},
	{'\'', '\'', true},
	{'"', '"', true},
	{'#', '#', false},
	{'=', '=', false},
	{';', ';', false},
	{'0', '\0', true},
	{'r', '\r', true},
	{'n', '\n', true},
	{'a', '\a', true},
	{'b', '\b', true},
	{'t', '\t', true},
});

tl::expected<std::string, INIReader::Error> INIReader::read_quoted_string() {
	using enum Error;

	if (at_end()) {
		return tl::unexpected(missing_end_quote);
	}

	std::string result;
	while (!at_end() && src[cursor] != '"') {
		if (src[cursor] == '\n') {
			return tl::unexpected(quoted_value_contains_newline);
		} else if (src[cursor] != '\\') {
			result += src[cursor];
			++cursor;
			continue;
		}

		++cursor;
		if (at_end()) {
			return tl::unexpected(invalid_escape_sequence);
		}

		bool found_mapping = false;
		for (auto mapping : escapes) {
			if (src[cursor] == mapping.src) {
				found_mapping = true;
				result += mapping.dst;
				break;
			}
		}
		if (!found_mapping) {
			return tl::unexpected(invalid_escape_sequence);
		}
		++cursor;
	}
	if (at_end()) {
		return tl::unexpected(missing_end_quote);
	}
	++cursor;

	return result;
}

bool INIReader::at_end() const {
	return cursor >= src.size();
}

void write_ini_string(std::ostream &out, std::string_view str, bool quoted) {
	bool needs_quote = quoted;
	if (!needs_quote) {
		for (char ch : str) {
			if (ch == '\n' || ch == '\t' || ch == '\a' || ch == '\b') {
				needs_quote = true;
				break;
			}
		}
	}

	if (needs_quote) {
		out << '"';
	}

	for (char ch : str) {
		bool found_mapping = false;
		for (auto mapping : escapes) {
			if (ch == mapping.dst) {
				found_mapping = true;
				out << '\\' << mapping.src;
				break;
			}
		}
		if (!found_mapping) {
			out << ch;
		}
	}

	if (needs_quote) {
		out << '"';
	}
}
} // namespace seq::misc
