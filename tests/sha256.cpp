#include <definitive/sha256.h>

#include <cstdio>
#include <string>
#include <vector>

// Expected values come from Python's hashlib. The lengths cross every padding boundary.
struct Case {
    std::size_t size;
    const char* digest;
};
constexpr Case cases[]{
    {0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    {1, "084fed08b978af4d7d196a7446a86b58009e636b611db16211b65a9aadff29c5"},
    {55, "e7313d333c272e639f790978283f9eb392e843d0f29b7016828bb1daa4aac70b"},
    {56, "4324d65f3c103567f5589c710bc08f8523f929a9272e3af36fc968e52abc6c27"},
    {63, "81c80242132f230c3bd41b3e63bbcff16107339549214a99614ff26664625055"},
    {64, "39e3d7b6b5d075d37d053ad89b24b41bef4f3c29760c84447cab3f3be1882241"},
    {65, "aacca6ff74fdbb296d165a45cecfa04e5127bc008770fbbdd48006f2d2fae95e"},
    {119, "9ce7368e4daf32341631b492e80359dc9f594b48453cd0dd5bf0b19279cc177e"},
    {120, "7836b787757e95e58b3ca5aec90b1b004e8deba1e50e9675af9cabf1a13a04b5"},
    {128, "d2742f1f4ac6bb7ca2b239ee18402ba8b3f9f8e652d2a72973c2b9ba11c08cf6"},
    {1000, "1e9bc38cbf860b9ec31918b065f9b52476c549a782e0e7990bed8ce3868d2371"},
    {100003, "b4bec991fc613fcb4d2a26eb529e493ed4e3152cc00f0a49bd39b3e48b34824e"},
};

std::string text(const void* data, std::size_t size) {
    std::uint8_t digest[32];
    def_sha256(data, size, digest);
    std::string out;
    for (const auto byte : digest) {
        char hex[3];
        std::snprintf(hex, sizeof hex, "%02x", unsigned(byte));
        out += hex;
    }
    return out;
}

int main() {
    int failures = 0;
    for (const auto& [size, digest] : cases) {
        std::vector<std::uint8_t> data(size);
        for (std::size_t i = 0; i < size; ++i)
            data[i] = std::uint8_t(i * 7 + 3);
        const auto found = text(size ? data.data() : nullptr, size);
        if (found != digest) {
            std::printf("%zu bytes: %s\n", size, found.c_str());
            ++failures;
        }
    }
    return failures != 0;
}
