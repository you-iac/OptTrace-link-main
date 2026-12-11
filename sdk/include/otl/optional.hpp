#pragma once

// C++17 std::optional wrapper with a C++14 fallback for older toolchains
// (for example GCC 6.3 on the device board).

#if __cplusplus >= 201703L
#include <optional>
namespace otl {
template <typename T>
using optional = std::optional<T>;
using std::nullopt;
}  // namespace otl
#else
#include <experimental/optional>
namespace otl {
template <typename T>
using optional = std::experimental::optional<T>;
using std::experimental::nullopt;
}  // namespace otl
#endif
