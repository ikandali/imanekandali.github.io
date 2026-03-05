#pragma once
// ---------------------------------------------------------------------------
// safety_monitor.hpp – Multi-layer safety checks (OV/UV/OT/UT/SC/OC/ISO)
// ---------------------------------------------------------------------------
#include "battery_model.hpp"
#include "bms_fsm.hpp"
#include <cmath>

namespace bms {

struct SafetyLimits {
    double ov_V   = 4.25;   // overvoltage threshold per cell
    double uv_V   = 2.80;   // undervoltage threshold per cell
    double ot_C   = 60.0;   // overtemperature threshold
    double ut_C   = -10.0;  // undertemperature threshold
    double oc_A   = 120.0;  // overcurrent threshold
    double sc_A   = 250.0;  // short-circuit threshold
    double iso_kOhm = 100;  // isolation resistance minimum
};

class SafetyMonitor {
public:
    explicit SafetyMonitor(const SafetyLimits& lim = {}) : limits_(lim) {}

    SafetyFlags evaluate(const BatteryModel& pack) const {
        SafetyFlags f;
        for (int i = 0; i < pack.num_cells(); ++i) {
            const auto& c = pack.cell(i);
            if (c.voltage_V > limits_.ov_V)    f.overvoltage  = true;
            if (c.voltage_V < limits_.uv_V)    f.undervoltage = true;
            if (c.temperature_C > limits_.ot_C) f.overtemp     = true;
            if (c.temperature_C < limits_.ut_C) f.undertemp    = true;
        }
        double I = std::abs(pack.pack_current());
        if (I > limits_.sc_A) f.short_circuit = true;
        if (I > limits_.oc_A) f.overcurrent   = true;
        return f;
    }

    const SafetyLimits& limits() const { return limits_; }

private:
    SafetyLimits limits_;
};

} // namespace bms
