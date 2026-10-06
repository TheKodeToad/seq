#include <iostream>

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
	
	assert(false && "Missing message for INIReader::Error");
}
	
Result<INIReader::Entry, INIReader::Error> INIReader::next() {
	using enum Error;

	while (true) {
		if (skip_whitespace()) {
			continue;
		}
		if (skip_comment()) {
			continue;
		}
		auto section_result = process_section();
		if (!section_result.is_ok()) {
			return err(section_result.error());
		}
		if (section_result.value()) {
			continue;
		}
		break;
	}

	if (at_end()) {
		return err(eof);
	}
	
	std::size_t entry_sep = src.find('=', cursor);
	if (entry_sep == std::string_view::npos) {
		return err(entry_missing_value);
	}
	
	std::string_view key{src.begin() + cursor, src.begin() + entry_sep};
	if (key.empty()) {
		return err(empty_key);
	}
	if (key.find('\n') != std::string_view::npos) {
		return err(entry_missing_value);
	}
	
	cursor = entry_sep + 1;
	skip_whitespace();
	
	if (at_end()) {
		return Entry{key, ""};
	}
	
	if (src[cursor] == '"') {
		++cursor;

		auto str_result = read_quoted_string();
		if (!str_result.is_ok()) {
			return err(str_result.error());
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

Result<bool, INIReader::Error> INIReader::process_section() {
	using enum Error;
	
	if (at_end() || src[cursor] != '[') {
		return false;
	}

	// parse section header
	std::size_t end = src.find(']', cursor + 1);
	if (end == std::string_view::npos) {
		return err(unclosed_section_header);
	}
	std::string_view section_name = std::string_view{src.begin() + cursor + 1, src.begin() + end};
	if (section_name.empty()) {
		return err(empty_section_name);
	}
	if (section_name.find('\n') != std::string_view::npos) {
		return err(section_name_contains_newline);
	}
	current_section = section_name;

	cursor = end + 1;
	return true;
}

Result<std::string, INIReader::Error> INIReader::read_quoted_string() {
	using enum Error;

	if (at_end()) {
		return err(missing_end_quote);
	}
		
	std::string result;
	while (src[cursor] != '"') {
		if (src[cursor] == '\\') {
			++cursor;
			if (at_end()) {
				return err(invalid_escape_sequence);
			}

			switch (src[cursor]) {
			case '\\':
			case '\'':
			case '"':
			case '#':
			case '=':
			case ';':
				result += src[cursor];
				break;
			case '0':
				result += '\0';
				break;
			case 'r':
				result += '\r';
				break;
			case 'n':
				result += '\n';
				break;
			case 'a':
				result += '\a';
				break;
			case 'b':
				result += '\b';
				break;
			case 't':
				result += '\t';
				break;
			default:
				return err(invalid_escape_sequence);
			}
		} else if (src[cursor] == '\n') {
			return err(quoted_value_contains_newline);
		} else {
			result += src[cursor];
		}
		
		++cursor;
		if (at_end()) {
			return err(missing_end_quote);
		}
	}
	++cursor;
	
	return result;
}

bool INIReader::at_end() const {
	return cursor >= src.size();
}
} // namespace seq::misc
