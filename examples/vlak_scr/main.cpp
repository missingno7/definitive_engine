#include "scr.hpp"
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>

int main(int argc, char** argv) try {
    bool dump = argc == 3 && std::string_view(argv[1]) == "--indices";
    if (argc != 2 && !dump)
        throw std::invalid_argument("usage: vlak_scr [--indices] FILE.SCR");
    std::filesystem::path path(argv[argc - 1]);
    auto stem = path.stem().string();
    for (char& ch : stem)
        ch = char(std::toupper(static_cast<unsigned char>(ch)));
    const bool title = stem == "TITULEK";
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error("cannot open SCR");
    std::array<std::uint8_t, 2049> storage;
    input.read(reinterpret_cast<char*>(storage.data()), storage.size());
    if (input.bad())
        throw std::runtime_error("SCR read failed");
    auto bytes = def::ByteView(storage).first(std::size_t(input.gcount()));
    auto image = vlak::decode(bytes, title ? vlak::Kind::title : vlak::Kind::tile);
    if (dump) {
        for (auto i : image.indices())
            std::cout << "0123456789abcdef"[i];
        std::cout << '\n';
    } else {
        std::uint32_t hash = 2166136261u;
        for (auto b : bytes)
            hash = (hash ^ b) * 16777619u;
        std::cout << "Vlak SCR v1 | source=" << path.string() << " | key=vlak."
                  << (title ? "title" : "tile." + stem) << " | " << image.width() << "x" << image.height()
                  << " indexed4"
                  << " | source-fnv1a32=" << std::hex << hash << '\n';
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << "SCR import failed: " << e.what() << '\n';
    return 1;
}
