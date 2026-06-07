#include <fstream>
#include <iostream>

static bool write_resource_bundle(std::ostream &out, char **resources, int resource_count) {
	for (int i = 0; i < resource_count; ++i) {
		const char *resource_name = resources[i];
		std::ifstream resource{resource_name};
		if (!resource.is_open()) {
			std::cerr << "failed to open resource " << resource_name << '\n';
			return false;
		}

		out << '{';
		out << '"' << resource_name << '"';
		out << ',';

		char buf[8192];
		size_t total = 0;

		out << '{';
		while (!resource.eof()) {
			resource.read(buf, sizeof buf);
			for (size_t i = 0; i < resource.gcount(); ++i) {
				out << int(buf[i]) << ',';
			}
		}

		out << '}';

		out << '}';

		if (out.bad()) {
			std::cerr << "error copying resource data to bundle\n";
			return false;
		}
	}

	return true;
}

int main(int argc, char **argv) {
	--argc;
	++argv;

	if (argc < 2) {
		fprintf(stderr, "usage: <output> <resource>...\n");
		return EXIT_FAILURE;
	}

	const char *out_filename = argv[0];

	std::ofstream out{out_filename};
	if (!out.is_open()) {
		std::cerr << "failed to open output file " << out_filename << '\n';
		return EXIT_FAILURE;
	}

	bool success = write_resource_bundle(out, &argv[1], argc - 1);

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
