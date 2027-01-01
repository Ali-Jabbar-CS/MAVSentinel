#!/usr/bin/env bash
# Fly, break the link, then attack it. Start PX4 and the dashboard first.
set -euo pipefail
cd "$(dirname "$0")"

cleanup() {
  kill "$(jobs -p)" 2>/dev/null || true
  sudo ./bad_link.sh off
}
trap cleanup EXIT
sudo -v

python3 fly.py --laps 3 &
sleep 45
sudo ./bad_link.sh loss 15%
sleep 8
sudo ./bad_link.sh off
sleep 6
python3 attack.py spoof --count 40 --rate 10
sleep 6
python3 attack.py gps --count 40 --rate 10
sleep 6
python3 attack.py impostor --count 40 --rate 10
sleep 6
echo "STOP RECORDING (the drone will land on its own)"
wait
