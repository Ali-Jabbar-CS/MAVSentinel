#!/usr/bin/env python3
"""Fly the PX4 simulator around a figure-eight so the dashboard has something to show.

For use only with your own PX4 SITL simulator.
"""

import argparse
import math
import socket
import struct
import time

from attack import MSG_COMMAND_INT, MSG_COMMAND_LONG, build_frame

PX4_COMMAND_PORT = 14580
SCRIPT_PORT = 14540
CMD_TAKEOFF = 22
CMD_REPOSITION = 192
CMD_ARM = 400
CMD_LAND = 21
FRAME_GLOBAL_INT = 5
CHANGE_MODE = 1

HOME_LAT = 47.397743
HOME_LON = 8.545594
HOME_ALT = 489.4
METERS_PER_DEG = 111_195.0
NAN = float("nan")


class Pilot:
    def __init__(self, host: str) -> None:
        self.address = (host, PX4_COMMAND_PORT)
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(("", SCRIPT_PORT))
        self.seq = 0

    def send(self, msgid: int, payload: bytes) -> None:
        self.sock.sendto(build_frame(self.seq, 255, 190, msgid, payload), self.address)
        self.seq += 1

    def command(self, command: int, *params: float) -> None:
        values = list(params) + [0.0] * (7 - len(params))
        self.send(MSG_COMMAND_LONG, struct.pack("<7fHBBB", *values, command, 1, 1, 0))

    def go_to(self, north: float, east: float, alt: float, speed: float) -> None:
        lat = HOME_LAT + north / METERS_PER_DEG
        lon = HOME_LON + east / (METERS_PER_DEG * math.cos(math.radians(HOME_LAT)))
        payload = struct.pack(
            "<4fiifHBBBBB",
            speed, CHANGE_MODE, 0.0, NAN,
            int(lat * 1e7), int(lon * 1e7), HOME_ALT + alt,
            CMD_REPOSITION, 1, 1, FRAME_GLOBAL_INT, 0, 0,
        )
        self.send(MSG_COMMAND_INT, payload)


def figure_eight(angle: float, size: float) -> tuple[float, float]:
    return size * math.sin(angle) * math.cos(angle), size * math.sin(angle)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--laps", type=int, default=3)
    parser.add_argument("--size", type=float, default=40.0, help="meters")
    parser.add_argument("--altitude", type=float, default=20.0, help="meters")
    parser.add_argument("--speed", type=float, default=8.0, help="meters per second")
    args = parser.parse_args()

    pilot = Pilot(args.host)
    print("taking off")
    pilot.command(CMD_TAKEOFF, 0, 0, 0, NAN, NAN, NAN, HOME_ALT + args.altitude)
    time.sleep(0.5)
    pilot.command(CMD_ARM, 1)
    time.sleep(12)

    print(f"flying {args.laps} laps")
    steps = 24
    for step in range(args.laps * steps):
        angle = 2 * math.pi * (step + 2) / steps
        north, east = figure_eight(angle, args.size)
        pilot.go_to(north, east, args.altitude + 5 * math.sin(angle), args.speed)
        time.sleep(1.5)

    print("landing")
    pilot.command(CMD_LAND, 0, 0, 0, NAN, NAN, NAN, 0)


if __name__ == "__main__":
    main()
