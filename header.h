// To make sure you don't declare the function more than once by including the header multiple times.
#ifndef header_H
#define header_H

#include "imgui.h"
#include "imgui_impl_sdl.h"
#include "imgui_impl_opengl3.h"
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <vector>
#include <string>
#include <set>
#include <map>
#include <iostream>
#include <sstream>
#include <cmath>
#include <fstream>
#include <unistd.h>
#include <limits.h>
#include <pwd.h>
#include <sys/types.h>
#ifdef __linux__
#include <sys/sysinfo.h>
#endif
#ifdef __APPLE__
#include <sys/sysctl.h>
#include <sys/attr.h>
#endif
#include <sys/statvfs.h>
#include <ctime>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <arpa/inet.h>

using namespace std;

// Aggregated jiffies from the "cpu" line of /proc/stat.
struct CPUStats
{
    long long int user;
    long long int nice;
    long long int system;
    long long int idle;
    long long int iowait;
    long long int irq;
    long long int softirq;
    long long int steal;
    long long int guest;
    long long int guestNice;
};

// One process as read from the OS (/proc/<pid>/stat on Linux, libproc on macOS).
struct Proc
{
    int pid;
    string name;
    char state;
    bool hasUsage;           // false when the OS hides CPU/memory (other users on macOS)
    double cpuSeconds;       // user + system CPU time since start
    unsigned long long rss;  // memory in bytes (resident set; footprint on macOS)
};

// A process row ready to be shown in the table.
struct ProcRow
{
    int pid;
    string name;
    char state;
    float cpu; // percent of one core, like `top`
    float mem; // percent of total RAM
    unsigned long long memBytes;
    bool hasUsage;
};

struct TaskCounts
{
    int total;
    int running;
    int sleeping;
    int uninterruptible;
    int zombie;
    int stopped; // traced or stopped
    int idle;    // interrupted / idle kernel threads
};

struct IP4
{
    string name;
    char addressBuffer[INET_ADDRSTRLEN];
};

struct Networks
{
    vector<IP4> ip4s;
};

// Receive columns of /proc/net/dev.
struct RX
{
    unsigned long long bytes;
    unsigned long long packets;
    unsigned long long errs;
    unsigned long long drop;
    unsigned long long fifo;
    unsigned long long frame;
    unsigned long long compressed;
    unsigned long long multicast;
};

// Transmit columns of /proc/net/dev.
struct TX
{
    unsigned long long bytes;
    unsigned long long packets;
    unsigned long long errs;
    unsigned long long drop;
    unsigned long long fifo;
    unsigned long long colls;
    unsigned long long carrier;
    unsigned long long compressed;
};

struct NetDev
{
    string name;
    RX rx;
    TX tx;
};

struct FanInfo
{
    bool available;
    string status; // "enabled" / "disabled" / "active"
    int speed;     // rpm
    string level;  // "auto", "0".."7", ...
};

struct MemInfo
{
    unsigned long long ramTotal; // bytes
    unsigned long long ramUsed;
    unsigned long long swapTotal;
    unsigned long long swapUsed;
};

struct DiskInfo
{
    unsigned long long total; // bytes
    unsigned long long used;
    unsigned long long avail;
};

// common.cpp (shared by Linux and macOS)
const char *getOsName();
string getUserName();
string getHostName();
DiskInfo readDiskInfo(const char *path);
Networks readIP4s();
float cpuPercent(const CPUStats &prev, const CPUStats &cur);
string formatBytes(unsigned long long bytes, bool roundUp, const char *suffix);
string formatNetBytes(unsigned long long bytes);
string formatTopBytes(unsigned long long bytes);

// system.cpp (Linux) / system_macos.cpp
string CPUinfo();
TaskCounts getTaskCounts();
CPUStats readCPUStats();
bool readTemperature(float &celsius);
FanInfo readFan();

// mem.cpp (Linux) / mem_macos.cpp
MemInfo readMemInfo();
vector<Proc> readProcesses();

// network.cpp (Linux) / network_macos.cpp
vector<NetDev> readNetDevs();

#ifdef __APPLE__
// system_macos.cpp, shared with mem_macos.cpp
vector<struct kinfo_proc> allKinfo();
char macProcState(const struct kinfo_proc &kp);
#endif

#endif
