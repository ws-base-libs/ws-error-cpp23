# ws-error-cpp23

Header-only C++23 typed error and `std::expected`-based result primitives with zero external runtime dependencies.

## Why `Error<Code>`

A bare error enum answers *what* failed and nothing else. When the same code can be raised from several call sites — `kNotFound` from a config loader, a cache lookup, or a storage backend — the caller cannot tell which site failed or what each layer observed as the error propagated outward.

`Error<Code>` pairs a strongly-typed scoped enum with three structured detail fields:

| Field | Type | Purpose |
|---|---|---|
| `code` | `Code` (`enum class`) | What failed. Constrained via `ErrorCode<Code>` (`std::is_scoped_enum_v<Code>`) so unrelated error domains cannot be compared by accident. |
| `message` | `std::optional<std::string>` | Why, in human terms. Optional when the code itself is self-explanatory. |
| `source` | `std::optional<std::string>` | Where — `file:line (function)` via `std::source_location`, or a logical site such as `Storage::read`. |
| `context` | `std::vector<std::string>` | Ordered chain of observations attached as the error travels outward (e.g. paths tried, request IDs, rejected keys). Empty by default. |

Each layer defines its own scoped enum and reuses the same `Error<Code>` and `Result<T, Code>` contract:

```cpp
enum class StorageErrorCode { kNotFound, kPermissionDenied, kTimeout };
using StorageError = ws::Error<StorageErrorCode>;
```

## Public Header & Targets

- **Header:** `#include <ws/error/error.h>`
- **CMake Targets:** `ws-error-cpp23` (`INTERFACE`) and alias `ws::error`
- **C++ Standard:** C++23 (`cxx_std_23`)
- **Dependencies:** C++23 standard library only (`<expected>`, `<optional>`, `<source_location>`, `<string>`, `<string_view>`, `<type_traits>`, `<utility>`, `<vector>`). Catch2 v3 is used only for standalone host unit tests.

## Core Types & Helpers

Defined in `namespace ws::core::error` and re-exported in `namespace ws`:

- `ErrorCode<Code>` — concept constraining `Code` to scoped enums (`enum class`).
- `Error<Code>` — aggregate struct `{ Code code{}; std::optional<std::string> message = std::nullopt; std::optional<std::string> source = std::nullopt; std::vector<std::string> context{}; }` with defaulted `constexpr operator==`.
- `Result<T, Code>` — alias for `std::expected<T, Error<Code>>` (supports `T = void`).
- `make_error(code, message = std::nullopt, source = std::nullopt, context = {})` — constructs `Error<Code>`. `source` accepts string-like values or `std::source_location`.
- `make_error_at(code, message = std::nullopt, location = std::source_location::current())` and `make_error_at(code, message, context, location = std::source_location::current())` — constructs `Error<Code>` with `source` populated from `std::source_location`.
- `unexpected_error(...)` / `unexpected_error_at(...)` — constructs `std::unexpected<Error<Code>>` directly for returning failures from `Result<T, Code>` functions.
- `with_context(error, entry)` / `with_context(error, entries)` — returns a copy/moved `Error<Code>` with non-empty context observation(s) appended.
- `append_context(error, entry)` — appends a non-empty context observation to `error.context` in place.
- `format_source_location(location = std::source_location::current())` — formats `file:line (function)`.
- `format_error(error, code_to_string)` — renders `<code>[: <message>][ [<source>]][ | context: <c1>; <c2>]`. When `error.context` has no non-empty entries, output is `<code>[: <message>][ [<source>]]`.

## Empty-String Handling

- `make_error(code, "")` sets `message` to an engaged `std::optional<std::string>` containing `""` (`message.has_value() == true`, `message->empty() == true`), whereas `make_error(code, std::nullopt)` or `make_error(code, static_cast<const char*>(nullptr))` leaves `message` disengaged (`std::nullopt`). The same rule applies to `source`.
- `with_context` and `append_context` ignore empty strings (`""`) so blank observations do not pollute the context chain.
- `format_error` omits empty `message`, empty `source`, and empty `context` entries when formatting.

## Consuming via CMake

`WS_ERROR_BUILD_TESTS` defaults to `ON` when `ws-error-cpp23` is configured as the top-level project and `OFF` when consumed as a subproject.

### `add_subdirectory`

```cmake
add_subdirectory(external/ws-error-cpp23)
target_link_libraries(your_target PRIVATE ws::error)
```

### `FetchContent`

```cmake
include(FetchContent)
FetchContent_Declare(
  ws_error_cpp23
  GIT_REPOSITORY https://github.com/ws-base-libs/ws-error-cpp23.git
  GIT_TAG v0.2.0
)
FetchContent_MakeAvailable(ws_error_cpp23)

target_link_libraries(your_target PRIVATE ws::error)
```

## Usage Examples

### `Result<T, Code>`, `Result<void, Code>`, and `make_error_at`

```cpp
#include <ws/error/error.h>

#include <string>
#include <string_view>

enum class ConfigErrorCode { kEmpty, kInvalidPort, kMissingFile };

constexpr std::string_view to_string(ConfigErrorCode code) noexcept {
  switch (code) {
    case ConfigErrorCode::kEmpty:
      return "kEmpty";
    case ConfigErrorCode::kInvalidPort:
      return "kInvalidPort";
    case ConfigErrorCode::kMissingFile:
      return "kMissingFile";
  }
  return "kUnknown";
}

ws::Result<void, ConfigErrorCode> validate_non_empty(std::string_view value) {
  if (value.empty()) {
    return ws::unexpected_error_at(ConfigErrorCode::kEmpty, "value must not be empty");
  }
  return {};
}

ws::Result<int, ConfigErrorCode> parse_port(std::string_view text) {
  if (auto ok = validate_non_empty(text); !ok) {
    return ws::unexpected_error(ws::with_context(std::move(ok.error()), "field=port"));
  }
  if (text == "0") {
    auto err = ws::make_error_at(ConfigErrorCode::kInvalidPort, "port must be positive");
    return ws::unexpected_error(ws::with_context(std::move(err), "raw=0"));
  }
  return 8080;
}
```

### Chaining Context Across Layers & `format_error`

```cpp
ws::Result<int, ConfigErrorCode> load_service_port(std::string_view path, std::string_view raw) {
  return parse_port(raw).transform_error([path](ws::Error<ConfigErrorCode> err) {
    ws::append_context(err, "config=" + std::string(path));
    return err;
  });
}

void log_if_failed(const ws::Result<int, ConfigErrorCode>& result) {
  if (!result) {
    // Example output:
    //   "kEmpty: value must not be empty [config.cpp:20 (validate_non_empty)] | context: field=port; config=/etc/service.toml"
    const std::string text = ws::format_error(result.error(), to_string);
    (void)text;
  }
}
```

## Standalone Build & Test

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Available presets: `debug`, `release`, `asan`, `tsan`, `clang-debug`, `wasm`.
