#pragma once

#include <QString>
#include <optional>

// A value, or the reason there is none. Used where something outside the app
// can fail (hyprctl, files), so no failure is thrown or hidden.
template <typename T>
struct Answer {
    std::optional<T> value;
    QString error;
    explicit operator bool() const { return value.has_value(); }
};
