#!/usr/bin/env bash
# Make the telemetry link unreliable, for testing on your own machine.
# Usage: sudo tools/bad_link.sh loss 15%
#        sudo tools/bad_link.sh off
set -euo pipefail

PORT=14550

if [[ $EUID -ne 0 ]]; then
  echo "run this with sudo" >&2
  exit 1
fi

tc qdisc del dev lo root 2>/dev/null || true

if [[ "${1:-off}" == "off" ]]; then
  echo "link restored"
  exit 0
fi

modprobe -a sch_netem sch_prio cls_u32
tc qdisc add dev lo root handle 1: prio bands 4
tc qdisc add dev lo parent 1:4 handle 40: netem "$@"
tc filter add dev lo parent 1: protocol ip u32 match ip dport "$PORT" 0xffff flowid 1:4
echo "bad link on port $PORT: $*"
