#include "definitive/sha256.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace {
using State = std::array<std::uint32_t, 8>;
constexpr std::size_t block_size = 64;
constexpr std::array<std::uint32_t, 64> constants = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

void compress(State& state, std::span<const std::uint8_t, block_size> block) {
    std::array<std::uint32_t, 64> words{};
    for (unsigned index = 0; index < 16; ++index) {
        const auto first = index * 4;
        words[index] = (std::uint32_t(block[first]) << 24) | (std::uint32_t(block[first + 1]) << 16) |
            (std::uint32_t(block[first + 2]) << 8) | block[first + 3];
    }
    for (unsigned index = 16; index < words.size(); ++index) {
        const auto a = words[index - 15];
        const auto b = words[index - 2];
        words[index] = words[index - 16] + (std::rotr(a, 7) ^ std::rotr(a, 18) ^ (a >> 3)) +
            words[index - 7] + (std::rotr(b, 17) ^ std::rotr(b, 19) ^ (b >> 10));
    }
    auto [a, b, c, d, e, f, g, h] = state;
    for (unsigned index = 0; index < words.size(); ++index) {
        const auto first = h + (std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25)) +
            ((e & f) ^ (~e & g)) + constants[index] + words[index];
        const auto second = (std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g;
        g = f;
        f = e;
        e = d + first;
        d = c;
        c = b;
        b = a;
        a = first + second;
    }
    const State result{a, b, c, d, e, f, g, h};
    for (unsigned index = 0; index < result.size(); ++index) {
        state[index] += result[index];
    }
}
} // namespace

void def_sha256(const void* input, size_t size, uint8_t digest[32]) {
    State state{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    const auto* data = static_cast<const std::uint8_t*>(input);
    const auto complete = size - size % block_size;
    for (std::size_t offset = 0; offset < complete; offset += block_size) {
        compress(state, std::span<const std::uint8_t, block_size>(data + offset, block_size));
    }

    std::array<std::uint8_t, 2 * block_size> tail{};
    const auto rest = size - complete;
    if (rest) {
        std::memcpy(tail.data(), data + complete, rest);
    }
    tail[rest] = 0x80;
    const auto end = rest < block_size - 8 ? block_size : 2 * block_size;
    const auto bits = std::uint64_t(size) * 8;
    for (unsigned index = 0; index < 8; ++index) {
        tail[end - 1 - index] = std::uint8_t(bits >> (8 * index));
    }
    compress(state, std::span(tail).first<block_size>());
    if (end > block_size) {
        compress(state, std::span(tail).last<block_size>());
    }

    for (unsigned word = 0; word < state.size(); ++word) {
        for (unsigned byte = 0; byte < 4; ++byte) {
            digest[word * 4 + byte] = std::uint8_t(state[word] >> (24 - 8 * byte));
        }
    }
}
