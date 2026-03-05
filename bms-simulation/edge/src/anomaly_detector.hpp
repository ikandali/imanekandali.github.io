#pragma once
// ---------------------------------------------------------------------------
// anomaly_detector.hpp – Edge-level anomaly detection (safety + trend)
// ---------------------------------------------------------------------------
#include "data_pipeline.hpp"
#include <deque>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>

namespace edge {

enum class AnomalyType : uint8_t {
    NONE,
    SAFETY_FLAG,        // Direct safety flag raised
    VOLTAGE_DRIFT,      // Cell delta-V exceeds threshold
    THERMAL_RUNAWAY,    // Temperature rising too fast
    SOC_INCONSISTENCY,  // SOC jump > threshold
    SOH_DEGRADATION     // SOH drop rate abnormal
};

inline const char* anomaly_name(AnomalyType t) {
    switch (t) {
        case AnomalyType::NONE:             return "NONE";
        case AnomalyType::SAFETY_FLAG:      return "SAFETY_FLAG";
        case AnomalyType::VOLTAGE_DRIFT:    return "VOLTAGE_DRIFT";
        case AnomalyType::THERMAL_RUNAWAY:  return "THERMAL_RUNAWAY";
        case AnomalyType::SOC_INCONSISTENCY:return "SOC_INCONSISTENCY";
        case AnomalyType::SOH_DEGRADATION:  return "SOH_DEGRADATION";
    }
    return "UNKNOWN";
}

struct Anomaly {
    AnomalyType type       = AnomalyType::NONE;
    double      value      = 0;
    std::string description;
    uint64_t    timestamp_ms = 0;
};

class AnomalyDetector {
public:
    struct Thresholds {
        double delta_v_max       = 0.15;   // V – max cell imbalance
        double temp_rate_max     = 2.0;    // °C/s – thermal runaway indicator
        double soc_jump_max      = 5.0;    // % – single-step SOC jump
        double soh_drop_rate_max = 0.01;   // %/s
    };

    AnomalyDetector() : th_() {}
    explicit AnomalyDetector(const Thresholds& th) : th_(th) {}

    std::vector<Anomaly> check(const TelemetryRecord& rec) {
        std::vector<Anomaly> result;

        // 1. Direct safety flags
        if (rec.safety_flags != 0) {
            Anomaly a;
            a.type = AnomalyType::SAFETY_FLAG;
            a.value = rec.safety_flags;
            std::ostringstream oss;
            oss << "Safety flag(s) active: 0x" << std::hex
                << static_cast<int>(rec.safety_flags);
            a.description = oss.str();
            a.timestamp_ms = rec.timestamp_ms;
            result.push_back(a);
        }

        // 2. Cell voltage drift (delta-V)
        double dv = DataPipeline::delta_v(rec);
        if (dv > th_.delta_v_max) {
            Anomaly a;
            a.type = AnomalyType::VOLTAGE_DRIFT;
            a.value = dv;
            a.description = "Cell delta-V=" + std::to_string(dv) + "V";
            a.timestamp_ms = rec.timestamp_ms;
            result.push_back(a);
        }

        // 3. Thermal runaway detection (rate of rise)
        if (!history_.empty()) {
            auto& prev = history_.back();
            double dt_s = (rec.timestamp_ms - prev.timestamp_ms) / 1000.0;
            if (dt_s > 0) {
                double rate = (rec.temp_max - prev.temp_max) / dt_s;
                if (rate > th_.temp_rate_max) {
                    Anomaly a;
                    a.type = AnomalyType::THERMAL_RUNAWAY;
                    a.value = rate;
                    a.description = "Temp rise rate=" + std::to_string(rate) + "°C/s";
                    a.timestamp_ms = rec.timestamp_ms;
                    result.push_back(a);
                }
            }
        }

        // 4. SOC consistency
        if (!history_.empty()) {
            double jump = std::abs(rec.soc_pct - history_.back().soc_pct);
            if (jump > th_.soc_jump_max) {
                Anomaly a;
                a.type = AnomalyType::SOC_INCONSISTENCY;
                a.value = jump;
                a.description = "SOC jump=" + std::to_string(jump) + "%";
                a.timestamp_ms = rec.timestamp_ms;
                result.push_back(a);
            }
        }

        // Keep rolling history
        history_.push_back(rec);
        if (history_.size() > kHistorySize)
            history_.pop_front();

        return result;
    }

private:
    static constexpr size_t kHistorySize = 60;
    Thresholds th_;
    std::deque<TelemetryRecord> history_;
};

} // namespace edge
