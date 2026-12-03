#ifndef WS_ERROR_ERROR_H_
#define WS_ERROR_ERROR_H_

#include <expected>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace ws::core::error {

template <typename Code>
concept ErrorCode = std::is_scoped_enum_v<Code>;

template <ErrorCode Code>
struct Error {
  Code code{};
  std::optional<std::string> message = std::nullopt;
  std::optional<std::string> source = std::nullopt;
  std::vector<std::string> context{};

  [[nodiscard]] constexpr bool operator==(const Error&) const = default;
};

template <typename T, ErrorCode Code>
using Result = std::expected<T, Error<Code>>;

namespace detail {

constexpr void append_uint(std::string& out, decltype(std::source_location{}.line()) value) {
  if (value == 0) {
    out.push_back('0');
    return;
  }
  const auto start = out.size();
  while (value > 0) {
    out.push_back(static_cast<char>('0' + (value % 10U)));
    value /= 10U;
  }
  auto left = start;
  auto right = out.size() - 1;
  while (left < right) {
    std::swap(out[left], out[right]);
    ++left;
    --right;
  }
}

template <typename T>
[[nodiscard]] constexpr std::string_view to_string_view(const T& value) noexcept {
  if constexpr (std::is_pointer_v<std::decay_t<T>>) {
    if (value == nullptr) {
      return {};
    }
    return std::string_view(value);
  } else {
    return std::string_view(value);
  }
}

}  // namespace detail

[[nodiscard]] constexpr std::string format_source_location(
    std::source_location location = std::source_location::current()) {
  const char* file_ptr = location.file_name();
  std::string result(file_ptr != nullptr ? file_ptr : "");
  result.push_back(':');
  detail::append_uint(result, location.line());
  const char* fn_ptr = location.function_name();
  if (fn_ptr != nullptr && *fn_ptr != '\0') {
    result.append(" (");
    result.append(fn_ptr);
    result.push_back(')');
  }
  return result;
}

namespace detail {

[[nodiscard]] constexpr std::optional<std::string> to_optional_string(
    std::nullopt_t /*unused*/) noexcept {
  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::string> to_optional_string(
    std::optional<std::string> value) noexcept {
  return value;
}

[[nodiscard]] constexpr std::optional<std::string> to_optional_string(std::string value) noexcept {
  return value;
}

[[nodiscard]] constexpr std::optional<std::string> to_optional_string(std::string_view value) {
  return std::string(value);
}

[[nodiscard]] constexpr std::optional<std::string> to_optional_string(const char* value) {
  if (value == nullptr) {
    return std::nullopt;
  }
  return std::string(value);
}

[[nodiscard]] constexpr std::optional<std::string> to_optional_string(
    std::optional<std::string_view> value) {
  if (!value.has_value()) {
    return std::nullopt;
  }
  return std::string(*value);
}

[[nodiscard]] constexpr std::optional<std::string> to_optional_string(
    std::source_location location) {
  return format_source_location(location);
}

}  // namespace detail

template <typename T>
concept OptionalStringLike =
    std::is_same_v<std::remove_cvref_t<T>, std::nullopt_t> ||
    std::is_same_v<std::remove_cvref_t<T>, std::string> ||
    std::is_same_v<std::remove_cvref_t<T>, std::string_view> ||
    std::is_same_v<std::remove_cvref_t<T>, std::optional<std::string>> ||
    std::is_same_v<std::remove_cvref_t<T>, std::optional<std::string_view>> ||
    std::is_same_v<std::decay_t<T>, const char*> || std::is_same_v<std::decay_t<T>, char*>;

template <typename T>
concept OptionalSourceLike =
    OptionalStringLike<T> || std::is_same_v<std::remove_cvref_t<T>, std::source_location>;

template <ErrorCode Code, OptionalStringLike Message = const std::nullopt_t&,
          OptionalSourceLike Source = const std::nullopt_t&>
[[nodiscard]] constexpr Error<Code> make_error(Code code, Message&& message = std::nullopt,
                                               Source&& source = std::nullopt,
                                               std::vector<std::string> context = {}) {
  return Error<Code>{
      code,
      detail::to_optional_string(std::forward<Message>(message)),
      detail::to_optional_string(std::forward<Source>(source)),
      std::move(context),
  };
}

template <ErrorCode Code, OptionalStringLike Message = const std::nullopt_t&>
[[nodiscard]] constexpr Error<Code> make_error_at(
    Code code, Message&& message = std::nullopt,
    std::source_location location = std::source_location::current()) {
  return Error<Code>{
      code,
      detail::to_optional_string(std::forward<Message>(message)),
      format_source_location(location),
  };
}

template <ErrorCode Code, OptionalStringLike Message>
[[nodiscard]] constexpr Error<Code> make_error_at(
    Code code, Message&& message, std::vector<std::string> context,
    std::source_location location = std::source_location::current()) {
  return Error<Code>{
      code,
      detail::to_optional_string(std::forward<Message>(message)),
      format_source_location(location),
      std::move(context),
  };
}

template <ErrorCode Code>
constexpr void append_context(Error<Code>& error, std::string entry) {
  if (!entry.empty()) {
    error.context.push_back(std::move(entry));
  }
}

template <ErrorCode Code>
[[nodiscard]] constexpr Error<Code> with_context(Error<Code> error, std::string entry) {
  append_context(error, std::move(entry));
  return error;
}

template <ErrorCode Code>
[[nodiscard]] constexpr Error<Code> with_context(Error<Code> error,
                                                 std::vector<std::string> entries) {
  for (auto& entry : entries) {
    append_context(error, std::move(entry));
  }
  return error;
}

template <ErrorCode Code>
[[nodiscard]] constexpr std::unexpected<Error<Code>> unexpected_error(Error<Code> error) noexcept(
    std::is_nothrow_move_constructible_v<Error<Code>>) {
  return std::unexpected<Error<Code>>(std::move(error));
}

template <ErrorCode Code, OptionalStringLike Message = const std::nullopt_t&,
          OptionalSourceLike Source = const std::nullopt_t&>
[[nodiscard]] constexpr std::unexpected<Error<Code>> unexpected_error(
    Code code, Message&& message = std::nullopt, Source&& source = std::nullopt,
    std::vector<std::string> context = {}) {
  return std::unexpected<Error<Code>>(make_error(code, std::forward<Message>(message),
                                                 std::forward<Source>(source), std::move(context)));
}

template <ErrorCode Code, OptionalStringLike Message = const std::nullopt_t&>
[[nodiscard]] constexpr std::unexpected<Error<Code>> unexpected_error_at(
    Code code, Message&& message = std::nullopt,
    std::source_location location = std::source_location::current()) {
  return std::unexpected<Error<Code>>(
      make_error_at(code, std::forward<Message>(message), location));
}

template <ErrorCode Code, OptionalStringLike Message>
[[nodiscard]] constexpr std::unexpected<Error<Code>> unexpected_error_at(
    Code code, Message&& message, std::vector<std::string> context,
    std::source_location location = std::source_location::current()) {
  return std::unexpected<Error<Code>>(
      make_error_at(code, std::forward<Message>(message), std::move(context), location));
}

template <typename Fn, typename Code>
concept CodeFormatter = ErrorCode<Code> && std::is_invocable_v<Fn, Code> &&
                        std::is_convertible_v<std::invoke_result_t<Fn, Code>, std::string_view>;

template <ErrorCode Code, typename CodeToString>
  requires CodeFormatter<CodeToString, Code>
[[nodiscard]] constexpr std::string format_error(const Error<Code>& error,
                                                 CodeToString&& code_to_string) {
  const auto code_text = std::forward<CodeToString>(code_to_string)(error.code);
  std::string formatted(detail::to_string_view(code_text));
  if (error.message.has_value() && !error.message->empty()) {
    if (!formatted.empty()) {
      formatted.append(": ");
    }
    formatted.append(*error.message);
  }
  if (error.source.has_value() && !error.source->empty()) {
    if (!formatted.empty()) {
      formatted.push_back(' ');
    }
    formatted.push_back('[');
    formatted.append(*error.source);
    formatted.push_back(']');
  }
  bool has_context = false;
  for (const auto& entry : error.context) {
    if (entry.empty()) {
      continue;
    }
    if (!has_context) {
      if (!formatted.empty()) {
        formatted.append(" | ");
      }
      formatted.append("context: ");
      has_context = true;
    } else {
      formatted.append("; ");
    }
    formatted.append(entry);
  }
  return formatted;
}

}  // namespace ws::core::error

namespace ws {

using core::error::append_context;
using core::error::CodeFormatter;
using core::error::Error;
using core::error::ErrorCode;
using core::error::format_error;
using core::error::format_source_location;
using core::error::make_error;
using core::error::make_error_at;
using core::error::OptionalSourceLike;
using core::error::OptionalStringLike;
using core::error::Result;
using core::error::unexpected_error;
using core::error::unexpected_error_at;
using core::error::with_context;

}  // namespace ws

#endif  // WS_ERROR_ERROR_H_
