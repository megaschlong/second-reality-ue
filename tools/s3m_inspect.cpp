#include <libopenmpt/libopenmpt.hpp>
#include <fstream>
#include <iostream>
#include <vector>

void inspect(const char* path) {
    std::ifstream ifs(path, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    openmpt::module mod(bytes.data(), bytes.size());
    std::cout << "=== " << path << " ===\n";
    std::cout << "Title: " << mod.get_metadata("title") << "\n";
    std::cout << "Warnings: " << mod.get_metadata("warnings") << "\n";
    std::cout << "Orders: " << mod.get_num_orders() << " Subsongs: " << mod.get_num_subsongs() << "\n";
    for (int s = 0; s < mod.get_num_subsongs(); ++s) {
        mod.select_subsong(s);
        std::cout << "  Subsong " << s << ": duration=" << mod.get_duration_seconds()
                  << "s, startOrder=" << mod.get_current_order()
                  << " pat=" << mod.get_current_pattern() << "\n";
    }
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) inspect(argv[i]);
    return 0;
}
