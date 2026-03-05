# BMS END–EDGE–CLOUD Simulation

> **Energy Management – Architecture END–EDGE–CLOUD**
> Full simulation of an industrial Battery Management System on Ubuntu, from the cell-level firmware to the cloud dashboard.

---

## Architecture Overview

```
┌─────────────────────────────────────────────────────────────────────┐
│                        CLOUD (VPS / Docker)                        │
│  ┌───────────┐   ┌────────────┐   ┌────────────────────────────┐  │
│  │  Telegraf  │──▶│  InfluxDB  │──▶│  Grafana (Dashboard)       │  │
│  │ (Ingest)   │   │ (Storage)  │   │  • Pack V/I/T/SOC/SOH     │  │
│  └─────┬─────┘   └────────────┘   │  • Cell voltages (14S)     │  │
│        │                            │  • FSM state & safety      │  │
│        │                            │  • Anomaly events          │  │
│        │                            │  • Delta-V diagnostics     │  │
│        │                            └────────────────────────────┘  │
│  ┌─────┴──────────┐  ┌──────────┐                                  │
│  │  Mosquitto      │  │  MLOps   │  (SOH recalibration loop)      │
│  │  (MQTT Broker)  │  │ (future) │                                 │
│  └────────────────┘  └──────────┘                                  │
└────────────────────────────────┬────────────────────────────────────┘
                                 │ Line-protocol / MQTT
┌────────────────────────────────┴────────────────────────────────────┐
│                     EDGE (Gateway – Raspberry Pi 5)                 │
│  ┌──────────────┐  ┌───────────┐  ┌──────────┐  ┌──────────────┐  │
│  │ CAN Ingestion│─▶│ Data      │─▶│ Anomaly  │─▶│ MQTT         │  │
│  │              │  │ Pipeline  │  │ Detector │  │ Publisher    │  │
│  └──────────────┘  └───────────┘  └──────────┘  └──────────────┘  │
│                                    Store & Forward (local buffer)   │
└────────────────────────────────┬────────────────────────────────────┘
                                 │ Virtual CAN bus (file)
┌────────────────────────────────┴────────────────────────────────────┐
│                      END (BMS Firmware – MCU)                       │
│  ┌──────────────┐  ┌───────────┐  ┌──────────┐  ┌──────────────┐  │
│  │ Battery Model│─▶│ Safety    │─▶│ BMS FSM  │─▶│ CAN          │  │
│  │ (14S/50Ah)  │  │ Monitor   │  │          │  │ Publisher    │  │
│  └──────────────┘  └───────────┘  └──────────┘  └──────────────┘  │
│                                    Logbook (ring-buffer + file)     │
└─────────────────────────────────────────────────────────────────────┘
```

---

## Quick Start (Ubuntu)

### Prerequisites

- **Ubuntu 22.04+**
- **Docker** & **Docker Compose** v2
- (Optional) **g++ ≥ 13** and **CMake ≥ 3.16** for native builds

### 1. Clone & Launch

```bash
git clone https://github.com/ikandali/imanekandali.github.io.git
cd imanekandali.github.io/bms-simulation

# Build and start the full stack
docker compose up --build -d
```

### 2. Access Services

| Service     | URL                        | Credentials        |
|-------------|----------------------------|---------------------|
| Grafana     | http://localhost:3000      | admin / admin       |
| InfluxDB    | http://localhost:8086      | admin / bmspassword123 |
| MQTT Broker | localhost:1883             | (anonymous)         |

### 3. Observe

- Open **Grafana** → *BMS – END-EDGE-CLOUD Monitoring* dashboard
- Watch pack voltage, current, SOC, SOH, temperatures, cell delta-V, FSM state
- Check the anomaly events table for detected issues

### 4. Stop

```bash
docker compose down -v
```

---

## Native Build (without Docker)

```bash
# Build END layer
cd end && cmake -B build && cmake --build build && cd ..

# Build EDGE layer
cd edge && cmake -B build && cmake --build build && cd ..

# Run (two terminals)
mkdir -p /tmp/bms-data
CAN_OUTPUT=/tmp/bms-data/can_bus.log LOG_OUTPUT=/tmp/bms-data/logbook.log ./end/build/bms_end &
CAN_INPUT=/tmp/bms-data/can_bus.log MQTT_OUTPUT=/tmp/bms-data/mqtt_out.lp ./edge/build/bms_edge &
```

---

## Project Structure

```
bms-simulation/
├── docker-compose.yml          # Full-stack orchestration
├── end/                        # END layer – BMS embedded simulation
│   ├── Dockerfile
│   ├── CMakeLists.txt
│   └── src/
│       ├── main.cpp            # Firmware main loop
│       ├── battery_model.hpp   # Thevenin cell model (14S/50Ah)
│       ├── bms_fsm.hpp         # FSM: INIT→NORMAL→WARNING→FAULT→CRITICAL→RECOVERY
│       ├── safety_monitor.hpp  # OV/UV/OT/UT/OC/SC/ISO checks
│       ├── can_publisher.hpp   # Virtual CAN frame publisher
│       └── logbook.hpp         # Embedded event ring-buffer
├── edge/                       # EDGE layer – Gateway & data engineering
│   ├── Dockerfile
│   ├── CMakeLists.txt
│   └── src/
│       ├── main.cpp            # Gateway main loop
│       ├── can_ingestion.hpp   # CAN log tail reader
│       ├── data_pipeline.hpp   # Frame decoding & structuring
│       ├── anomaly_detector.hpp# Safety + trend anomaly detection
│       └── mqtt_publisher.hpp  # InfluxDB line-protocol publisher
├── cloud/                      # CLOUD layer – TIG stack + MQTT
│   ├── telegraf/telegraf.conf
│   ├── grafana/provisioning/
│   │   ├── datasources/influxdb.yml
│   │   └── dashboards/
│   │       ├── dashboard.yml
│   │       └── bms-dashboard.json
│   ├── influxdb/init.sh
│   └── mosquitto/mosquitto.conf
└── docs/                       # Documentation
    ├── architecture.md
    ├── safety-states.md
    └── hazard-log.md
```

---

## END Layer Details

### Battery Model
- **14S / 50 Ah** Li-ion pack (Thevenin equivalent)
- OCV curve: 3rd-degree polynomial approximation
- Coulomb-counting SOC estimation
- I²R thermal model with ambient cooling
- Gaussian noise injection for realism

### Safety Monitor
Threshold-based checks:

| Check | Threshold | Action |
|-------|-----------|--------|
| Overvoltage (OV)  | > 4.25 V/cell  | FAULT  |
| Undervoltage (UV) | < 2.80 V/cell  | FAULT  |
| Overtemperature    | > 60 °C        | FAULT  |
| Undertemperature   | < −10 °C       | WARNING|
| Overcurrent (OC)  | > 120 A        | FAULT  |
| Short-circuit (SC) | > 250 A       | CRITICAL|

### Finite State Machine
```
INIT ──▶ NORMAL ──▶ WARNING ──▶ FAULT ──▶ CRITICAL
                  ◀──          ◀──        │
                      RECOVERY ◀──────────┘
```

Derating: NORMAL=100%, WARNING=80%, RECOVERY=50%, FAULT=30%, CRITICAL/INIT=0%

---

## EDGE Layer Details

### Data Pipeline
1. **CAN Ingestion** – tail-follow on shared log file
2. **Frame Decoding** – structured telemetry record
3. **Anomaly Detection** – 5 types: safety flags, voltage drift, thermal runaway, SOC inconsistency, SOH degradation
4. **MQTT Publishing** – InfluxDB line-protocol output
5. **Store & Forward** – local CSV backup for network resilience

---

## CLOUD Layer Details

### TIG Stack (Telegraf + InfluxDB + Grafana)
- **Telegraf**: tail input plugin, reads line-protocol from EDGE output
- **InfluxDB 2.7**: time-series storage with infinite retention
- **Grafana 11**: pre-provisioned dashboard with 10 panels

### Dashboard Panels
1. Pack Voltage (V) – time series
2. Pack Current (A) – time series
3. SOC gauge (%)
4. SOH gauge (%)
5. Temperature Max & Avg (°C) – time series
6. Cell Voltages 14S – time series
7. FSM State – stat panel
8. Safety Flags – stat panel
9. Anomaly Events – table
10. Delta-V Cell Imbalance – time series

---

## Safety Analysis (Docs)

See the `docs/` folder for:
- **architecture.md** – Detailed END-EDGE-CLOUD architecture description
- **safety-states.md** – FSM states, transitions, derating logic
- **hazard-log.md** – Hazard log, AMDEC, FTA references, SG matrix

---

## Technologies

| Layer | Technology |
|-------|------------|
| END   | C++17, CMake, Thevenin model, FSM, CAN simulation |
| EDGE  | C++17, CMake, anomaly detection, line-protocol, store-and-forward |
| CLOUD | Docker Compose, InfluxDB 2.7, Telegraf 1.31, Grafana 11, Mosquitto |

---

## License

This project is part of an academic end-of-studies project (PFE).
