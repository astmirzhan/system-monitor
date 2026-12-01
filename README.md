<div align="center">

# System Monitor

**A native desktop system monitor for Linux and macOS, written in C++ with Dear ImGui.**<br/>
CPU, temperature, fan, RAM, swap, disk, processes and network, read straight from the OS.

<p align="center">
  <img src="https://img.shields.io/badge/C++-11-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++" />
  <img src="https://img.shields.io/badge/Dear_ImGui-SDL2_·_OpenGL3-2B6FB3?style=for-the-badge" alt="Dear ImGui, SDL2, OpenGL 3" />
  <img src="https://img.shields.io/badge/Linux_·_macOS-native-111111?style=for-the-badge&logo=linux&logoColor=white" alt="Linux and macOS" />
  <img src="https://img.shields.io/github/actions/workflow/status/astmirzhan/system-monitor/build.yml?style=for-the-badge&label=build" alt="Build status" />
  <img src="https://img.shields.io/badge/License-MIT-7CC4FF?style=for-the-badge" alt="MIT license" />
</p>

<img src="docs/screenshots/macos.png" alt="System Monitor on macOS: system, memory and processes, network windows" width="100%" />

</div>

---

## Features

| Window | What it shows |
|---|---|
| **System** | OS, user, hostname, CPU model, tasks by state (running, sleeping, uninterruptible, zombie, stopped, idle) |
| | CPU / Fan / Thermal tabs with live graphs: pause, FPS slider, Y-scale slider |
| **Memory and Processes** | RAM, swap and disk bars |
| | Process table (PID, name, state, CPU %, memory %) with a filter and multi-row selection |
| **Network** | IPv4 of every interface, RX and TX counter tables |
| | Per-interface usage bars from 0 to 2 GB, auto units (B, KB, MB, GB) |

The numbers match the system tools: `top`, `free -h`, `df -h`, `/proc/net/dev` on Linux; `top`, `sysctl`, `df -h`, `netstat -ib` on macOS.

## Build and run

```bash
# Linux
sudo apt install libsdl2-dev
make && ./monitor

# macOS (Apple Silicon or Intel)
brew install sdl2
make && ./monitor
```

`make` picks the sources for the current OS.

## Where the data comes from

| | Linux | macOS |
|---|---|---|
| CPU model, load | `/proc/cpuinfo`, `/proc/stat` | `sysctl machdep.cpu.brand_string`, `host_statistics` |
| Processes | `/proc/<pid>/stat` | `sysctl KERN_PROC_ALL`, `libproc` |
| RAM, swap | `/proc/meminfo` (same formula as the installed `free`) | `host_statistics64`, `vm.swapusage` |
| Disk | `statvfs` | `statvfs` + `getattrlist` (per APFS volume) |
| Temperature | `/proc/acpi/ibm/thermal`, `/sys/class/thermal`, `hwmon` | IOHID CPU die sensors (Apple Silicon), SMC (Intel) |
| Fan | `/proc/acpi/ibm/fan`, `hwmon` | SMC (`F0Ac`, `F0Mn`, `F0Mx`) |
| Network | `getifaddrs`, `/proc/net/dev` | `getifaddrs`, `NET_RT_IFLIST2` + 64-bit `IFMIB` counters |

## Project layout

| File | Role |
|---|---|
| `main.cpp` | Main loop and the three ImGui windows |
| `common.cpp` | Shared code: OS, user, hostname, disk, IPv4, CPU %, formatting |
| `system.cpp` / `system_macos.cpp` | Tasks, CPU, temperature, fan |
| `mem.cpp` / `mem_macos.cpp` | RAM, swap, processes |
| `network.cpp` / `network_macos.cpp` | Interface counters |
| `scripts/audit-check.sh` | Prints the app's values next to the matching system commands |
| `scripts/run-linux-in-docker.sh` | Runs the Linux build in a browser on a Mac (Docker + noVNC) |

## Limitations

- On macOS, CPU and memory of other users' processes are only visible under `sudo`. Without it those cells show `-`.
- macOS has no fifo, frame, compressed or carrier network counters. Those columns show 0.
- macOS has many virtual interfaces with no traffic (`utun`, `anpi`). "Hide idle interfaces" hides them by default there. Untick it to see all of them.
- Fanless Macs (MacBook Air) and VMs without sensors show "No fan / temperature sensor found".

## Background

The project started as the [system-monitor](https://github.com/01-edu/public/tree/master/subjects/system-monitor) assignment of 01 Edu at Tomorrow School: the starter gave the ImGui and SDL setup, and the monitor itself had to be built on top. The macOS port, Docker runner and audit tooling were added on top of that. The audit checklist is in [`docs/audit-guide.md`](docs/audit-guide.md).

## License

[MIT](LICENSE). Dear ImGui is © Omar Cornut, MIT ([`imgui/LICENSE.txt`](imgui/LICENSE.txt)).
