#include <definitive/settings_json.hpp>
#include <definitive/setting_fields.hpp>
#include <definitive/utf8.hpp>

#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
} // namespace

int main() try {
    using namespace def;
    std::string utf8;
    for (char32_t cp : {0x7f, 0x80, 0x7ff, 0x800, 0xd7ff, 0xd800, 0xdfff, 0xe000, 0x10000, 0x10ffff, 0x110000})
        append_utf8(utf8, cp);
    check(utf8 == "\x7f\xc2\x80\xdf\xbf\xe0\xa0\x80\xed\x9f\xbf\xef\xbf\xbd\xef\xbf\xbd"
                  "\xee\x80\x80\xf0\x90\x80\x80\xf4\x8f\xbf\xbf\xef\xbf\xbd",
          "UTF-8 scalar boundaries and replacement of invalid code points");
    const auto parsed = parse_settings_json(R"({"extra":0,"binding":"North","\u0065xtra": {"x" : [true,null,-1.25e+2]},
        "label":"\uD83D\uDE00\t"})");
    check(parsed.warning.empty() && parsed.members.size() == 4, "ordered object members");
    check(parsed.members[0].kind == JsonKind::number && parsed.members[0].scalar() == "0", "number token");
    check(parsed.members[1].scalar() == "North", "binding string");
    check(parsed.members[3].scalar() == "\xF0\x9F\x98\x80\t", "surrogate pair and escape");
    struct Values { std::string binding; };
    constexpr auto binding = SettingField<Values>::text_member<&Values::binding>("binding", "Binding");
    Values first, second;
    check(binding.number.json_kind() == JsonKind::string &&
          binding.set(first, parsed.members[3].scalar()) && binding.text(first) == parsed.members[3].scalar(),
          "text member keeps UTF-8 and escapes decoded by the JSON reader");
    binding.copy(second, first);
    binding.adjust(second, -1);
    check(binding.same(first, second), "text settings copy and do not cycle");
    auto invalid = parse_settings_json(R"({"valid":1,"unknown":[1e]})");
    check(invalid.members.empty() && invalid.warning ==
          "settings: malformed JSON (bad number at byte 24); using defaults", "discard partial object");
    for (auto text : {R"({"x":"\uDC00"})", R"({"x":"\uD800\u1234"})", R"({"x":01})",
                      R"({"x":[1,]})", R"({"x":"\z"})", R"({"x":true,})", "{}x", "[]"}) {
        invalid = parse_settings_json(text);
        check(invalid.members.empty() && !invalid.warning.empty(), "malformed input");
    }
    check(parse_settings_json(std::string_view("{}\0", 3)).warning ==
          "settings: the file contains a NUL byte; using defaults", "NUL warning");
    std::string full = "{}";
    full.resize(kSettingsMaxBytes, ' ');
    check(parse_settings_json(full).warning.empty(), "exact size limit");
    full += ' ';
    check(parse_settings_json(full).warning == "settings: the file is larger than 64 KiB; using defaults", "size warning");
    constexpr std::size_t larger_limit = 1024 * 1024;
    full.resize(larger_limit, ' ');
    check(parse_settings_json(full, larger_limit).warning.empty(), "caller-set exact size limit");
    full += ' ';
    check(!parse_settings_json(full, larger_limit).warning.empty(), "caller-set size rejection");
    const auto nested = [](std::size_t arrays) {
        return "{\"x\":" + std::string(arrays, '[') + "0" + std::string(arrays, ']') + "}";
    };
    check(parse_settings_json(nested(kSettingsMaxDepth - 1)).warning.empty(), "exact depth limit");
    check(!parse_settings_json(nested(kSettingsMaxDepth)).warning.empty(), "depth rejection");

    double number = 0;
    check(parse_setting_number("-1.25e+2", number) && number == -125, "number conversion");
    for (auto text : {"", " 1", "+1", "1x", "1e9999", "nan"})
        check(!parse_setting_number(text, number), "invalid settings number");
    constexpr int low = std::numeric_limits<int>::min(), high = std::numeric_limits<int>::max();
    const SettingNumber integer{SettingNumber::integer, low, high, 3};
    check(integer.next(low, 1) == low + 2 && integer.next(high, 1) == low &&
          integer.next(low, -1) == high && integer.next(-5, 1) == -3,
          "integer stops wrap and round at signed limits");
    check(SettingNumber::choices_of({}).next(0, 1) == 0, "empty choice is inert");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
