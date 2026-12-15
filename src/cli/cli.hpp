/**
 * @file cli.hpp
 * @brief Command-line interface entry point and argument router for Lacuna.
 */
#pragma once

namespace lacuna::cli {

/**
 * @brief Executes the Lacuna CLI application with the provided argument vector.
 * @param argc Argument count.
 * @param argv Argument vector.
 * @return Process exit code (`0` success, `1` runtime error, `2` usage error).
 */
[[nodiscard]] int run_cli(int argc, char** argv);

} // namespace lacuna::cli
