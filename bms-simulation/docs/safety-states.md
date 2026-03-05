# Safety States – BMS Finite State Machine

## État machine de sécurité

Le BMS implémente une machine d'états à 6 niveaux, conforme aux exigences de
sécurité fonctionnelle du projet END-EDGE-CLOUD.

## Diagramme de transitions

```
                    ┌────────────────────────────────────┐
                    │                                    │
                    ▼                                    │
    ┌──────┐    ┌────────┐    ┌─────────┐    ┌───────┐  │
    │ INIT │───▶│ NORMAL │───▶│ WARNING │───▶│ FAULT │  │
    └──┬───┘    └────────┘    └────┬────┘    └───┬───┘  │
       │            ▲              │              │      │
       │            │              ▼              ▼      │
       │            │         ┌──────────┐  ┌──────────┐│
       │            └─────────│ RECOVERY │◀─│ CRITICAL ││
       │                      └──────────┘  └──────────┘│
       │                                         ▲      │
       └─────────────────────────────────────────┘      │
```

## Description des états

| État | Code | Description | Actions |
|------|------|-------------|---------|
| **INIT** | 0 | Démarrage, auto-test | Vérification capteurs, précharge |
| **NORMAL** | 1 | Fonctionnement nominal | Toutes fonctions actives |
| **WARNING** | 2 | Condition anormale mineure | Derating 80%, alerte opérateur |
| **FAULT** | 3 | Défaut confirmé | Derating 30%, tentative correction |
| **CRITICAL** | 4 | Danger immédiat | Coupure totale (safe-state) |
| **RECOVERY** | 5 | Retour à la normale en cours | Derating 50%, observation 10 cycles |

## Matrice de transitions

| De \ Vers | INIT | NORMAL | WARNING | FAULT | CRITICAL | RECOVERY |
|-----------|------|--------|---------|-------|----------|----------|
| **INIT** | – | all_clear | – | – | any_critical | – |
| **NORMAL** | – | – | any_warning | any_fault | any_critical | – |
| **WARNING** | – | all_clear | – | any_fault | any_critical | – |
| **FAULT** | – | – | – | – | any_critical | all_clear |
| **CRITICAL** | – | – | – | – | – | all_clear |
| **RECOVERY** | – | hold_10_ticks | – | any_fault | any_critical | – |

## Derating dynamique

Le facteur de dérating réduit le courant maximal autorisé selon l'état :

| État | Derating | Courant max (si 120A nominal) |
|------|----------|-------------------------------|
| NORMAL | 100% | 120 A |
| WARNING | 80% | 96 A |
| RECOVERY | 50% | 60 A |
| FAULT | 30% | 36 A |
| CRITICAL | 0% | 0 A (coupure) |
| INIT | 0% | 0 A (pas encore actif) |

## Conditions de sécurité (Safety Goals)

### SG1 – Protection surtension (OV)
- Seuil : > 4.25 V/cellule
- Action : FAULT immédiat
- Vérification : chaque cycle (100 ms)

### SG2 – Protection sous-tension (UV)
- Seuil : < 2.80 V/cellule
- Action : FAULT immédiat

### SG3 – Protection surchauffe (OT)
- Seuil : > 60 °C
- Action : FAULT immédiat

### SG4 – Protection sous-température (UT)
- Seuil : < −10 °C
- Action : WARNING

### SG5 – Protection surintensité (OC)
- Seuil : > 120 A
- Action : FAULT

### SG6 – Protection court-circuit (SC)
- Seuil : > 250 A
- Action : CRITICAL immédiat (coupure hardware)

### SG7 – Défaut d'isolation
- Vérification continue
- Action : CRITICAL

### SG8 – Défaut capteur
- Valeurs hors plage ou dérivée impossible
- Action : FAULT

## Séquence de précharge

1. Vérification HVIL (High Voltage Interlock Loop)
2. Fermeture relais précharge (via résistance)
3. Attente stabilisation (Vbus > 90% Vpack)
4. Fermeture relais principal
5. Ouverture relais précharge
6. Transition INIT → NORMAL

## Logbook

Chaque transition est enregistrée dans le logbook embarqué :
- Horodatage (ms)
- Sévérité (INFO/WARN/FAULT/CRIT)
- Message descriptif

Exemple :
```
[0ms] INFO BMS END simulator started
[1000ms] INFO FSM INIT -> NORMAL
[15200ms] WARN FSM NORMAL -> WARNING
[15800ms] INFO FSM WARNING -> NORMAL
```
