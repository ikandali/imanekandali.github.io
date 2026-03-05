#pragma once
// ---------------------------------------------------------------------------
// data_pipeline.hpp – Data cleaning, synchronisation & structuring
// Converts raw CAN frames into normalised telemetry records
// ---------------------------------------------------------------------------
#include "can_ingestion.hpp"
#include <cmath>
#include <string>
#include <map>

namespace edge {

struct TelemetryRecord {
    uint64_t timestamp_ms  = 0;
    double   pack_voltage  = 0;
    double   pack_current  = 0;
    double   soc_pct       = 0;
    double   soh_pct       = 0;
    double   temp_max      = 0;
    double   temp_avg      = 0;
    uint8_t  fsm_state     = 0;
    uint8_t  safety_flags  = 0;
    double   cell_voltages[14] = {};
    bool     valid         = false;
};

// Decodes CAN IDs defined in END layer
constexpr uint32_t CAN_ID_PACK_STATUS  = 0x100;
constexpr uint32_t CAN_ID_CELL_VOLTAGE = 0x110;
constexpr uint32_t CAN_ID_TEMPERATURE  = 0x120;
constexpr uint32_t CAN_ID_SOC_SOH      = 0x130;
constexpr uint32_t CAN_ID_SAFETY       = 0x140;

class DataPipeline {
public:
    // Feed a batch of frames and produce a merged telemetry record
    TelemetryRecord process(const std::vector<ParsedFrame>& frames) {
        TelemetryRecord rec{};
        bool got_pack = false, got_soc = false;

        for (auto& f : frames) {
            rec.timestamp_ms = std::max(rec.timestamp_ms, f.timestamp_ms);

            if (f.id == CAN_ID_PACK_STATUS && f.dlc >= 5) {
                rec.pack_voltage = ((f.data[0] << 8) | f.data[1]) / 100.0;
                int16_t raw_i = static_cast<int16_t>((f.data[2] << 8) | f.data[3]);
                rec.pack_current = raw_i / 10.0;
                rec.fsm_state    = f.data[4];
                got_pack = true;
            }
            else if (f.id >= CAN_ID_CELL_VOLTAGE &&
                     f.id < CAN_ID_CELL_VOLTAGE + 7 && f.dlc >= 4) {
                int base = (f.id - CAN_ID_CELL_VOLTAGE) * 2;
                rec.cell_voltages[base]     = ((f.data[0] << 8) | f.data[1]) / 1000.0;
                rec.cell_voltages[base + 1] = ((f.data[2] << 8) | f.data[3]) / 1000.0;
            }
            else if (f.id == CAN_ID_TEMPERATURE && f.dlc >= 4) {
                int16_t tmax = static_cast<int16_t>((f.data[0] << 8) | f.data[1]);
                int16_t tavg = static_cast<int16_t>((f.data[2] << 8) | f.data[3]);
                rec.temp_max = tmax / 10.0;
                rec.temp_avg = tavg / 10.0;
            }
            else if (f.id == CAN_ID_SOC_SOH && f.dlc >= 4) {
                rec.soc_pct = ((f.data[0] << 8) | f.data[1]) / 100.0;
                rec.soh_pct = ((f.data[2] << 8) | f.data[3]) / 100.0;
                got_soc = true;
            }
            else if (f.id == CAN_ID_SAFETY && f.dlc >= 1) {
                rec.safety_flags = f.data[0];
            }
        }
        rec.valid = got_pack && got_soc;
        return rec;
    }

    // Compute delta-V across cells for diagnostic
    static double delta_v(const TelemetryRecord& r, int num_cells = 14) {
        double vmin = 9999, vmax = -9999;
        for (int i = 0; i < num_cells; ++i) {
            if (r.cell_voltages[i] > 0) {
                vmin = std::min(vmin, r.cell_voltages[i]);
                vmax = std::max(vmax, r.cell_voltages[i]);
            }
        }
        return (vmax > vmin) ? (vmax - vmin) : 0;
    }
};

} // namespace edge
