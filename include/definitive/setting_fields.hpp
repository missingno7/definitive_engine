#pragma once

#include "settings_json.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <stdexcept>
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
        if (kind == choice) {
            const auto count = std::int64_t(max) + 1;
            if (count <= 0) return value;
            const auto offset = (std::int64_t(value) + (direction > 0 ? 1 : -1)) % count;
            return int(offset < 0 ? offset + count : offset);
        }
        if (step <= 0) throw std::invalid_argument("setting step must be positive");
        const auto current = std::int64_t(value);
        const auto remainder = current % step;
        const auto candidate = direction > 0 ? current - remainder + (remainder < 0 ? 0 : step)
                                             : current - step;
        return candidate > max ? min : candidate < min ? max : int(candidate);
    }
};

template<class Values> struct SettingField {
    const char* key;
    const char* label;
    SettingNumber number{};
    int (*get)(const Values&){};
    void (*put)(Values&, int){};
    const char* help = "";
    std::string (*encode)(const Values&){};
    bool (*decode)(Values&, std::string_view){};
    void (*copy_text)(Values&, const Values&){};
    bool (*same_text)(const Values&, const Values&){};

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
    // Text members can be strings or a typed value with its own spelling on disk.
    // The parser receives a temporary, so an invalid value cannot alter the settings.
    template<auto Member, auto Format = nullptr, auto Parse = nullptr>
    static constexpr SettingField text_member(const char* key, const char* label) {
        return {key, label, {}, nullptr, nullptr, "",
            [](const Values& values) -> std::string {
                if constexpr (std::is_null_pointer_v<decltype(Format)>) return std::invoke(Member, values);
                else return Format(std::invoke(Member, values));
            },
            [](Values& values, std::string_view input) {
                auto& field = std::invoke(Member, values);
                if constexpr (std::is_null_pointer_v<decltype(Parse)>) field = input;
                else {
                    std::remove_cvref_t<decltype(field)> parsed{};
                    if (!Parse(input, parsed)) return false;
                    field = parsed;
                }
                return true;
            },
            [](Values& into, const Values& from) { std::invoke(Member, into) = std::invoke(Member, from); },
            [](const Values& a, const Values& b) { return std::invoke(Member, a) == std::invoke(Member, b); }};
    }
    bool set(Values& values, std::string_view input) const {
        if (decode) return decode(values, input);
        if (const auto value = number.parse(input)) {
            put(values, *value);
            return true;
        }
        return false;
    }
    std::string text(const Values& values) const {
        return encode ? encode(values) : number.text(get(values));
    }
    void adjust(Values& values, int direction) const {
        if (put) put(values, number.next(get(values), direction));
    }
    void copy(Values& into, const Values& from) const {
        if (copy_text) copy_text(into, from);
        else put(into, get(from));
    }
    bool same(const Values& a, const Values& b) const {
        return same_text ? same_text(a, b) : get(a) == get(b);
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
