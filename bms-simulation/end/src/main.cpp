// ---------------------------------------------------------------------------
// BMS END Layer – Simulated firmware main loop
// Simulates a 14S Li-ion battery pack with full safety monitoring,
// FSM-based state management, CAN output, and embedded logbook.
// ---------------------------------------------------------------------------
#include "battery_model.hpp"
#include "bms_fsm.hpp"
#include "safety_monitor.hpp"
#include "can_publisher.hpp"
#include "logbook.hpp"

#include <iostream>
#include <iomanip>
#include <thread>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <string>

static volatile bool g_running = true;
static void signal_handler(int) { g_running = false; }

int main(int argc, char* argv[]) {
    std::signal(SIGINT,  signal_handler);
    std::signal(SIGTERM, signal_handler);

    // Configurable via env vars
    const double dt_s     = 0.1;                        // 100 ms control cycle
    const int    cycle_ms = 100;
    const std::string can_path =
        std::getenv("CAN_OUTPUT") ? std::getenv("CAN_OUTPUT") : "/data/can_bus.log";
    const std::string log_path =
        std::getenv("LOG_OUTPUT") ? std::getenv("LOG_OUTPUT") : "/data/logbook.log";

    bms::BatteryModel  pack(42);
    bms::SafetyMonitor safety;
    bms::BmsFsm        fsm;
    bms::CanPublisher   can(can_path);
    bms::Logbook        logbook(log_path);

    fsm.set_transition_callback([&](bms::State from, bms::State to) {
        logbook.log_transition(pack.cell(0).timestamp_ms, from, to);
    });

    // Drive profile: alternating discharge / rest / charge phases
    enum Phase { DISCHARGE, REST, CHARGE };
    Phase  phase       = DISCHARGE;
    int    phase_ticks = 0;
    double load_A      = 30.0;  // initial discharge current

    std::cout << "[END] BMS simulator started – 14S/" << bms::BatteryModel::kCapacity_Ah
              << "Ah pack, dt=" << dt_s << "s\n";
    std::cout << "[END] CAN output -> " << can_path << "\n";
    std::cout << "[END] Logbook   -> " << log_path << "\n";

    logbook.log(0, bms::EventSeverity::INFO, "BMS END simulator started");

    while (g_running) {
        // --- Drive profile cycling ---
        ++phase_ticks;
        switch (phase) {
            case DISCHARGE:
                load_A = 30.0 * fsm.derating();
                if (pack.avg_soc() < 20.0 || phase_ticks > 600) {
                    phase = REST; phase_ticks = 0;
                    logbook.log(pack.cell(0).timestamp_ms, bms::EventSeverity::INFO,
                                "Phase -> REST");
                }
                break;
            case REST:
                load_A = 0.0;
                if (phase_ticks > 100) {
                    phase = CHARGE; phase_ticks = 0;
                    logbook.log(pack.cell(0).timestamp_ms, bms::EventSeverity::INFO,
                                "Phase -> CHARGE");
                }
                break;
            case CHARGE:
                load_A = -20.0 * fsm.derating(); // negative = charging
                if (pack.avg_soc() > 90.0 || phase_ticks > 600) {
                    phase = DISCHARGE; phase_ticks = 0;
                    logbook.log(pack.cell(0).timestamp_ms, bms::EventSeverity::INFO,
                                "Phase -> DISCHARGE");
                }
                break;
        }

        // --- Step simulation ---
        pack.step(dt_s, load_A);

        // --- Safety evaluation ---
        auto flags = safety.evaluate(pack);
        fsm.update(flags);

        // --- Publish CAN ---
        can.publish(pack, fsm.current(), flags);

        // --- Console telemetry (every 10 cycles = 1 s) ---
        if (phase_ticks % 10 == 0) {
            std::cout << std::fixed << std::setprecision(2)
                      << "[END] t=" << pack.cell(0).timestamp_ms / 1000.0 << "s"
                      << " Vpack=" << pack.pack_voltage() << "V"
                      << " I=" << pack.pack_current() << "A"
                      << " SOC=" << pack.avg_soc() << "%"
                      << " Tmax=" << pack.max_temperature() << "°C"
                      << " State=" << bms::state_name(fsm.current())
                      << " Derate=" << fsm.derating()
                      << "\n";
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(cycle_ms));
    }

    logbook.log(pack.cell(0).timestamp_ms, bms::EventSeverity::INFO,
                "BMS END simulator stopped");
    std::cout << "[END] Shutdown complete. " << logbook.count() << " events logged.\n";
    return 0;
}
