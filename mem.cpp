#include "header.h"

// Major version of `free` (procps-ng). It changed how "used" RAM is computed:
//   < 4: used = total - free - buffers - cache
//  >= 4: used = total - available
static int freeMajorVersion()
{
    static int version = -1;
    if (version != -1)
        return version;
    version = 4;
    FILE *pipe = popen("free -V 2>/dev/null", "r");
    if (pipe == NULL)
        return version;
    char buf[128] = {0};
    if (fgets(buf, sizeof(buf), pipe) != NULL)
    {
        // "free from procps-ng 3.3.17"
        const char *p = buf;
        while (*p && (*p < '0' || *p > '9'))
            p++;
        if (*p)
            version = atoi(p);
    }
    pclose(pipe);
    return version;
}

// Physical memory and swap usage from /proc/meminfo, matching `free`.
MemInfo readMemInfo()
{
    map<string, unsigned long long> kb;
    ifstream file("/proc/meminfo");
    string key;
    unsigned long long value;
    string unit;
    string line;
    while (getline(file, line))
    {
        stringstream ss(line);
        if (ss >> key >> value)
        {
            key.pop_back(); // drop ':'
            kb[key] = value;
        }
    }

    MemInfo info;
    unsigned long long total = kb["MemTotal"];
    unsigned long long used;
    if (freeMajorVersion() >= 4 && kb.count("MemAvailable"))
        used = total - kb["MemAvailable"];
    else
    {
        unsigned long long cache = kb["Cached"] + kb["SReclaimable"];
        unsigned long long notUsed = kb["MemFree"] + kb["Buffers"] + cache;
        used = notUsed < total ? total - notUsed : total - kb["MemFree"];
    }
    info.ramTotal = total * 1024;
    info.ramUsed = used * 1024;
    info.swapTotal = kb["SwapTotal"] * 1024;
    info.swapUsed = (kb["SwapTotal"] - kb["SwapFree"]) * 1024;
    return info;
}

// Parses /proc/<pid>/stat for every process.
vector<Proc> readProcesses()
{
    static const long hertz = sysconf(_SC_CLK_TCK);
    static const long pageSize = sysconf(_SC_PAGESIZE);
    vector<Proc> list;
    DIR *dir = opendir("/proc");
    if (dir == NULL)
        return list;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL)
    {
        const char *name = entry->d_name;
        if (name[0] < '0' || name[0] > '9')
            continue;
        ifstream file(string("/proc/") + name + "/stat");
        string stat;
        if (!getline(file, stat))
            continue;

        size_t open = stat.find('(');
        size_t close = stat.rfind(')');
        if (open == string::npos || close == string::npos || close < open)
            continue;

        Proc p;
        p.pid = atoi(stat.c_str());
        p.name = stat.substr(open + 1, close - open - 1);

        // Fields after ')' start at field 3 (state). See `man proc`.
        stringstream ss(stat.substr(close + 2));
        vector<string> f;
        string token;
        while (ss >> token)
            f.push_back(token);
        if (f.size() < 22)
            continue;
        p.state = f[0][0];
        long long utime = atoll(f[11].c_str()); // field 14, clock ticks
        long long stime = atoll(f[12].c_str()); // field 15, clock ticks
        long long rssPages = atoll(f[21].c_str()); // field 24
        p.hasUsage = true;
        p.cpuSeconds = (double)(utime + stime) / (double)hertz;
        p.rss = (unsigned long long)rssPages * (unsigned long long)pageSize;
        list.push_back(p);
    }
    closedir(dir);
    return list;
}
