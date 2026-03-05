#pragma once
// ---------------------------------------------------------------------------
// logbook.hpp – Embedded event logbook (ring buffer, persisted to file)
// ---------------------------------------------------------------------------
#include "bms_fsm.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <fstream>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace bms {

enum class EventSeverity : uint8_t { INFO, WARNING, FAULT, CRITICAL };

inline const char* severity_name(EventSeverity s) {
    switch (s) {
        case EventSeverity::INFO:     return "INFO";
        case EventSeverity::WARNING:  return "WARN";
        case EventSeverity::FAULT:    return "FAULT";
        case EventSeverity::CRITICAL: return "CRIT";
    }
    return "?";
}

struct LogEntry {
    uint64_t      timestamp_ms = 0;
    EventSeverity severity     = EventSeverity::INFO;
    char          message[128] = {};
};

class Logbook {
public:
    static constexpr size_t kMaxEntries = 256;

    explicit Logbook(const std::string& path) : path_(path) {}

    void log(uint64_t ts, EventSeverity sev, const std::string& msg) {
        auto& e = entries_[head_];
        e.timestamp_ms = ts;
        e.severity     = sev;
        auto len = std::min(msg.size(), sizeof(e.message) - 1);
        msg.copy(e.message, len);
        e.message[len] = '\0';
        head_ = (head_ + 1) % kMaxEntries;
        if (count_ < kMaxEntries) ++count_;

        // Append to file
        std::ofstream out(path_, std::ios::app);
        if (out) {
            out << "[" << ts << "ms] "
                << severity_name(sev) << " " << msg << "\n";
        }
    }

    void log_transition(uint64_t ts, State from, State to) {
        std::ostringstream os;
        os << "FSM " << state_name(from) << " -> " << state_name(to);
        auto sev = EventSeverity::INFO;
        if (to == State::FAULT)    sev = EventSeverity::FAULT;
        if (to == State::CRITICAL) sev = EventSeverity::CRITICAL;
        if (to == State::WARNING)  sev = EventSeverity::WARNING;
        log(ts, sev, os.str());
    }

    size_t count() const { return count_; }

private:
    std::array<LogEntry, kMaxEntries> entries_{};
    size_t head_  = 0;
    size_t count_ = 0;
    std::string path_;
};

} // namespace bms
