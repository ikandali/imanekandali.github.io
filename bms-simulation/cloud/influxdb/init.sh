#!/bin/bash
# ---------------------------------------------------------------------------
# InfluxDB initialization script
# Creates the organisation, bucket, and API token on first start
# ---------------------------------------------------------------------------
set -e

echo "[InfluxDB-init] Creating org=bms-org, bucket=bms-data ..."

influx setup \
  --org       bms-org \
  --bucket    bms-data \
  --username  admin \
  --password  bmspassword123 \
  --token     bms-secret-token \
  --retention 0 \
  --force

# Create a downsampled bucket (1 h aggregation, 1 year retention)
influx bucket create \
  --org   bms-org \
  --name  bms-data-1h \
  --retention 8760h \
  --token bms-secret-token || true

echo "[InfluxDB-init] Done."
