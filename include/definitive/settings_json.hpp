#pragma once

#include <definitive/settings_file.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace def {

inline constexpr std::size_t kSettingsMaxBytes = 64 * 1024;
inline constexpr int kSettingsMaxDepth = 32;

enum class JsonKind { none, string, number, boolean, null, compound };

struct JsonMember {
    std::string key;
    std::string decoded_string;
    JsonKind kind = JsonKind::none;
    std::string_view raw_key, raw_value;

    std::string_view scalar() const {
        return kind == JsonKind::string ? std::string_view(decoded_string) : raw_value;
    }
};

struct RawJsonMember {
    std::string key, raw_key, raw_value;
};

struct SettingsJson {
    std::vector<JsonMember> members;
    std::string warning;
};

// The raw tokens refer to the input. On failure, members is empty.
SettingsJson parse_settings_json(std::string_view text, std::size_t max_bytes = kSettingsMaxBytes);
TextReadResult read_settings_text(const std::filesystem::path& path, std::vector<std::string>& warnings);
bool write_settings_text(const std::filesystem::path& path, std::string_view text, std::string& error);
// Settings numbers also arrive as text from the command line.
bool parse_setting_number(std::string_view text, double& value);

// Unknown fields retain their first position and their last spelling and value.
void preserve_json_member(std::vector<RawJsonMember>& unknown, const JsonMember& member);

class SettingsJsonWriter {
public:
    explicit SettingsJsonWriter(int version);
    void add(std::string_view key, std::string_view value, bool quote_value);
    void add_raw(std::string_view key_token, std::string_view value_token);
    std::string finish() &&;

private:
    std::string text_;
};

} // namespace def
