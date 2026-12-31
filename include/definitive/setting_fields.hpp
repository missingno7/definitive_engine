#pragma once

#include "settings_json.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <span>
#include <type_traits>

namespace def {
struct SettingNumber {
    enum Kind { custom, toggle, integer, choice } kind{};
    int min{}, max{}, step{1};
    std::span<const char* const> choices{};
    std::span<const int> stops{};

    static constexpr SettingNumber choices_of(std::span<const char* const> items) {
        return {choice, 0, static_cast<int>(items.size()) - 1, 1, items};
    }
    constexpr JsonKind json_kind() const {
        return kind == toggle ? JsonKind::boolean : kind == integer ? JsonKind::number : JsonKind::string;
    }
    constexpr bool quoted() const { return json_kind() == JsonKind::string; }
    std::optional<int> parse(std::string_view text) const {
        switch (kind) {
        case toggle:
            if (text == "true" || text == "on" || text == "1") return 1;
            if (text == "false" || text == "off" || text == "0") return 0;
            break;
        case choice:
            if (const auto it = std::ranges::find(choices, text); it != choices.end())
                return static_cast<int>(it - choices.begin());
            break;
        case integer: {
            double value{};
            if (parse_setting_number(text, value) && value >= min && value <= max && value == std::floor(value))
                return static_cast<int>(value);
            break;
        }
        case custom: break;
        }
        return {};
    }
    std::string text(int value) const {
        if (kind == toggle) return value ? "true" : "false";
        if (kind == choice) return value >= min && value <= max ? choices[std::size_t(value)] : "";
        return std::to_string(value);
    }
    int next(int value, int direction) const {
        if (!direction) return value;
        if (kind == toggle) return !value;
        if (!stops.empty()) {
            if (direction > 0) {
                const auto it = std::ranges::upper_bound(stops, value);
                return it == stops.end() ? stops.front() : *it;
            }
            const auto it = std::ranges::lower_bound(stops, value);
            return it == stops.begin() ? stops.back() : it[-1];
        }
        if (kind == choice) return (value + (direction > 0 ? 1 : -1) + max + 1) % (max + 1);
        const auto candidate = direction > 0 ? int(std::floor(double(value) / step) * step) + step : value - step;
        return candidate > max ? min : candidate < min ? max : candidate;
    }
};

template<class Values> struct SettingField {
    const char* key;
    const char* label;
    SettingNumber number{};
    int (*get)(const Values&){};
    void (*put)(Values&, int){};
    const char* help = "";

    template<auto Member>
    static constexpr SettingField member(const char* key, const char* label, SettingNumber number,
                                         const char* help = "") {
        return {key, label, number,
            [](const Values& values) { return static_cast<int>(std::invoke(Member, values)); },
            [](Values& values, int n) {
                auto& field = std::invoke(Member, values);
                field = static_cast<std::remove_cvref_t<decltype(field)>>(n);
            }, help};
    }
    bool set(Values& values, std::string_view input) const {
        if (const auto value = number.parse(input)) {
            put(values, *value);
            return true;
        }
        return false;
    }
};

template<class Field, std::size_t N, class Id>
bool find_setting_field(const Field (&fields)[N], std::string_view key, Id& id) {
    const auto it = std::ranges::find_if(fields, [&](const auto& field) {
        return std::ranges::equal(std::string_view(field.key), key, [](char name, char input) {
            return name == input || (name == '_' && input == '-');
        });
    });
    if (it == std::end(fields)) return false;
    id = static_cast<Id>(it - std::begin(fields));
    return true;
}
} // namespace def
