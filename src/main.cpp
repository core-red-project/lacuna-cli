#include <cstdio>
#include <exception>

#include "cli/cli.hpp"

int main(int argc, char** argv) {
    try {
        return lacuna::cli::run_cli(argc, argv);
    } catch (const std::exception& e) {
        (void)std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    } catch (...) {
        (void)std::fputs("error: unknown fatal error\n", stderr);
        return 1;
    }
}
