#include <libopenmpt/libopenmpt.hpp>
#include <fstream>
#include <iostream>
#include <vector>

void dump(const char* path, std::vector<int> pats) {
    std::ifstream ifs(path, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    openmpt::module mod(bytes.data(), bytes.size());
    std::cout << "=== " << path << " channels=" << mod.get_num_channels() << " ===\n";
    for (int p : pats) {
        std::cout << "--- Pattern " << p << " ---\n";
        for (int r = 0; r < 24; ++r) {
            std::cout << (r < 10 ? "0" : "") << r << ": ";
            for (int c = 0; c < mod.get_num_channels(); ++c) {
                std::cout << mod.format_pattern_row_channel(p, r, c) << " | ";
            }
            std::cout << "\n";
        }
    }
}

int main(int argc, char** argv) {
    dump("/home/saxon/ChatGPT/Misc/second-reality-ue/extracted/audio/MUSIC0_dec.S3M", {0, 1, 50});
    dump("/home/saxon/ChatGPT/Misc/second-reality-ue/extracted/audio/MUSIC1_dec.S3M", {73, 39, 50});
    return 0;
}
