#pragma once
// ---------------------------------------------------------------------------
// mqtt_publisher.hpp – Publishes telemetry to MQTT broker as JSON
// Uses a simple TCP socket (no external MQTT lib needed in simulation)
// Format compatible with Telegraf mqtt_consumer input plugin
// ---------------------------------------------------------------------------
#include "data_pipeline.hpp"
#include "anomaly_detector.hpp"
#include <string>
#include <sstream>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <cstdlib>
#include <chrono>

namespace edge {

class MqttPublisher {
public:
    // In simulation mode we write JSON payloads to a file that Telegraf reads
    explicit MqttPublisher(const std::string& output_path)
        : path_(output_path) {}

    void publish(const TelemetryRecord& rec,
                 const std::vector<Anomaly>& anomalies) {
        // Build InfluxDB line-protocol compatible output
        // measurement,tag=value field1=v1,field2=v2 timestamp
        std::ostringstream lp;

        // Use wall-clock time so InfluxDB timestamps are current (not epoch-zero)
        auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();

        // Main telemetry line (fsm_state as field for proper Flux querying)
        lp << "bms_telemetry"
           << ",pack=pack01"
           << " "
           << "pack_voltage=" << std::fixed << std::setprecision(3) << rec.pack_voltage
           << ",pack_current=" << rec.pack_current
           << ",soc=" << rec.soc_pct
           << ",soh=" << rec.soh_pct
           << ",temp_max=" << rec.temp_max
           << ",temp_avg=" << rec.temp_avg
           << ",fsm_state=" << static_cast<int>(rec.fsm_state) << "i"
           << ",safety_flags=" << static_cast<int>(rec.safety_flags) << "i"
           << ",delta_v=" << DataPipeline::delta_v(rec);

        // Add cell voltages
        for (int i = 0; i < 14; ++i) {
            lp << ",cell_v" << i << "=" << rec.cell_voltages[i];
        }

        lp << " " << now_ns; // wall-clock nanosecond timestamp
        lp << "\n";

        // Anomaly events
        for (auto& a : anomalies) {
            lp << "bms_anomaly"
               << ",pack=pack01"
               << ",type=" << anomaly_name(a.type)
               << " "
               << "value=" << a.value
               << " " << now_ns << "\n";
        }

        // Append to output file
        std::ofstream out(path_, std::ios::app);
        if (out) {
            out << lp.str();
            out.flush();
        }

        ++msg_count_;
        if (msg_count_ % 10 == 0) {
            std::cout << "[EDGE-MQTT] Published " << msg_count_
                      << " messages (last ts=" << rec.timestamp_ms << "ms)\n";
        }
    }

    size_t message_count() const { return msg_count_; }

private:
    std::string path_;
    size_t msg_count_ = 0;
};

} // namespace edge
