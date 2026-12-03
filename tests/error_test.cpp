#include <ws/error/error.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#ifndef WS_ERROR_COMPILE_CHECK_ONLY
#include <catch2/catch_test_macros.hpp>
#endif

namespace ws_error_test {

enum class SampleCode : std::uint8_t {
  kInvalidArgument,
  kNotFound,
  kIoFailure,
  kTimeout,
};

enum class OtherCode : std::uint8_t {
  kMappedFailure,
};

enum UnscopedCode : std::uint8_t {
  kUnscopedValue = 0,
};

struct NotAnEnum {
  int value = 0;
};

constexpr std::string_view to_string(SampleCode code) noexcept {
  switch (code) {
    case SampleCode::kInvalidArgument:
      return "kInvalidArgument";
    case SampleCode::kNotFound:
      return "kNotFound";
    case SampleCode::kIoFailure:
      return "kIoFailure";
    case SampleCode::kTimeout:
      return "kTimeout";
  }
  return "kUnknown";
}

// Compile-time contract and concept constraint checks.
static_assert(ws::ErrorCode<SampleCode>);
static_assert(ws::ErrorCode<OtherCode>);
static_assert(!ws::ErrorCode<int>);
static_assert(!ws::ErrorCode<std::string>);
static_assert(!ws::ErrorCode<UnscopedCode>);
static_assert(!ws::ErrorCode<NotAnEnum>);

template <typename T>
concept CanInstantiateError = requires { typename ws::Error<T>; };

template <typename T, typename Code>
concept CanInstantiateResult = requires { typename ws::Result<T, Code>; };

static_assert(CanInstantiateError<SampleCode>);
static_assert(!CanInstantiateError<int>);
static_assert(!CanInstantiateError<UnscopedCode>);
static_assert(!CanInstantiateError<NotAnEnum>);

static_assert(CanInstantiateResult<int, SampleCode>);
static_assert(CanInstantiateResult<void, SampleCode>);
static_assert(!CanInstantiateResult<int, int>);
static_assert(!CanInstantiateResult<void, UnscopedCode>);

static_assert(std::is_same_v<ws::Error<SampleCode>, ws::core::error::Error<SampleCode>>);
static_assert(
    std::is_same_v<ws::Result<int, SampleCode>, ws::core::error::Result<int, SampleCode>>);
static_assert(
    std::is_same_v<ws::Result<void, SampleCode>, ws::core::error::Result<void, SampleCode>>);
static_assert(
    std::is_same_v<ws::Result<int, SampleCode>, std::expected<int, ws::Error<SampleCode>>>);
static_assert(std::is_aggregate_v<ws::Error<SampleCode>>);

// Constexpr evaluation checks (including std::string inside C++23 constexpr).
constexpr bool verify_constexpr_operations() {
  ws::Error<SampleCode> aggregate_err{
      .code = SampleCode::kNotFound,
      .message = "missing key",
      .source = "cache",
  };
  auto helper_err = ws::make_error(SampleCode::kNotFound, "missing key", "cache");
  if (aggregate_err != helper_err) {
    return false;
  }

  ws::Result<int, SampleCode> ok_result = 21;
  auto doubled = ok_result.transform([](int value) { return value * 2; });
  if (!doubled.has_value() || *doubled != 42) {
    return false;
  }

  ws::Result<int, SampleCode> err_result =
      ws::unexpected_error(SampleCode::kInvalidArgument, "negative value", "validator");
  if (err_result.has_value() || err_result.error().code != SampleCode::kInvalidArgument) {
    return false;
  }

  ws::Result<void, SampleCode> void_ok{};
  if (!void_ok.has_value()) {
    return false;
  }

  std::string formatted = ws::format_error(helper_err, to_string);
  if (formatted != "kNotFound: missing key [cache]") {
    return false;
  }

  std::string loc_text = ws::format_source_location();
  return !loc_text.empty();
}

static_assert(verify_constexpr_operations());

int run_compile_check() {
  const auto ok = ws::Result<int, SampleCode>{7};
  const auto err =
      ws::Result<void, SampleCode>{ws::unexpected_error_at(SampleCode::kIoFailure, "disk full")};
  const auto formatted = ws::format_error(err.error(), to_string);
  return (ok.has_value() && !err.has_value() && !formatted.empty()) ? *ok : 0;
}

}  // namespace ws_error_test

#ifndef WS_ERROR_COMPILE_CHECK_ONLY

namespace {

using ws_error_test::OtherCode;
using ws_error_test::SampleCode;
using ws_error_test::to_string;

ws::Result<int, SampleCode> parse_positive(int raw) {
  if (raw <= 0) {
    return ws::unexpected_error(SampleCode::kInvalidArgument, "must be positive", "parse_positive");
  }
  return raw;
}

ws::Result<int, SampleCode> divide_by(int numerator, int denominator) {
  if (denominator == 0) {
    return ws::unexpected_error(SampleCode::kInvalidArgument, "division by zero", "divide_by");
  }
  return numerator / denominator;
}

ws::Result<void, SampleCode> check_non_empty(std::string_view input) {
  if (input.empty()) {
    return ws::unexpected_error(SampleCode::kInvalidArgument, "empty input", "check_non_empty");
  }
  return {};
}

ws::Result<int, SampleCode> make_located_error(int* captured_line) {
  *captured_line = static_cast<int>(std::source_location::current().line()) + 1;
  return ws::unexpected_error_at(SampleCode::kTimeout, "request timed out");
}

}  // namespace

TEST_CASE("Result<T, Code> carries success values including move-only types", "[ws-error]") {
  const auto res = parse_positive(12);
  REQUIRE(res.has_value());
  CHECK(*res == 12);
  CHECK(res.value() == 12);

  ws::Result<std::unique_ptr<int>, SampleCode> move_only = std::make_unique<int>(99);
  REQUIRE(move_only.has_value());
  REQUIRE(*move_only != nullptr);
  CHECK(**move_only == 99);
}

TEST_CASE("Result<void, Code> represents void success and typed failure", "[ws-error]") {
  const auto ok = check_non_empty("payload");
  REQUIRE(ok.has_value());

  const auto fail = check_non_empty("");
  REQUIRE_FALSE(fail.has_value());
  CHECK(fail.error().code == SampleCode::kInvalidArgument);
  CHECK(fail.error().message == std::optional<std::string>{"empty input"});
  CHECK(fail.error().source == std::optional<std::string>{"check_non_empty"});
}

TEST_CASE("Error aggregate initialization, make_error overloads, and equality", "[ws-error]") {
  const ws::Error<SampleCode> bare{.code = SampleCode::kNotFound};
  CHECK(bare.code == SampleCode::kNotFound);
  CHECK_FALSE(bare.message.has_value());
  CHECK_FALSE(bare.source.has_value());
  CHECK(bare == ws::make_error(SampleCode::kNotFound));

  const std::string owned_msg = "owned message";
  const std::string_view view_src = "view_source";
  const auto from_mixed = ws::make_error(SampleCode::kIoFailure, owned_msg, view_src);
  CHECK(from_mixed == ws::Error<SampleCode>{.code = SampleCode::kIoFailure,
                                            .message = "owned message",
                                            .source = "view_source"});

  const std::optional<std::string> opt_msg = "optional msg";
  const std::optional<std::string_view> opt_src = std::string_view{"optional src"};
  const auto from_opts = ws::make_error(SampleCode::kTimeout, opt_msg, opt_src);
  CHECK(from_opts.message == std::optional<std::string>{"optional msg"});
  CHECK(from_opts.source == std::optional<std::string>{"optional src"});

  const char* null_cstr = nullptr;
  const auto from_null = ws::make_error(SampleCode::kNotFound, null_cstr, std::nullopt);
  CHECK_FALSE(from_null.message.has_value());
  CHECK_FALSE(from_null.source.has_value());

  const auto wrapped = ws::unexpected_error(from_mixed);
  const ws::Result<int, SampleCode> as_result = wrapped;
  REQUIRE_FALSE(as_result.has_value());
  CHECK(as_result.error() == from_mixed);
  CHECK(as_result.error() != bare);
}

TEST_CASE("source_location helpers capture file, line, and function context", "[ws-error]") {
  int expected_line = 0;
  const auto res = make_located_error(&expected_line);
  REQUIRE_FALSE(res.has_value());
  CHECK(res.error().code == SampleCode::kTimeout);
  CHECK(res.error().message == std::optional<std::string>{"request timed out"});

  const std::string src = res.error().source.value_or("");
  CHECK(src.find("error_test.cpp") != std::string::npos);
  CHECK(src.find(":" + std::to_string(expected_line)) != std::string::npos);
  CHECK(src.find("make_located_error") != std::string::npos);

  const auto explicit_loc = std::source_location::current();
  const auto via_make_error = ws::make_error(SampleCode::kIoFailure, "io", explicit_loc);
  CHECK(via_make_error.source ==
        std::optional<std::string>{ws::format_source_location(explicit_loc)});

  const auto via_make_error_at = ws::make_error_at(SampleCode::kNotFound);
  CHECK_FALSE(via_make_error_at.message.has_value());
  CHECK(via_make_error_at.source.value_or("").find("error_test.cpp:") != std::string::npos);
}

TEST_CASE("Monadic and_then and transform propagate values and short-circuit errors",
          "[ws-error]") {
  const auto success_chain =
      parse_positive(20).and_then([](int v) { return divide_by(v, 4); }).transform([](int v) {
        return v + 1;
      });
  REQUIRE(success_chain.has_value());
  CHECK(*success_chain == 6);

  const auto short_circuit =
      parse_positive(-5).and_then([](int v) { return divide_by(v, 0); }).transform([](int v) {
        return v * 10;
      });
  REQUIRE_FALSE(short_circuit.has_value());
  CHECK(short_circuit.error().code == SampleCode::kInvalidArgument);
  CHECK(short_circuit.error().message == std::optional<std::string>{"must be positive"});
  CHECK(short_circuit.error().source == std::optional<std::string>{"parse_positive"});
}

TEST_CASE("Monadic or_else recovers typed errors", "[ws-error]") {
  const auto recovered = parse_positive(0).or_else(
      [](const ws::Error<SampleCode>& err) -> ws::Result<int, SampleCode> {
        if (err.code == SampleCode::kInvalidArgument) {
          return 1;
        }
        return ws::unexpected_error(err);
      });
  REQUIRE(recovered.has_value());
  CHECK(*recovered == 1);
}

TEST_CASE("Monadic transform_error maps error codes while preserving context", "[ws-error]") {
  const ws::Result<int, OtherCode> remapped =
      parse_positive(0).transform_error([](const ws::Error<SampleCode>& err) {
        return ws::make_error(OtherCode::kMappedFailure, err.message, err.source);
      });
  REQUIRE_FALSE(remapped.has_value());
  CHECK(remapped.error().code == OtherCode::kMappedFailure);
  CHECK(remapped.error().message == std::optional<std::string>{"must be positive"});
  CHECK(remapped.error().source == std::optional<std::string>{"parse_positive"});
}

TEST_CASE("format_error renders code, optional message, and optional source cleanly",
          "[ws-error]") {
  CHECK(ws::format_error(ws::make_error(SampleCode::kNotFound), to_string) == "kNotFound");

  CHECK(ws::format_error(ws::make_error(SampleCode::kNotFound, "entry absent"), to_string) ==
        "kNotFound: entry absent");

  CHECK(ws::format_error(ws::make_error(SampleCode::kNotFound, std::nullopt, "store.cpp:12"),
                         to_string) == "kNotFound [store.cpp:12]");

  CHECK(ws::format_error(ws::make_error(SampleCode::kIoFailure, "read failed", "io.cpp:88"),
                         to_string) == "kIoFailure: read failed [io.cpp:88]");

  CHECK(ws::format_error(ws::make_error(SampleCode::kTimeout, "", ""), to_string) == "kTimeout");
}

TEST_CASE("format_error accepts formatters returning std::string and const char*", "[ws-error]") {
  const auto owned_formatter = [](SampleCode code) -> std::string {
    return std::string("ERR(") + std::string(to_string(code)) + ")";
  };
  CHECK(ws::format_error(ws::make_error(SampleCode::kTimeout, "expired"), owned_formatter) ==
        "ERR(kTimeout): expired");

  const auto cstr_formatter = [](SampleCode /*unused*/) -> const char* { return "CSTR"; };
  CHECK(ws::format_error(ws::make_error(SampleCode::kTimeout, "expired"), cstr_formatter) ==
        "CSTR: expired");
}

TEST_CASE("Compile-check helper executes cleanly", "[ws-error]") {
  CHECK(ws_error_test::run_compile_check() == 7);
}

#endif  // WS_ERROR_COMPILE_CHECK_ONLY
