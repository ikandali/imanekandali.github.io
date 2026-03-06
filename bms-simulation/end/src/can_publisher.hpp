#pragma once
// ---------------------------------------------------------------------------
// can_publisher.hpp – Virtual CAN publisher (writes to a shared file / pipe)
// Simulates ISO-CAN frame output from the BMS END layer
// ---------------------------------------------------------------------------
#include "battery_model.hpp"
#include "bms_fsm.hpp"
#include <string>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstdint>

namespace bms {

// CAN frame IDs (simplified)
constexpr uint32_t CAN_ID_PACK_STATUS   = 0x100;
constexpr uint32_t CAN_ID_CELL_VOLTAGE  = 0x110; // + cell index
constexpr uint32_t CAN_ID_TEMPERATURE   = 0x120;
constexpr uint32_t CAN_ID_SOC_SOH       = 0x130;
constexpr uint32_t CAN_ID_SAFETY        = 0x140;

struct CanFrame {
    uint32_t    id;
    uint8_t     dlc;
    uint8_t     data[8];
    uint64_t    timestamp_ms;

    std::string to_string() const {
        std::ostringstream os;
        os << "(" << std::dec << timestamp_ms << ") "
           << std::hex << std::uppercase
           << std::setfill('0') << std::setw(3) << id
           << " [" << std::dec << static_cast<int>(dlc) << "]";
        for (int i = 0; i < dlc; ++i)
            os << " " << std::hex << std::setfill('0') << std::setw(2)
               << static_cast<int>(data[i]);
        return os.str();
    }
};

class CanPublisher {
public:
    explicit CanPublisher(const std::string& path)
        : path_(path) {}

    void publish(const BatteryModel& pack, State fsm_state,
                 const SafetyFlags& flags) {
        std::ofstream out(path_, std::ios::app);
        if (!out) return;

        uint64_t ts = pack.cell(0).timestamp_ms;

        // Pack status frame
        {
            CanFrame f{};
            f.id  = CAN_ID_PACK_STATUS;
            f.dlc = 8;
            f.timestamp_ms = ts;
            auto pv = static_cast<uint16_t>(pack.pack_voltage() * 100);
            auto pi = static_cast<int16_t>(pack.pack_current() * 10);
            f.data[0] = pv >> 8; f.data[1] = pv & 0xFF;
            f.data[2] = (pi >> 8) & 0xFF; f.data[3] = pi & 0xFF;
            f.data[4] = static_cast<uint8_t>(fsm_state);
            out << f.to_string() << "\n";
        }

        // Per-cell voltages (2 cells per frame)
        for (int i = 0; i < pack.num_cells(); i += 2) {
            CanFrame f{};
            f.id  = CAN_ID_CELL_VOLTAGE + (i / 2);
            f.dlc = 4;
            f.timestamp_ms = ts;
            auto v0 = static_cast<uint16_t>(pack.cell(i).voltage_V * 1000);
            auto v1 = (i + 1 < pack.num_cells())
                     ? static_cast<uint16_t>(pack.cell(i + 1).voltage_V * 1000)
                     : uint16_t(0);
            f.data[0] = v0 >> 8; f.data[1] = v0 & 0xFF;
            f.data[2] = v1 >> 8; f.data[3] = v1 & 0xFF;
            out << f.to_string() << "\n";
        }

        // Temperature frame
        {
            CanFrame f{};
            f.id  = CAN_ID_TEMPERATURE;
            f.dlc = 4;
            f.timestamp_ms = ts;
            auto tmax = static_cast<int16_t>(pack.max_temperature() * 10);
            auto tavg = static_cast<int16_t>(
                (pack.cell(0).temperature_C + pack.cell(pack.num_cells() - 1).temperature_C) / 2 * 10);
            f.data[0] = (tmax >> 8) & 0xFF; f.data[1] = tmax & 0xFF;
            f.data[2] = (tavg >> 8) & 0xFF; f.data[3] = tavg & 0xFF;
            out << f.to_string() << "\n";
        }

        // SOC/SOH frame
        {
            CanFrame f{};
            f.id  = CAN_ID_SOC_SOH;
            f.dlc = 4;
            f.timestamp_ms = ts;
            auto soc = static_cast<uint16_t>(pack.avg_soc() * 100);
            auto soh = static_cast<uint16_t>(pack.cell(0).soh_pct * 100);
            f.data[0] = soc >> 8; f.data[1] = soc & 0xFF;
            f.data[2] = soh >> 8; f.data[3] = soh & 0xFF;
            out << f.to_string() << "\n";
        }

        // Safety flags
        {
            CanFrame f{};
            f.id  = CAN_ID_SAFETY;
            f.dlc = 1;
            f.timestamp_ms = ts;
            uint8_t b = 0;
            if (flags.overvoltage)   b |= 0x01;
            if (flags.undervoltage)  b |= 0x02;
            if (flags.overtemp)      b |= 0x04;
            if (flags.undertemp)     b |= 0x08;
            if (flags.overcurrent)   b |= 0x10;
            if (flags.short_circuit) b |= 0x20;
            if (flags.isolation_fail) b |= 0x40;
            if (flags.sensor_fault)  b |= 0x80;
            f.data[0] = b;
            out << f.to_string() << "\n";
        }

        out.flush();
    }

private:
    std::string path_;
};

} // namespace bms
