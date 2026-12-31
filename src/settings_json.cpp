#include <definitive/settings_json.hpp>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace def {
namespace {
constexpr auto too_large = "settings: the file is larger than 64 KiB; using defaults";

// A strict JSON reader with bounded depth. It validates everything (unknown compound values too, so junk
// cannot hide behind an unknown key) and reports the scalar of a value.
struct Json {
    std::string_view text;
    std::size_t pos = 0;
    const char* why = nullptr;

    void fail(const char* reason) {
        if (!why) why = reason;
    }
    void ws() {
        while (pos < text.size()
               && (text[pos] == ' ' || text[pos] == '\t' || text[pos] == '\n' || text[pos] == '\r')) {
            ++pos;
        }
    }
    bool take(char c) {
        ws();
        if (pos < text.size() && text[pos] == c) {
            ++pos;
            return true;
        }
        fail("unexpected character");
        return false;
    }
    static void utf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }
    bool hex4(unsigned& value) {
        value = 0;
        for (int k = 0; k < 4; ++k) {
            if (pos >= text.size()) return false;
            const char c = text[pos++];
            value <<= 4;
            if (c >= '0' && c <= '9') {
                value |= static_cast<unsigned>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                value |= static_cast<unsigned>(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                value |= static_cast<unsigned>(c - 'A' + 10);
            } else {
                return false;
            }
        }
        return true;
    }
    void string(std::string* out) {
        if (!take('"')) return;
        for (;;) {
            if (pos >= text.size()) return fail("unterminated string");
            const auto c = static_cast<unsigned char>(text[pos++]);
            if (c == '"') return;
            if (c < 0x20) return fail("control character in a string");
            if (c != '\\') {
                if (out) *out += static_cast<char>(c);
                continue;
            }
            if (pos >= text.size()) return fail("unterminated string");
            const char escape = text[pos++];
            char plain = 0;
            switch (escape) {
            case '"': plain = '"'; break;
            case '\\': plain = '\\'; break;
            case '/': plain = '/'; break;
            case 'b': plain = '\b'; break;
            case 'f': plain = '\f'; break;
            case 'n': plain = '\n'; break;
            case 'r': plain = '\r'; break;
            case 't': plain = '\t'; break;
            case 'u': {
                unsigned cp = 0;
                if (!hex4(cp)) return fail("bad \\u escape");
                if (cp >= 0xD800 && cp < 0xDC00) {
                    unsigned low = 0;
                    if (pos + 1 < text.size() && text[pos] == '\\' && text[pos + 1] == 'u') {
                        pos += 2;
                        if (!hex4(low) || low < 0xDC00 || low >= 0xE000) return fail("bad surrogate pair");
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    } else {
                        return fail("bad surrogate pair");
                    }
                } else if (cp >= 0xDC00 && cp < 0xE000) {
                    return fail("bad surrogate pair");
                }
                if (out) utf8(*out, cp);
                continue;
            }
            default: return fail("bad escape");
            }
            if (out) *out += plain;
        }
    }
    static bool digit(char c) { return c >= '0' && c <= '9'; }
    void number() {
        if (pos < text.size() && text[pos] == '-') ++pos;
        if (pos < text.size() && text[pos] == '0') {
            ++pos;
        } else if (pos < text.size() && text[pos] >= '1' && text[pos] <= '9') {
            while (pos < text.size() && digit(text[pos])) ++pos;
        } else {
            return fail("bad number");
        }
        if (pos < text.size() && text[pos] == '.') {
            ++pos;
            if (pos >= text.size() || !digit(text[pos])) return fail("bad number");
            while (pos < text.size() && digit(text[pos])) ++pos;
        }
        if (pos < text.size() && (text[pos] == 'e' || text[pos] == 'E')) {
            ++pos;
            if (pos < text.size() && (text[pos] == '+' || text[pos] == '-')) ++pos;
            if (pos >= text.size() || !digit(text[pos])) return fail("bad number");
            while (pos < text.size() && digit(text[pos])) ++pos;
        }
    }
    bool literal(std::string_view word) {
        if (text.substr(pos, word.size()) != word) return false;
        pos += word.size();
        return true;
    }
    // The top-level object is depth 1. Only strings need decoding.
    JsonKind value(int depth, std::string* scalar) {
        ws();
        if (pos >= text.size()) {
            fail("unexpected end");
            return JsonKind::none;
        }
        const char c = text[pos];
        if (c == '"') {
            string(scalar);
            return JsonKind::string;
        }
        if (c == '{' || c == '[') {
            if (depth + 1 > kSettingsMaxDepth) {
                fail("nested too deep");
                return JsonKind::none;
            }
            const char close = c == '{' ? '}' : ']';
            ++pos;
            ws();
            if (pos < text.size() && text[pos] == close) {
                ++pos;
                return JsonKind::compound;
            }
            for (;;) {
                if (close == '}') {
                    ws();
                    string(nullptr);
                    take(':');
                }
                value(depth + 1, nullptr);
                if (why) return JsonKind::none;
                ws();
                if (pos < text.size() && text[pos] == close) {
                    ++pos;
                    return JsonKind::compound;
                }
                if (!take(',')) return JsonKind::none;
            }
        }
        JsonKind type = JsonKind::number;
        if (c == '-' || digit(c)) {
            number();
        } else if (literal("true") || literal("false")) {
            type = JsonKind::boolean;
        } else if (literal("null")) {
            type = JsonKind::null;
        } else {
            fail("unexpected character");
        }
        if (why) return JsonKind::none;
        return type;
    }
};

void quote(std::string& out, std::string_view value) {
    constexpr char hex[] = "0123456789abcdef";
    out += '"';
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') out += '\\';
        if (c < 0x20) {
            out += "\\u00";
            out += hex[c >> 4];
            out += hex[c & 0xF];
        } else {
            out += static_cast<char>(c);
        }
    }
    out += '"';
}
} // namespace

SettingsJson parse_settings_json(std::string_view text) {
    if (text.size() > kSettingsMaxBytes) return {{}, too_large};
    if (text.find('\0') != std::string_view::npos)
        return {{}, "settings: the file contains a NUL byte; using defaults"};

    SettingsJson result;
    Json reader{text};
    if (reader.take('{')) {
        reader.ws();
        if (reader.pos < text.size() && text[reader.pos] == '}') {
            ++reader.pos;
        } else {
            for (;;) {
                reader.ws();
                JsonMember member;
                const auto key_begin = reader.pos;
                reader.string(&member.key);
                member.raw_key = text.substr(key_begin, reader.pos - key_begin);
                reader.take(':');
                reader.ws();
                const auto value_begin = reader.pos;
                member.kind = reader.value(1, &member.decoded_string);
                if (reader.why) break;
                member.raw_value = text.substr(value_begin, reader.pos - value_begin);
                result.members.push_back(std::move(member));
                reader.ws();
                if (reader.pos < text.size() && text[reader.pos] == '}') {
                    ++reader.pos;
                    break;
                }
                if (!reader.take(',')) break;
            }
        }
        reader.ws();
        if (!reader.why && reader.pos != text.size()) reader.fail("text after the object");
    }
    if (reader.why) {
        return {{}, "settings: malformed JSON (" + std::string(reader.why) + " at byte " +
                        std::to_string(reader.pos) + "); using defaults"};
    }
    return result;
}

TextReadResult read_settings_text(const std::filesystem::path& path, std::vector<std::string>& warnings) {
    auto file = read_text_file(path, kSettingsMaxBytes);
    if (file.status == TextReadStatus::TooLarge) warnings.push_back(too_large);
    if (file.status == TextReadStatus::Failed)
        warnings.push_back("settings: cannot read the file; using defaults");
    return file;
}

bool write_settings_text(const std::filesystem::path& path, std::string_view text, std::string& error) {
    const auto result = write_text_file_atomic(path, text);
    switch (result.status) {
    case TextWriteStatus::Written: return true;
    case TextWriteStatus::CreateFailed: error = "cannot create the settings file"; break;
    case TextWriteStatus::WriteFailed: error = "cannot write the settings file"; break;
    case TextWriteStatus::ReplaceFailed:
        error = "cannot replace the settings file: " + result.error.message();
        break;
    }
    return false;
}

bool parse_setting_number(std::string_view text, double& value) {
    if (text.empty() || text.size() > 64 || text.front() == ' ' || text.front() == '+') return false;
    const std::string copy(text);
    char* end = nullptr;
    errno = 0;
    value = std::strtod(copy.c_str(), &end);
    return end == copy.c_str() + copy.size() && errno == 0 && std::isfinite(value);
}

void preserve_json_member(std::vector<RawJsonMember>& unknown, const JsonMember& member) {
    const auto same = std::find_if(unknown.begin(), unknown.end(),
                                   [&](const RawJsonMember& old) { return old.key == member.key; });
    RawJsonMember raw{member.key, std::string(member.raw_key), std::string(member.raw_value)};
    if (same != unknown.end()) {
        *same = std::move(raw);
    } else {
        unknown.push_back(std::move(raw));
    }
}

SettingsJsonWriter::SettingsJsonWriter(int version)
    : text_("{\n  \"version\": " + std::to_string(version)) {}

void SettingsJsonWriter::add(std::string_view key, std::string_view value, bool quote_value) {
    text_ += ",\n  ";
    quote(text_, key);
    text_ += ": ";
    if (quote_value) {
        quote(text_, value);
    } else {
        text_ += value;
    }
}

void SettingsJsonWriter::add_raw(std::string_view key_token, std::string_view value_token) {
    text_ += ",\n  ";
    text_ += key_token;
    text_ += ": ";
    text_ += value_token;
}

std::string SettingsJsonWriter::finish() && {
    text_ += "\n}\n";
    return std::move(text_);
}

} // namespace def
