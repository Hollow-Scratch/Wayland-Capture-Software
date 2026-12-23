#include "Application.hpp"
#include <cstdio>
#include <cstdlib>
#include <exception>

int main(void)
try {
	WCS::Application App;
	App.Run();

	return EXIT_SUCCESS;
} catch (const std::exception &e) {
	std::fprintf(stderr, "Fatal error: %s\n", e.what());
	return EXIT_FAILURE;
} catch (...) {
	std::fprintf(stderr, "Unknown fatal error\n");
	return EXIT_FAILURE;
}
