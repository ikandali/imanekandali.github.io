// ---------------------------------------------------------------------------
// BMS EDGE Layer – Gateway & Data Engineering main loop
// Ingests CAN from END, cleans data, detects anomalies, publishes to MQTT/Cloud
// ---------------------------------------------------------------------------
#include "can_ingestion.hpp"
#include "data_pipeline.hpp"
#include "anomaly_detector.hpp"
#include "mqtt_publisher.hpp"

#include <iostream>
#include <iomanip>
#include <thread>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <fstream>

static volatile bool g_running = true;
static void signal_handler(int) { g_running = false; }

int main() {
    std::signal(SIGINT,  signal_handler);
    std::signal(SIGTERM, signal_handler);

    const std::string can_path  =
        std::getenv("CAN_INPUT")  ? std::getenv("CAN_INPUT")  : "/data/can_bus.log";
    const std::string mqtt_path =
        std::getenv("MQTT_OUTPUT") ? std::getenv("MQTT_OUTPUT") : "/data/mqtt_out.lp";
    const std::string store_path =
        std::getenv("STORE_PATH") ? std::getenv("STORE_PATH") : "/data/edge_store.lp";

    edge::CanIngestion     ingestion(can_path);
    edge::DataPipeline     pipeline;
    edge::AnomalyDetector  detector;
    edge::MqttPublisher    publisher(mqtt_path);

    // Store-and-forward buffer (resilience)
    std::ofstream store_file(store_path, std::ios::app);

    std::cout << "[EDGE] Gateway started\n"
              << "[EDGE] CAN input   <- " << can_path << "\n"
              << "[EDGE] MQTT output -> " << mqtt_path << "\n"
              << "[EDGE] Local store -> " << store_path << "\n";

    int cycle = 0;
    while (g_running) {
        // 1. Ingest new CAN frames
        auto frames = ingestion.read_new();

        if (!frames.empty()) {
            // 2. Data pipeline: clean & structure
            auto rec = pipeline.process(frames);

            if (rec.valid) {
                // 3. Anomaly detection
                auto anomalies = detector.check(rec);

                // 4. Publish to MQTT (cloud-bound)
                publisher.publish(rec, anomalies);

                // 5. Store-and-forward (local backup)
                if (store_file) {
                    store_file << rec.timestamp_ms << ","
                               << rec.pack_voltage << ","
                               << rec.pack_current << ","
                               << rec.soc_pct << ","
                               << rec.soh_pct << ","
                               << rec.temp_max << ","
                               << static_cast<int>(rec.fsm_state) << ","
                               << static_cast<int>(rec.safety_flags) << "\n";
                    store_file.flush();
                }

                // 6. Log anomalies
                for (auto& a : anomalies) {
                    std::cout << "[EDGE-ANOMALY] " << edge::anomaly_name(a.type)
                              << ": " << a.description << "\n";
                }

                // Periodic summary
                if (++cycle % 10 == 0) {
                    std::cout << std::fixed << std::setprecision(2)
                              << "[EDGE] Cycle " << cycle
                              << " | Vpack=" << rec.pack_voltage
                              << " I=" << rec.pack_current
                              << " SOC=" << rec.soc_pct
                              << " Tmax=" << rec.temp_max
                              << " ΔV=" << edge::DataPipeline::delta_v(rec)
                              << "\n";
                }
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    std::cout << "[EDGE] Shutdown. " << publisher.message_count()
              << " messages published.\n";
    return 0;
}
