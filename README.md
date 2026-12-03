# ws-error-cpp23

Header-only C++23 typed error and `std::expected`-based result primitives with zero external runtime dependencies.

## Public Header & Targets

- **Header:** `#include <ws/error/error.h>`
- **CMake Targets:** `ws-error-cpp23` (`INTERFACE`) and alias `ws::error`
- **C++ Standard:** C++23 (`cxx_std_23`)
- **Dependencies:** C++23 standard library only (`<expected>`, `<optional>`, `<source_location>`, `<string>`, `<string_view>`, `<type_traits>`, `<utility>`). Catch2 v3 is used only for standalone host unit tests.

## Core Types & Helpers

Namespace `ws::core::error` (re-exported in `namespace ws`):

- `ErrorCode<Code>` — concept constraining `Code` to scoped enums (`enum class`).
- `Error<Code>` — aggregate struct `{ Code code; std::optional<std::string> message; std::optional<std::string> source; }` with defaulted `constexpr operator==`.
- `Result<T, Code>` — alias for `std::expected<T, Error<Code>>` (supports `T = void`).
- `make_error(code, message = std::nullopt, source = std::nullopt)` / `make_error_at(code, message = std::nullopt, location = std::source_location::current())`
- `unexpected_error(...)` / `unexpected_error_at(...)` — construct `std::unexpected<Error<Code>>` directly for `Result<T, Code>` returns.
- `format_source_location(location = std::source_location::current())` — formats `file:line (function)`.
- `format_error(error, code_to_string)` — renders `<code>[: <message>][ [<source>]]`.

## Usage

```cpp
#include <ws/error/error.h>

enum class ParseError { kEmpty, kInvalidSyntax };

ws::Result<int, ParseError> parse_port(std::string_view text) {
  if (text.empty()) {
    return ws::unexpected_error_at(ParseError::kEmpty, "port string is empty");
  }
  return 8080;
}
```

## Standalone Build & Test

`WS_ERROR_BUILD_TESTS` defaults to `ON` when configured as the top-level CMake project and `OFF` when consumed via `add_subdirectory` or `FetchContent`.

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Available presets: `debug`, `release`, `asan`, `tsan`, `clang-debug`, `wasm`.
