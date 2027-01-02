# MAVSentinel

[![CI](https://github.com/Ali-Jabbar-CS/MAVSentinel/actions/workflows/ci.yml/badge.svg)](https://github.com/Ali-Jabbar-CS/MAVSentinel/actions/workflows/ci.yml)

A drone ground station, written in C++23, that checks telemetry before it shows it to the operator.

![MAVSentinel rejecting forged drone telemetry](docs/demo.gif)

Many drones report their position and status using a protocol called MAVLink. Signing those messages is optional, and without it a ground station will accept any message that is formatted correctly, including fake ones. MAVSentinel looks for signs that a message did not come from the drone, and keeps it off the screen.

The demo above is a simulated PX4 quadcopter on my own machine. No real aircraft was involved.

## What it catches

| Attack | What gives it away | Blocked in the demo |
| --- | --- | --- |
| Forged position | The drone would have had to move faster than it can fly | 20 of 20 |
| Fake GPS readings | Raw GPS disagrees with the flight controller's own estimate | 40 of 40 |
| Impostor drone | The messages carry an ID that is not my drone's | 40 of 40 |
| Injected or replayed messages | The sequence numbers don't fit the live stream | See the limits below |

## How it works

```mermaid
flowchart LR
    A[UDP packet] --> B[FrameParser]
    B --> C[LinkMonitor]
    B --> D[GpsMonitor]
    C --> E[GroundStation]
    D --> E
    E --> F[Dashboard]
```

**FrameParser** takes in raw bytes and looks for the `0xFD` marker that starts every MAVLink 2 message. Before it reads further, it checks that enough bytes have arrived. Then it checks the CRC to make sure the message wasn't damaged on the way. If the check fails, it throws away only the marker byte and searches again, because a good message could be hiding right behind it.

**LinkMonitor** watches the counter that goes up by one with every message. A number that is far off could be an attacker, or it could be the real drone coming back after a dropout, so it waits. If the old numbers carry on, the odd message was injected. If the new numbers keep going for 50 ms and the old ones never return, it was the drone.

**GpsMonitor** works out how far the drone could have flown since its last trusted position, and rejects anything farther than that. It also compares raw GPS with the flight controller's own estimate.

**GroundStation** combines those answers and decides what the dashboard is allowed to show.

## A bad connection is not an attack

Lost and shuffled packets can look a lot like tampering. I tested against a live simulator with the network made worse on purpose:

| Network problem | False attack alerts |
| --- | --- |
| 15% packet loss | 0 |
| 30% packet loss | 0 |
| 50% packet loss | 0 |
| Packets arriving up to 15 ms early or late | 0 |
| Packets arriving up to 30 ms early or late | About 1 per second |

The dashboard reports these as a `DEGRADED` link instead.

## What it can't stop

- **An attacker who can listen to the link.** If they send a message with exactly the next sequence number, the sequence check passes it. The GPS check still rejects a large position jump, but a fake status such as `ARMED` would be shown.
- **An attacker who silences the real drone.** Once the real messages stop, a steady fake stream is accepted after about 50 ms.
- **Slow GPS spoofing.** If the drone's own estimate follows the fake signal, nothing disagrees.
- **False altitude.** Only horizontal position is checked.
- **Old news.** If every message arrives equally late, as on a satellite link, nothing is lost or out of order, so the link still shows `GOOD` while the screen is behind.

The real fix for the first two is **MAVLink 2 message signing**, which needs a secret key the attacker doesn't have. That is the next planned feature.

## Testing

- **71 unit tests**, including one that replays 500 real MAVLink messages captured from the simulator
- **Fuzzing** with libFuzzer, AddressSanitizer and UndefinedBehaviorSanitizer: 2 million inputs through the full pipeline with no crashes
- **Continuous integration** that builds and tests every push in the same container I develop in
- Warnings are treated as errors (`-Wall -Wextra -Wpedantic -Werror`)

## Build and run

**With VS Code:** open the folder and choose **Reopen in Container**. The dashboard window is set up for WSL on Windows.

**Directly on Linux:** you need GCC 14 or newer, CMake 3.25+, Ninja, GLFW 3.3+ and OpenGL.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

To build without the dashboard, add `-DMAVSENTINEL_BUILD_DASHBOARD=OFF` to the first command.

### Run the demo

Start each of these in its own terminal:

```bash
docker run --rm -it --network host px4io/px4-sitl:latest
```

```bash
./build/dashboard/mavsentinel_dashboard
```

```bash
tools/demo.sh
```

`demo.sh` flies a figure-eight, drops 15% of the packets, then runs three attacks. It asks for `sudo` to change network settings, affects only the telemetry port, and restores them when it finishes.

The scripts in `tools/` are for testing your own simulator only.

## Project layout

```
include/mavsentinel/   public headers
src/                   core library: parsing, checks and trust decisions
dashboard/             graphical dashboard (Dear ImGui)
apps/                  terminal version
tests/                 unit tests and the captured telemetry
fuzz/                  fuzzing harness
tools/                 flight, attack and bad-network scripts
```

## Roadmap

- [ ] MAVLink 2 message signing
- [ ] Measuring link delay, tested at radio and satellite latencies
- [ ] Tracking several drones and warning before they get too close
- [ ] Altitude checks
- [ ] Tests on a big-endian machine (s390x) in CI
- [ ] Generating message decoders from the official MAVLink definitions

## License

[Apache License 2.0](LICENSE)
