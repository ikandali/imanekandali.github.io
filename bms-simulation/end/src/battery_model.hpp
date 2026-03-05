#pragma once
// ---------------------------------------------------------------------------
// battery_model.hpp – Simulated Li-ion cell / pack model
// Part of BMS END-EDGE-CLOUD simulation – END layer
// ---------------------------------------------------------------------------
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>

namespace bms {

struct CellState {
    double voltage_V    = 3.7;   // cell voltage (V)
    double current_A    = 0.0;   // pack current (A) positive = discharge
    double temperature_C = 25.0; // cell temperature (°C)
    double soc_pct      = 80.0;  // state of charge (%)
    double soh_pct      = 100.0; // state of health (%)
    uint64_t timestamp_ms = 0;
};

// Simple Thevenin-equivalent cell model with thermal coupling
class BatteryModel {
public:
    static constexpr int    kNumCells      = 14;       // 14S pack
    static constexpr double kCapacity_Ah   = 50.0;
    static constexpr double kRinternal_Ohm = 0.015;
    static constexpr double kThermalMass   = 12.0;     // J/°C
    static constexpr double kCoolRate      = 0.05;     // °C/s ambient cooling

    explicit BatteryModel(unsigned seed = 42)
        : rng_(seed), noise_(0.0, 0.002) {}

    void step(double dt_s, double load_A) {
        for (int i = 0; i < kNumCells; ++i) {
            auto& c = cells_[i];
            c.current_A = load_A;

            // SOC integration (coulomb counting)
            double dQ = load_A * dt_s / 3600.0;
            c.soc_pct -= (dQ / kCapacity_Ah) * 100.0;
            c.soc_pct = std::clamp(c.soc_pct, 0.0, 100.0);

            // OCV curve approximation (simplified polynomial)
            double soc = c.soc_pct / 100.0;
            double ocv = 3.0 + 1.2 * soc - 0.3 * soc * soc + 0.1 * soc * soc * soc;

            // Terminal voltage with IR drop + noise
            c.voltage_V = ocv - kRinternal_Ohm * load_A + noise_(rng_);

            // Thermal model: I²R heating – ambient cooling
            double heat = kRinternal_Ohm * load_A * load_A;
            double cool = kCoolRate * (c.temperature_C - ambient_C_);
            c.temperature_C += (heat / kThermalMass - cool) * dt_s;

            // Very slow SOH degradation per cycle
            if (load_A > 0)
                c.soh_pct -= 1e-7 * std::abs(load_A) * dt_s;

            c.timestamp_ms = tick_ms_;
        }
        tick_ms_ += static_cast<uint64_t>(dt_s * 1000);
    }

    const CellState& cell(int idx) const { return cells_[idx]; }
    int              num_cells() const   { return kNumCells; }
    double           pack_voltage() const {
        double v = 0;
        for (auto& c : cells_) v += c.voltage_V;
        return v;
    }
    double pack_current()   const { return cells_[0].current_A; }
    double avg_soc()        const {
        double s = 0;
        for (auto& c : cells_) s += c.soc_pct;
        return s / kNumCells;
    }
    double max_temperature() const {
        double t = -999;
        for (auto& c : cells_) t = std::max(t, c.temperature_C);
        return t;
    }

    void set_ambient(double t) { ambient_C_ = t; }

private:
    CellState cells_[kNumCells]{};
    double    ambient_C_ = 25.0;
    uint64_t  tick_ms_   = 0;
    std::mt19937              rng_;
    std::normal_distribution<> noise_;
};

} // namespace bms
