# Architecture END–EDGE–CLOUD – BMS Energy Management

## 1. Vue d'ensemble

L'architecture se compose de trois couches distinctes, chacune isolée dans des
conteneurs Docker, communiquant via des interfaces standardisées :

| Couche | Rôle | Technologie |
|--------|------|-------------|
| **END** | Acquisition, surveillance, protection de la batterie | C++17 embarqué simulé |
| **EDGE** | Passerelle, nettoyage, détection d'anomalies, transmission | C++17 natif, Docker |
| **CLOUD** | Stockage, visualisation, supervision, MLOps | InfluxDB, Telegraf, Grafana, Docker Compose |

## 2. Couche END (Firmware BMS)

### 2.1 Modèle de batterie
- Pack **14S / 50 Ah** Li-ion
- Modèle équivalent de Thévenin (OCV + résistance interne)
- Estimation SOC par comptage coulombique
- Modèle thermique I²R avec refroidissement ambiant
- Bruit gaussien pour réalisme

### 2.2 Chaîne d'acquisition
- Tension cellule (Vcell) : résolution 1 mV
- Courant pack (Ipack) : résolution 0.1 A
- Température (NTC) : résolution 0.1 °C
- Fréquence d'échantillonnage : 10 Hz (100 ms)

### 2.3 Sécurité fonctionnelle
- Seuils OV/UV/OT/UT/OC/SC paramétrables
- Vérification HVIL et isolation (simulée)
- Diagnostic capteurs intégré
- Coupure safe-state via FSM

### 2.4 Machine d'états (FSM)
```
INIT → NORMAL → WARNING → FAULT → CRITICAL
                ←          ←        │
                    RECOVERY ←──────┘
```

### 2.5 Communication CAN
- IDs CAN définis : 0x100 (pack status), 0x110-0x116 (cellules),
  0x120 (températures), 0x130 (SOC/SOH), 0x140 (safety flags)
- DLC 1-8 octets selon la trame
- Bus virtuel via fichier partagé

### 2.6 Logbook embarqué
- Buffer circulaire de 256 entrées
- Persistance fichier
- Sévérités : INFO, WARNING, FAULT, CRITICAL

## 3. Couche EDGE (Gateway)

### 3.1 Pipeline de données
1. **Ingestion CAN** : lecture tail-follow du bus virtuel
2. **Décodage** : conversion des trames en enregistrement structuré
3. **Nettoyage** : validation, synchronisation temporelle
4. **Détection d'anomalies** : 5 types (sécurité, dérive tension,
   emballement thermique, incohérence SOC, dégradation SOH)
5. **Publication MQTT** : format InfluxDB line-protocol

### 3.2 Store & Forward
- Tampon local CSV pour résilience réseau
- Reprise automatique après reconnexion

### 3.3 Sélection matérielle (production)
- Raspberry Pi 5 + RP1 (simulation sur x86/Docker)
- Interface CAN via MCP2515 ou PCAN-USB (production)

## 4. Couche CLOUD (Backend & Supervision)

### 4.1 Hébergement
- **Choix retenu** : VPS (IaaS) avec Docker Compose
- Alternatives écartées : SaaS IoT (coûteux), Serverless (complexe)
- Micro-services isolés

### 4.2 Stack TIG (Données/Backend)
- **Telegraf** : ingestion batch, plugin tail
- **InfluxDB 2.7** : stockage séries temporelles, rétention infinie
- **Downsampling** : agrégation 1h pour historique long

### 4.3 Supervision (Visualisation)
- **Choix retenu** : Grafana (temps réel)
- Alternatives écartées : React (dev long), PowerBI (latence)
- Panels : Pack V/I, SOC/SOH gauges, températures, cellules,
  FSM, safety flags, anomalies, delta-V

### 4.4 MLOps (Intelligence)
- Boucle d'apprentissage : comparaison Edge ↔ Cloud
- Recalibration SOH (nightly batch)
- Jumeau numérique (futur)
- Modèle figé pour déploiement initial

## 5. Interfaces entre couches

| Interface | Format | Transport |
|-----------|--------|-----------|
| END → EDGE | Trames CAN (hexadécimal) | Fichier partagé (simulation) / CAN bus (production) |
| EDGE → CLOUD | InfluxDB line-protocol | Fichier partagé (simulation) / MQTT QoS1 (production) |
| CLOUD interne | Flux queries | API InfluxDB |

## 6. Sécurité & Traçabilité

- Chaque couche produit ses propres logs
- Le logbook embarqué (END) capture les transitions FSM
- Le store-and-forward (EDGE) assure la non-perte de données
- InfluxDB (CLOUD) offre une rétention configurable
- Grafana fournit alertes et notifications
