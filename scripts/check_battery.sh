#!/usr/bin/env bash
set -euo pipefail

if ! adb devices | grep -q "POCKETOS01"; then
    echo "RP2 (POCKETOS01) is not connected. Wake the RP2 and connect the C -> A -> C cable."
    exit 1
fi

adb shell '
read_val() { cat "/sys/class/power_supply/battery/$1" 2>/dev/null || echo 0; }
echo "=== RP2 Battery Snapshot ==="
echo "Status:          $(read_val status)"
echo "Health:          $(read_val health)"
echo "Voltage (mV):    $(read_val batt_vol)"
echo "ISense (mV):     $(read_val ISenseVoltage)"
echo "Charger (mV):    $(read_val ChargerVoltage)"
echo "Current (mA):    $(read_val BatteryAverageCurrent)"
echo "Temp (0.1 C):    $(read_val batt_temp)"
echo "Charger Type:    $(cat /sys/devices/platform/battery/Charger_Type 2>/dev/null || echo ?)"
echo ""
echo "=== 10-Second Load Sag Test ==="
V1=$(read_val batt_vol)
I1=$(read_val BatteryAverageCurrent)
echo "Before load:     ${V1} mV (avg current ${I1} mA)"
for i in 1 2 3 4; do
    sh -c "i=0; while [ \$i -lt 250000 ]; do i=\$((i+1)); done" &
done
sleep 5
V2=$(read_val batt_vol)
I2=$(read_val BatteryAverageCurrent)
wait
echo "Under 4-core load: ${V2} mV (avg current ${I2} mA)"
SAG=$((V1 - V2))
echo "Voltage sag:     ${SAG} mV"
sleep 3
V3=$(read_val batt_vol)
echo "After recovery:  ${V3} mV"
'
