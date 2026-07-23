#include <fstream>
#include <iostream>
#include <vector>

static bool write_resources_header(std::ostream &out, const char *identifier, char **resources, int resource_count) {
	std::vector<std::size_t> resource_sizes;
	resource_sizes.reserve(resource_count);

	for (int i = 0; i < resource_count; ++i) {
		const char *resource_name = resources[i];
		std::ifstream resource{resource_name, std::ios::binary};
		if (!resource.is_open()) {
			std::cerr << "failed to open resource " << resource_name << '\n';
			return false;
		}

		out << "static const char " << identifier << "_data_" << i << "[] = {";

		char buf[8192];
		std::size_t total = 0;

		while (!resource.eof()) {
			resource.read(buf, sizeof buf);
			for (std::size_t i = 0; i < resource.gcount(); ++i) {
				out << int(buf[i]) << ',';
			}
			total += resource.gcount();
		}

		out << "};";
		resource_sizes.push_back(total);

		if (out.bad()) {
			std::cerr << "error copying resource data to header\n";
			return false;
		}
	}

	out << "static const auto " << identifier << " = std::to_array<Resource>({";
	for (int i = 0; i < resource_count; ++i) {
		out << "{\"" << resources[i] << "\", {" << identifier << "_data_" << i << "," << resource_sizes[i] << "}},";
	}
	out << "});";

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

	bool success = write_resources_header(out, identifier, argv + 2, argc - 2);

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
