#include <array>
#include <cstring>
#include <fstream>
#include <iostream>
#include <span>
#include <vector>

static std::string without_ext(std::string_view str) {
	std::size_t end = str.find('.');
	if (end == std::string_view::npos) {
		end = str.size();
	}

	return std::string{str.substr(0, end)};
}

static bool write_resources_header(std::ostream &out, const char *identifier, std::span<char *> resources) {
	std::vector<std::size_t> resource_sizes;
	resource_sizes.reserve(resources.size());

	for (std::size_t i = 0; i < resources.size(); ++i) {
		const char *resource_name = resources[i];
		std::ifstream resource{resource_name, std::ios::binary};
		if (!resource.is_open()) {
			std::cerr << "failed to open resource " << resource_name << '\n';
			return false;
		}

		out << "static const char " << identifier << "_data_" << i << "[] = {";

		std::array<char, 8192> buf{};
		std::size_t total = 0;

		while (!resource.eof()) {
			resource.read(buf.data(), sizeof buf);
			for (std::size_t i = 0; i < resource.gcount(); ++i) {
				out << int(buf[i]) << ',';
			}
			total += resource.gcount();
		}

		out << "};\n";
		resource_sizes.push_back(total);

		if (out.bad()) {
			std::cerr << "error copying resource data to header\n";
			return false;
		}
	}

	out << "static const auto " << identifier << " = []{\n";
	out << "std::array<ResourceData, " << resources.size() << "> result{};\n";
	for (std::size_t i = 0; i < resources.size(); ++i) {
		out << "result[std::size_t(Resource::" << without_ext(resources[i]) << ")] = {\"" << resources[i] << "\", {" << identifier << "_data_" << i << "," << resource_sizes[i] << "}};\n";
	}
	out << "return result;\n";
	out << "}();\n";

	if (out.bad()) {
		std::cerr << "error writing resource array to header\n";
		return false;
	}

	return true;
}

int main(int argc, char **argv) {
	--argc;
	++argv;

	if (argc < 2) {
		std::cerr << "usage: <output> <identifier> <resource>...\n";
		return EXIT_FAILURE;
	}

	const char *out_filename = argv[0];
	const char *identifier = argv[1];

	std::ofstream out{out_filename};
	if (!out.is_open()) {
		std::cerr << "failed to open output file " << out_filename << '\n';
		return EXIT_FAILURE;
	}

	bool success = write_resources_header(out, identifier, std::span{argv + 2, std::size_t(argc - 2)});

	// NOTE: we're only bothering to close this file to make sure everything is written
	out.clear(out.rdstate() & ~std::ios::failbit);
	out.close();
	if (out.fail()) {
		std::cerr << "failed to close output file " << out_filename;
		return EXIT_FAILURE;
	}

	if (!success) {
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
