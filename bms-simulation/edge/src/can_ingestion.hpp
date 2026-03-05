#pragma once
// ---------------------------------------------------------------------------
// can_ingestion.hpp – Reads CAN frames from the shared log (END → EDGE)
// ---------------------------------------------------------------------------
#include <string>
#include <fstream>
#include <vector>
#include <cstdint>
#include <sstream>
#include <iostream>
#include <thread>
#include <chrono>

namespace edge {

struct ParsedFrame {
    uint64_t timestamp_ms = 0;
    uint32_t id           = 0;
    uint8_t  dlc          = 0;
    uint8_t  data[8]      = {};
};

class CanIngestion {
public:
    explicit CanIngestion(const std::string& path)
        : path_(path) {}

    // Read new frames since last read (tail-follow mode)
    std::vector<ParsedFrame> read_new() {
        std::vector<ParsedFrame> frames;
        std::ifstream in(path_);
        if (!in) return frames;

        // Skip to our last position
        in.seekg(last_pos_);
        std::string line;
        while (std::getline(in, line)) {
            auto f = parse_line(line);
            if (f.dlc > 0)
                frames.push_back(f);
        }
        last_pos_ = in.tellg();
        if (last_pos_ < 0) last_pos_ = 0;
        return frames;
    }

private:
    static ParsedFrame parse_line(const std::string& line) {
        ParsedFrame f{};
        if (line.empty() || line[0] != '(') return f;

        // Format: (timestamp) ID [DLC] D0 D1 ...
        std::istringstream ss(line);
        char paren;
        ss >> paren >> f.timestamp_ms >> paren; // (ts)
        ss >> std::hex >> f.id;

        char bracket;
        int dlc;
        ss >> bracket >> dlc >> bracket; // [DLC]
        f.dlc = static_cast<uint8_t>(dlc);

        for (int i = 0; i < f.dlc && i < 8; ++i) {
            unsigned val;
            ss >> val;
            f.data[i] = static_cast<uint8_t>(val);
        }
        return f;
    }

    std::string path_;
    std::streampos last_pos_ = 0;
};

} // namespace edge
