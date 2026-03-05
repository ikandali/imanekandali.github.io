# Hazard Log – BMS END-EDGE-CLOUD

## 1. Hazard Log (Registre des dangers)

| ID | Hazard | Layer | Severity | Likelihood | Risk | Mitigation | SG |
|----|--------|-------|----------|------------|------|------------|----|
| H01 | Cell overvoltage | END | High | Medium | High | OV threshold + contactor open | SG1 |
| H02 | Cell undervoltage | END | High | Medium | High | UV threshold + load disconnect | SG2 |
| H03 | Thermal runaway | END | Critical | Low | Critical | OT threshold + cooling + vent | SG3 |
| H04 | Cold charging | END | Medium | Medium | Medium | UT threshold + charge inhibit | SG4 |
| H05 | Overcurrent | END | High | Medium | High | OC threshold + derating | SG5 |
| H06 | Short circuit | END | Critical | Low | Critical | SC detection + instant cutoff | SG6 |
| H07 | HV isolation failure | END | Critical | Low | Critical | ISO monitoring + safe-state | SG7 |
| H08 | Sensor drift | END | Medium | Medium | Medium | Cross-validation + FAULT state | SG8 |
| H09 | CAN bus loss | END→EDGE | Medium | Medium | Medium | Timeout detection + safe mode | SG9 |
| H10 | Edge gateway crash | EDGE | Medium | Low | Low | Docker restart policy + watchdog | SG10 |
| H11 | Network disconnect | EDGE→CLOUD | Low | High | Medium | Store-and-forward buffer | SG11 |
| H12 | InfluxDB data loss | CLOUD | Medium | Low | Low | Persistent volumes + backup | SG12 |
| H13 | Grafana misconfigured | CLOUD | Low | Medium | Low | Provisioning-as-code | SG13 |
| H14 | SOH estimation error | CLOUD/MLOps | Medium | Medium | Medium | Edge ↔ Cloud comparison loop | SG14 |
| H15 | Contactor welding | END | Critical | Low | Critical | Diagnostic + redundant path | SG15 |
| H16 | Precharge failure | END | High | Low | Medium | Timeout + safe-state | SG16 |
| H17 | HVIL open (unexpected) | END | Critical | Low | Critical | Immediate safe-state | SG17 |
| H18 | Cell imbalance (delta-V) | END/EDGE | Medium | Medium | Medium | Balancing + anomaly alert | SG18 |
| H19 | Firmware update failure | END | Medium | Low | Low | Dual-bank + rollback | SG19 |

## 2. AMDEC fonctionnelle compactée

| Composant | Mode de défaillance | Effet | Gravité | Détection | Occurrence | RPN | Action |
|-----------|---------------------|-------|---------|-----------|------------|-----|--------|
| Capteur tension | Dérive | Fausse mesure SOC | 8 | 6 | 4 | 192 | Cross-check + recalibration |
| Capteur courant | Offset | Erreur SOC cumulative | 7 | 5 | 5 | 175 | Filtre + reset périodique |
| Capteur NTC | Circuit ouvert | T° inconnue → OT fail | 9 | 3 | 3 | 81 | Redondance + pull-up check |
| Contacteur principal | Collage | Impossibilité de couper | 10 | 4 | 2 | 80 | Contacteur redondant + diag |
| Contacteur précharge | Non-fermeture | Précharge impossible | 7 | 3 | 3 | 63 | Timeout + alerte |
| Bus CAN | Coupure | Perte communication | 8 | 3 | 4 | 96 | Heartbeat + timeout |
| Gateway EDGE | Crash logiciel | Perte données temporaire | 6 | 4 | 3 | 72 | Docker restart + store-forward |
| InfluxDB | Saturation disque | Perte données | 7 | 5 | 2 | 70 | Monitoring + downsampling |
| Modèle SOH | Dérive prédiction | Maintenance inadaptée | 6 | 6 | 4 | 144 | Boucle MLOps recalibration |

## 3. Arbres de défaillances (FTA)

### FTA 1 : Emballement thermique (Thermal Runaway)

```
                    [Thermal Runaway]
                          │
                    ┌─────┴─────┐
                    │    AND    │
                    └─────┬─────┘
              ┌───────────┼───────────┐
              │           │           │
     [T > 80°C]   [Cooling fail]  [OT not detected]
         │              │              │
    ┌────┴────┐    ┌────┴────┐    ┌───┴────┐
    │   OR    │    │   OR    │    │   OR   │
    └────┬────┘    └────┬────┘    └───┬────┘
     ┌───┼───┐      ┌───┼───┐     ┌──┼──┐
     │   │   │      │   │   │     │     │
   OC  SC  Ext   Fan  Pump  NTC  NTC   FW
              Fault  fail  fail  drift  bug
```

### FTA 2 : Choc HV (High Voltage Shock)

```
                [HV Shock to Person]
                        │
                  ┌─────┴─────┐
                  │    AND    │
                  └─────┬─────┘
              ┌─────────┼─────────┐
              │         │         │
     [HV present]  [ISO fail]  [Access]
                       │
                  ┌────┴────┐
                  │   OR    │
                  └────┬────┘
              ┌────────┼────────┐
              │        │        │
          Insulation  Cable   Connector
          breakdown   damage  unseated
```

### FTA 3 : Coupure collage contacteur

```
            [Cannot Disconnect HV]
                      │
                ┌─────┴─────┐
                │    AND    │
                └─────┬─────┘
            ┌─────────┼─────────┐
            │         │         │
    [Main stuck]  [Precharge  [No backup
                   stuck]      path]
        │
   ┌────┴────┐
   │   OR    │
   └────┬────┘
    ┌───┼───┐
    │       │
  Welded  Mech
  coil    jam
```

## 4. Matrice Safety Goals (SG1–SG19)

| SG | Description | Layer | ASIL | Test Coverage |
|----|-------------|-------|------|---------------|
| SG1 | Overvoltage protection | END | B | OV injection → FAULT verified |
| SG2 | Undervoltage protection | END | B | UV injection → FAULT verified |
| SG3 | Overtemperature protection | END | C | OT injection → FAULT verified |
| SG4 | Undertemperature warning | END | A | UT injection → WARNING verified |
| SG5 | Overcurrent protection | END | B | OC injection → FAULT verified |
| SG6 | Short-circuit instant cutoff | END | D | SC injection → CRITICAL verified |
| SG7 | Isolation monitoring | END | C | ISO fail → CRITICAL verified |
| SG8 | Sensor fault detection | END | B | NaN/OOR → FAULT verified |
| SG9 | CAN communication integrity | END-EDGE | B | CAN timeout → safe mode |
| SG10 | Edge gateway availability | EDGE | A | Container restart verified |
| SG11 | Network resilience | EDGE-CLOUD | A | Disconnect → store-forward verified |
| SG12 | Data persistence | CLOUD | A | Volume persistence verified |
| SG13 | Dashboard accuracy | CLOUD | A | Provisioning-as-code verified |
| SG14 | SOH estimation accuracy | CLOUD | B | Edge ↔ Cloud comparison |
| SG15 | Contactor diagnostic | END | C | Welding detection verified |
| SG16 | Precharge sequence | END | B | Timeout → safe-state verified |
| SG17 | HVIL monitoring | END | D | Open → immediate safe-state |
| SG18 | Cell balancing & delta-V | END-EDGE | B | Imbalance detection verified |
| SG19 | Firmware update safety | END | A | Dual-bank rollback verified |

## 5. Plan de validation

| Test ID | Type | Description | SG Coverage |
|---------|------|-------------|-------------|
| T01 | Functional | Normal operation cycle (discharge/rest/charge) | SG1-SG8 |
| T02 | Fault injection | Force OV on cell → verify FAULT state | SG1 |
| T03 | Fault injection | Force SC current → verify CRITICAL | SG6 |
| T04 | Fault injection | Force OT → verify FAULT + derating | SG3 |
| T05 | Pipeline | END→EDGE data integrity check | SG9 |
| T06 | Pipeline | EDGE→CLOUD ingestion verification | SG11,SG12 |
| T07 | Resilience | Kill EDGE, verify store-forward | SG10,SG11 |
| T08 | Metrological | SOC accuracy vs reference | SG14 |
| T09 | Dashboard | Grafana panel rendering verification | SG13 |
| T10 | FSM | Complete state traversal test | SG1-SG8 |
