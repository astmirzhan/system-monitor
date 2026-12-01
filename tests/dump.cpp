// Prints the values the GUI shows, so they can be compared with the
// commands the audit uses (who, hostname, top, free, df, /proc/net/dev).
#include "../header.h"

int main()
{
    printf("os=%s\n", getOsName());
    printf("user=%s\n", getUserName().c_str());
    printf("hostname=%s\n", getHostName().c_str());
    TaskCounts t = getTaskCounts();
    printf("tasks_total=%d running=%d sleeping=%d uninterruptible=%d zombie=%d stopped=%d idle=%d\n",
           t.total, t.running, t.sleeping, t.uninterruptible, t.zombie, t.stopped, t.idle);
    printf("cpu=%s\n", CPUinfo().c_str());

    MemInfo m = readMemInfo();
    DiskInfo d = readDiskInfo("/");
#ifdef __APPLE__
    printf("ram_used=%s ram_total=%s   (top PhysMem)\n", formatTopBytes(m.ramUsed).c_str(), formatTopBytes(m.ramTotal).c_str());
    printf("swap_used=%.2fM swap_total=%.2fM   (sysctl vm.swapusage)\n", m.swapUsed / 1048576.0, m.swapTotal / 1048576.0);
    printf("disk_used=%s disk_total=%s   (df -h /)\n", formatBytes(d.used, false, "i").c_str(), formatBytes(d.total, false, "i").c_str());
    float temp;
    if (readTemperature(temp))
        printf("temperature=%.1f C\n", temp);
    else
        printf("temperature=n/a\n");
    FanInfo f = readFan();
    printf("fan available=%d status=%s speed=%d level=%s\n", f.available, f.status.c_str(), f.speed, f.level.c_str());
#else
    printf("ram_used=%s ram_total=%s\n", formatBytes(m.ramUsed, false, "i").c_str(), formatBytes(m.ramTotal, false, "i").c_str());
    printf("swap_used=%s swap_total=%s\n", formatBytes(m.swapUsed, false, "i").c_str(), formatBytes(m.swapTotal, false, "i").c_str());
    printf("disk_used=%s disk_total=%s\n", formatBytes(d.used, true, "").c_str(), formatBytes(d.total, true, "").c_str());
#endif

    for (const IP4 &ip : readIP4s().ip4s)
        printf("ip4 %s %s\n", ip.name.c_str(), ip.addressBuffer);
    for (const Proc &p : readProcesses())
        if (p.name == "monitor")
            printf("proc monitor pid=%d state=%c mem=%s\n", p.pid, p.state, formatTopBytes(p.rss).c_str());
    for (const NetDev &n : readNetDevs())
        printf("net %s rx_bytes=%llu rx_packets=%llu tx_bytes=%llu tx_packets=%llu rx=%s tx=%s\n",
               n.name.c_str(), n.rx.bytes, n.rx.packets, n.tx.bytes, n.tx.packets,
               formatNetBytes(n.rx.bytes).c_str(), formatNetBytes(n.tx.bytes).c_str());

    // Unit conversion rule from the subject.
    printf("convert 452755738 => %s\n", formatNetBytes(452755738ULL).c_str());
    return 0;
}
