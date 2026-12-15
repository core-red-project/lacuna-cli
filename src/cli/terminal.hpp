/**
 * @file terminal.hpp
 * @brief ANSI terminal styling, byte formatting, Levenshtein suggestions, and JSON escaping.
 */
#pragma once

#include <cstdint>
#include <iostream>
#include <span>
#include <string>
#include <string_view>

namespace lacuna::cli::terminal {

/**
 * @brief Explicitly disables or enables ANSI color output (e.g. via `--no-color`).
 * @param disabled When true, all color helpers emit plain text.
 */
void set_color_disabled(bool disabled);

/**
 * @brief Checks if ANSI color codes should be emitted for @p os.
 *
 * Respects `--no-color`, `NO_COLOR`, `CLICOLOR_FORCE`, `TERM=dumb`, and TTY status.
 * @param os Target output stream to inspect.
 * @return true if ANSI escape sequences should be emitted.
 */
[[nodiscard]] bool is_color_enabled(const std::ostream& os = std::cout);

/** @brief Returns the ANSI reset sequence when color is enabled, or an empty string. */
[[nodiscard]] std::string reset();
/** @brief Wraps @p text in bold ANSI styling when color is enabled. */
[[nodiscard]] std::string bold(std::string_view text);
/** @brief Wraps @p text in dim ANSI styling when color is enabled. */
[[nodiscard]] std::string dim(std::string_view text);
/** @brief Wraps @p text in red ANSI foreground when color is enabled. */
[[nodiscard]] std::string red(std::string_view text);
/** @brief Wraps @p text in green ANSI foreground when color is enabled. */
[[nodiscard]] std::string green(std::string_view text);
/** @brief Wraps @p text in yellow ANSI foreground when color is enabled. */
[[nodiscard]] std::string yellow(std::string_view text);
/** @brief Wraps @p text in blue ANSI foreground when color is enabled. */
[[nodiscard]] std::string blue(std::string_view text);
/** @brief Wraps @p text in magenta ANSI foreground when color is enabled. */
[[nodiscard]] std::string magenta(std::string_view text);
/** @brief Wraps @p text in cyan ANSI foreground when color is enabled. */
[[nodiscard]] std::string cyan(std::string_view text);
/** @brief Wraps @p text in gray ANSI foreground when color is enabled. */
[[nodiscard]] std::string gray(std::string_view text);

/** @brief Returns a green checkmark icon (`✔`) or ASCII fallback (`[ok]`). */
[[nodiscard]] std::string icon_success();
/** @brief Returns a red error icon (`✖`) or ASCII fallback (`[x]`). */
[[nodiscard]] std::string icon_error();
/** @brief Returns a cyan info icon (`ℹ`) or ASCII fallback (`[i]`). */
[[nodiscard]] std::string icon_info();
/** @brief Returns a magenta sparkle icon (`✦`) or ASCII fallback (`*`). */
[[nodiscard]] std::string icon_sparkle();

/**
 * @brief Formats raw bytes into a human-readable unit string (e.g. `"1.42 KB"`, `"250 B"`).
 * @param bytes Byte count to format.
 * @return Formatted string with unit suffix.
 */
[[nodiscard]] std::string format_bytes(uint64_t bytes);

/**
 * @brief Computes Levenshtein edit distance between @p s1 and @p s2.
 * @param s1 First string.
 * @param s2 Second string.
 * @return Minimum single-character edits required to transform @p s1 into @p s2.
 */
[[nodiscard]] size_t levenshtein_distance(std::string_view s1, std::string_view s2);

/**
 * @brief Finds the closest matching candidate within an edit-distance threshold.
 * @param input User-supplied command or option name.
 * @param candidates Valid candidate names to compare against.
 * @return Closest candidate string, or empty string if no close match exists.
 */
[[nodiscard]] std::string find_suggestion(std::string_view input,
                                          std::span<const std::string_view> candidates);

/**
 * @brief Escapes @p text for safe embedding inside a JSON string literal.
 * @param text Raw string to escape.
 * @return JSON-safe string without surrounding quotes.
 */
[[nodiscard]] std::string escape_json(std::string_view text);

} // namespace lacuna::cli::terminal
