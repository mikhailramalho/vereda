#!/usr/bin/env bash
# Steadier timings on a CI runner: no swap, so a run over its memory is
# stopped instead of thrashing, and no frequency boost where the VM exposes
# a control for it (GitHub's hosted runners usually do not; the host decides).
set -u
sudo swapoff -a
swapon --show
for knob in /sys/devices/system/cpu/intel_pstate/no_turbo:1 /sys/devices/system/cpu/cpufreq/boost:0; do
  file=${knob%:*} value=${knob##*:}
  if [ -e "$file" ]; then
    echo "$value" | sudo tee "$file" > /dev/null && echo "$file = $(cat "$file")"
  else
    echo "$file: not exposed in this VM"
  fi
done
