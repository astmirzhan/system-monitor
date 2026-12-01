#include "header.h"

// Helpers shared by the Linux and macOS builds.

// getOsName, this will get the OS of the current computer
const char *getOsName()
{
#ifdef _WIN32
    return "Windows 32-bit";
#elif _WIN64
    return "Windows 64-bit";
#elif __APPLE__ || __MACH__
    return "macOS";
#elif __linux__
    return "Linux";
#elif __FreeBSD__
    return "FreeBSD";
#elif __unix || __unix__
    return "Unix";
#else
    return "Other";
#endif
}

// The user logged into the session that started the app (same as `who`).
string getUserName()
{
    const char *login = getlogin();
    if (login != NULL && login[0] != '\0')
        return login;
    struct passwd *pw = getpwuid(getuid());
    if (pw != NULL)
        return pw->pw_name;
    const char *env = getenv("USER");
    return env != NULL ? env : "unknown";
}

string getHostName()
{
    char name[256] = {0};
    if (gethostname(name, sizeof(name)) != 0)
        return "unknown";
    return name;
}

// Disk usage of a mount point, matching `df`.
DiskInfo readDiskInfo(const char *path)
{
    DiskInfo info = {0, 0, 0};
    struct statvfs st;
    if (statvfs(path, &st) != 0)
        return info;
    unsigned long long block = st.f_frsize;
    info.total = st.f_blocks * block;
    info.used = (st.f_blocks - st.f_bfree) * block;
    info.avail = st.f_bavail * block;
#ifdef __APPLE__
    // APFS volumes share one container, so blocks - free counts every volume.
    // `df` shows the space used by this volume only; ask for that directly.
    struct attrlist attrs;
    memset(&attrs, 0, sizeof(attrs));
    attrs.bitmapcount = ATTR_BIT_MAP_COUNT;
    attrs.volattr = ATTR_VOL_INFO | ATTR_VOL_SPACEUSED;
    struct
    {
        u_int32_t length;
        off_t spaceUsed;
    } __attribute__((packed)) reply;
    if (getattrlist(path, &attrs, &reply, sizeof(reply), 0) == 0)
        info.used = (unsigned long long)reply.spaceUsed;
#endif
    return info;
}

// IPv4 address of every interface, like `ifconfig` / `ip -4 addr`.
Networks readIP4s()
{
    Networks nets;
    struct ifaddrs *list = NULL;
    if (getifaddrs(&list) != 0)
        return nets;
    for (struct ifaddrs *it = list; it != NULL; it = it->ifa_next)
    {
        if (it->ifa_addr == NULL || it->ifa_addr->sa_family != AF_INET)
            continue;
        IP4 ip;
        ip.name = it->ifa_name;
        struct sockaddr_in *addr = (struct sockaddr_in *)it->ifa_addr;
        inet_ntop(AF_INET, &addr->sin_addr, ip.addressBuffer, INET_ADDRSTRLEN);
        nets.ip4s.push_back(ip);
    }
    freeifaddrs(list);
    return nets;
}

// CPU usage between two samples. guest time is already part of user time.
float cpuPercent(const CPUStats &prev, const CPUStats &cur)
{
    long long prevIdle = prev.idle + prev.iowait;
    long long curIdle = cur.idle + cur.iowait;
    long long prevBusy = prev.user + prev.nice + prev.system + prev.irq + prev.softirq + prev.steal;
    long long curBusy = cur.user + cur.nice + cur.system + cur.irq + cur.softirq + cur.steal;
    long long total = (curIdle + curBusy) - (prevIdle + prevBusy);
    if (total <= 0)
        return 0.0f;
    return 100.0f * (float)(curBusy - prevBusy) / (float)total;
}

// Human readable size in the same style as `free -h` ("3.8Gi", "266Mi")
// and `df -h` ("5.4G", "98G"): one decimal below 10, whole number above.
// `df` rounds up, `free` rounds to the nearest value.
string formatBytes(unsigned long long bytes, bool roundUp, const char *suffix)
{
    const char *units[] = {"B", "K", "M", "G", "T", "P"};
    double value = (double)bytes;
    int unit = 0;
    while (value >= 1024.0 && unit < 5)
    {
        value /= 1024.0;
        unit++;
    }
    char buf[32];
    if (unit == 0)
    {
        snprintf(buf, sizeof(buf), "%lluB", bytes);
        return buf;
    }
    if (value < 10.0)
    {
        double v = roundUp ? ceil(value * 10.0) / 10.0 : value;
        if (v >= 10.0)
            snprintf(buf, sizeof(buf), "%.0f%s%s", v, units[unit], suffix);
        else
            snprintf(buf, sizeof(buf), "%.1f%s%s", v, units[unit], suffix);
    }
    else
    {
        double v = roundUp ? ceil(value) : value;
        snprintf(buf, sizeof(buf), "%.0f%s%s", v, units[unit], suffix);
    }
    return buf;
}

// Picks the largest unit that keeps the value >= 1, so it is never too
// big or too small: 452755738 bytes => "431.78 MB".
string formatNetBytes(unsigned long long bytes)
{
    const char *units[] = {"B", "KB", "MB", "GB"};
    double value = (double)bytes;
    int unit = 0;
    while (value >= 1024.0 && unit < 3)
    {
        value /= 1024.0;
        unit++;
    }
    char buf[32];
    if (unit == 0)
        snprintf(buf, sizeof(buf), "%llu B", bytes);
    else
        snprintf(buf, sizeof(buf), "%.2f %s", value, units[unit]);
    return buf;
}

// Size in the style of macOS `top` ("2510M", "15G"): at most four digits,
// rounded down.
string formatTopBytes(unsigned long long bytes)
{
    const char *units[] = {"B", "K", "M", "G", "T"};
    unsigned long long value = bytes;
    int unit = 0;
    while (value >= 10000 && unit < 4)
    {
        value /= 1024;
        unit++;
    }
    char buf[32];
    snprintf(buf, sizeof(buf), "%llu%s", value, units[unit]);
    return buf;
}
