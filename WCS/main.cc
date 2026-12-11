#include <cstdio>
#include <cstdlib>
#include <exception>
#include <print>

int main() try {
  std::println("Hello world");
  return EXIT_SUCCESS;
} catch (const std::exception &e) {
  std::fprintf(stderr, "Fatal error: %s\n", e.what());
  return EXIT_FAILURE;
} catch (...) {
  std::fprintf(stderr, "Unknown fatal error\n");
  return EXIT_FAILURE;
}
