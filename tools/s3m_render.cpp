#include <libopenmpt/libopenmpt.hpp>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

struct WavHeader {
    char riff[4] = {'R','I','F','F'};
    uint32_t chunkSize = 0;
    char wave[4] = {'W','A','V','E'};
    char fmt[4] = {'f','m','t',' '};
    uint32_t subchunk1Size = 16;
    uint16_t audioFormat = 1;
    uint16_t numChannels = 2;
    uint32_t sampleRate = 48000;
    uint32_t byteRate = 48000 * 2 * 2;
    uint16_t blockAlign = 4;
    uint16_t bitsPerSample = 16;
    char data[4] = {'d','a','t','a'};
    uint32_t subchunk2Size = 0;
};

struct OrderEvent {
    int order;
    int pattern;
    int row;
    double timeSec;
    uint64_t sampleOffset;
};

void render_subsong(const std::string& s3mPath, int subsongIdx, bool patchTempo78,
                    const std::string& wavOut, const std::string& jsonOut) {
    std::ifstream ifs(s3mPath, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    if (patchTempo78 && bytes.size() > 50) {
        bytes[50] = 0x78; // STARTMUS.C: module[50] = 0x78 (120 BPM)
    }

    openmpt::module mod(bytes.data(), bytes.size());
    mod.select_subsong(subsongIdx);
    mod.set_repeat_count(0);
    mod.set_render_param(openmpt::module::RENDER_INTERPOLATIONFILTER_LENGTH, 8);
    mod.set_render_param(openmpt::module::RENDER_STEREOSEPARATION_PERCENT, 100);
    mod.set_render_param(openmpt::module::RENDER_MASTERGAIN_MILLIBEL, 150);

    const int sampleRate = 48000;
    const size_t blockFrames = 256;
    std::vector<int16_t> buf(blockFrames * 2);
    std::vector<int16_t> allPcm;
    allPcm.reserve(sampleRate * 2 * 480);

    std::vector<OrderEvent> events;
    int lastOrder = -1;
    int lastRow = -1;
    uint64_t totalFrames = 0;
    const uint64_t maxFrames = sampleRate * 500ULL;

    while (totalFrames < maxFrames) {
        int curOrder = mod.get_current_order();
        int curPattern = mod.get_current_pattern();
        int curRow = mod.get_current_row();

        if (curOrder != lastOrder || (curRow == 0 && lastRow != 0)) {
            events.push_back({curOrder, curPattern, curRow, (double)totalFrames / sampleRate, totalFrames});
        }
        lastOrder = curOrder;
        lastRow = curRow;

        size_t count = mod.read_interleaved_stereo(sampleRate, blockFrames, buf.data());
        if (count == 0) break;
        allPcm.insert(allPcm.end(), buf.begin(), buf.begin() + count * 2);
        totalFrames += count;
    }

    WavHeader hdr;
    hdr.sampleRate = sampleRate;
    hdr.byteRate = sampleRate * 2 * 2;
    hdr.subchunk2Size = (uint32_t)(allPcm.size() * sizeof(int16_t));
    hdr.chunkSize = 36 + hdr.subchunk2Size;

    std::ofstream ofs(wavOut, std::ios::binary);
    ofs.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
    ofs.write(reinterpret_cast<const char*>(allPcm.data()), allPcm.size() * sizeof(int16_t));
    ofs.close();

    std::ofstream jfs(jsonOut);
    jfs << "{\n";
    jfs << "  \"source\": \"" << s3mPath << "\",\n";
    jfs << "  \"subsong\": " << subsongIdx << ",\n";
    jfs << "  \"sampleRate\": " << sampleRate << ",\n";
    jfs << "  \"totalFrames\": " << totalFrames << ",\n";
    jfs << "  \"durationSec\": " << ((double)totalFrames / sampleRate) << ",\n";
    jfs << "  \"events\": [\n";
    for (size_t i = 0; i < events.size(); ++i) {
        const auto& e = events[i];
        jfs << "    {\"order\": " << e.order << ", \"pattern\": " << e.pattern
            << ", \"row\": " << e.row << ", \"time\": " << e.timeSec << "}";
        if (i + 1 < events.size()) jfs << ",";
        jfs << "\n";
    }
    jfs << "  ]\n}\n";
    jfs.close();

    std::cout << "Rendered " << wavOut << ": " << ((double)totalFrames / sampleRate)
              << "s (" << events.size() << " order events)\n";
}

int main(int argc, char** argv) {
    std::string dir = "/home/saxon/ChatGPT/Misc/second-reality-ue/extracted/audio";
    render_subsong(dir + "/MUSIC0_dec.S3M", 0, true,
                   dir + "/Music0_Intro.wav", dir + "/Music0_Intro_timing.json");
    render_subsong(dir + "/MUSIC1_dec.S3M", 0, false,
                   dir + "/Music1_Main.wav", dir + "/Music1_Main_timing.json");
    render_subsong(dir + "/MUSIC0_dec.S3M", 1, true,
                   dir + "/Music0_End.wav", dir + "/Music0_End_timing.json");
    return 0;
}
