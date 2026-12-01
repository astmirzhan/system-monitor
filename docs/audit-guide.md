# Audit guide

Checklist for the [01 Edu system-monitor audit](https://github.com/01-edu/public/tree/master/subjects/system-monitor), on Linux and macOS.

Optional helper, the same on both systems: it prints the values the app shows, then the output of the commands to compare with.

```bash
./scripts/audit-check.sh
```

The audit uses Linux commands. macOS has no `/proc`, `free` or `/proc/net/dev`, so the right column lists the macOS command that shows the same value.

| Audit question | Where in the app | Compare on Linux | Compare on macOS |
|---|---|---|---|
| OS name | System → `Operating system:` | `Linux` | `macOS` |
| Logged in user | System → `User:` | `who` | `who` |
| Hostname | System → `Hostname:` | `hostname` | `hostname` |
| Total tasks | System → `Tasks: N total, ...` | `top`, line "Tasks" | `top -l 1 -n 0`, line "Processes" |
| CPU type | System → `CPU:` | `cat /proc/cpuinfo`, "model name" | `sysctl -n machdep.cpu.brand_string` |
| Tabs CPU / Fan / Thermal | System → tab bar | — | — |
| CPU graph with % | CPU tab → overlay `CPU 12.3%` | — | — |
| FPS and Y scale sliders | each tab → `FPS`, `Y scale` | drag them: speed and height change | same |
| Stop the animation | each tab → `Pause animation` | the graph freezes | same |
| Temperature | Thermal tab → overlay `Temperature 45.0 C` | `cat /proc/acpi/ibm/thermal` (first value) | no built-in command; run `yes > /dev/null` for a minute and watch it rise |
| Fan status, speed, level | Fan tab | `cat /proc/acpi/ibm/fan` | MacBook Air has no fan: the tab says "No fan sensor found" |
| RAM used / total | Memory → `Physical Memory (RAM)` | `free -h`, row "Mem" | `top -l 1 -n 0`, line "PhysMem" (`used`, `used + unused`) |
| SWAP used / total | Memory → `Virtual Memory (SWAP)` | `free -h`, row "Swap" | `sysctl vm.swapusage` |
| Disk used / size | Memory → `Disk (/)` | `df -h /` | `df -h /` |
| Process table columns | Processes tab → PID, Name, State, CPU usage, Memory usage | — | — |
| Filter | type `monitor` in `Filter` | only matching rows stay | same |
| Values of `monitor` | `monitor` row | `top -p $(pgrep monitor)` | `top -pid $(pgrep -x monitor)` |
| Select three processes | click three rows (a click toggles a row) | counter shows `3 selected` | same |
| IPv4 of every network | Network → `IPv4:` | `ifconfig` | `ifconfig` |
| RX table | Network → `RX` tab | `cat /proc/net/dev`, "Receive" | `netstat -ib`, `Ipkts Ierrs Ibytes` (rows with `<Link#>`) |
| TX table | Network → `TX` tab | `cat /proc/net/dev`, "Transmit" | `netstat -ib`, `Opkts Oerrs Obytes Coll` |
| RX / TX visual usage | Network → `RX usage` / `TX usage` | bars from 0 GB to 2 GB, values grow during a speed test | same |
| Unit conversion | bar labels | 452755738 bytes → `431.78 MB` | same |

Notes:

- Sizes are printed in the same format as the command they are compared with: `free -h` (`3.8Gi`) and `df -h` (`98G`) on Linux; `top` (`15G`, `2510M`), `sysctl vm.swapusage` (`6376.19M`) and `df -h` (`460Gi`) on macOS.
- Linux RAM: `free` 4.x counts used as `total - available`, `free` 3.x as `total - free - buff/cache`. The app checks the installed `free` version and uses the same formula. macOS RAM: used = total − free pages, like `top`.
- Process CPU usage is counted like `top`: 100% means one full core. Memory usage is the percent of RAM, with the size in brackets (resident memory on Linux, memory footprint on macOS, the `MEM` column of `top`).
- macOS only shows CPU time and memory of your own processes. Other processes show `-` in those columns. Under `sudo` all of them are visible. Running vs sleeping is known for your own processes, and the rest count as sleeping.
- Temperature: on Linux `/proc/acpi/ibm/thermal` (ThinkPad) first, then `/sys/class/thermal`, then `hwmon`. On Apple Silicon it is the hottest CPU die sensor; on Intel Macs, the CPU sensor from the SMC.
- Fan: on Linux `/proc/acpi/ibm/fan`, then `hwmon`. On macOS the SMC gives speed, minimum and maximum; the level is the percent between them. Without a fan the tab says so.
- Network: macOS has no fifo, frame, compressed and carrier counters, so those columns show 0. On macOS "Hide idle interfaces" is on by default and hides interfaces with no traffic in that direction; untick it to see every row of `netstat -ib`. On Linux it is off. Sizes use 1024 steps and the largest unit that keeps the value ≥ 1: B, KB, MB, GB.

