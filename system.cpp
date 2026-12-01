#include "header.h"

// Reads a whole small file (procfs/sysfs) into a string. Empty on failure.
static string readFile(const string &path)
{
    ifstream file(path);
    if (!file.is_open())
        return "";
    stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

static string trim(const string &s)
{
    size_t start = s.find_first_not_of(" \t\n\r");
    if (start == string::npos)
        return "";
    size_t end = s.find_last_not_of(" \t\n\r");
    return s.substr(start, end - start + 1);
}

// CPU model as written in the "model name" field of /proc/cpuinfo.
// ARM kernels may not expose "model name", so fall back to other fields.
string CPUinfo()
{
    ifstream file("/proc/cpuinfo");
    string line;
    string fallback;
    while (getline(file, line))
    {
        size_t colon = line.find(':');
        if (colon == string::npos)
            continue;
        string key = trim(line.substr(0, colon));
        string value = trim(line.substr(colon + 1));
        if (key == "model name" && !value.empty())
            return value;
        if (fallback.empty() && (key == "Hardware" || key == "Processor" || key == "cpu model"))
            fallback = value;
    }
    return fallback.empty() ? "Unknown" : fallback;
}

static bool isNumber(const char *s)
{
    if (*s == '\0')
        return false;
    for (; *s; s++)
        if (*s < '0' || *s > '9')
            return false;
    return true;
}

// Reads the state letter from /proc/<pid>/stat. The name field is wrapped in
// parentheses and may contain spaces, so we look after the last ')'.
static char readProcState(const string &pid)
{
    string stat = readFile("/proc/" + pid + "/stat");
    size_t close = stat.rfind(')');
    if (close == string::npos || close + 2 >= stat.size())
        return '?';
    return stat[close + 2];
}

// Counts processes by state, like the "Tasks:" line of `top`.
TaskCounts getTaskCounts()
{
    TaskCounts counts = {0, 0, 0, 0, 0, 0, 0};
    DIR *dir = opendir("/proc");
    if (dir == NULL)
        return counts;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL)
    {
        if (!isNumber(entry->d_name))
            continue;
        char state = readProcState(entry->d_name);
        if (state == '?')
            continue; // process exited while we were reading
        counts.total++;
        switch (state)
        {
        case 'R':
            counts.running++;
            break;
        case 'S':
            counts.sleeping++;
            break;
        case 'D':
            counts.uninterruptible++;
            break;
        case 'Z':
            counts.zombie++;
            break;
        case 'T':
        case 't':
            counts.stopped++;
            break;
        case 'I':
            counts.idle++;
            break;
        default:
            break;
        }
    }
    closedir(dir);
    return counts;
}

// First line of /proc/stat: aggregated jiffies of all CPUs.
CPUStats readCPUStats()
{
    CPUStats s = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    ifstream file("/proc/stat");
    string label;
    file >> label >> s.user >> s.nice >> s.system >> s.idle >> s.iowait >> s.irq >> s.softirq >> s.steal >> s.guest >> s.guestNice;
    return s;
}

// CPU temperature in Celsius.
// Order: ThinkPad ACPI (used by the audit), CPU thermal zones, hwmon sensors.
bool readTemperature(float &celsius)
{
    string ibm = readFile("/proc/acpi/ibm/thermal");
    if (!ibm.empty())
    {
        // "temperatures:\t45 40 0 ..."
        size_t colon = ibm.find(':');
        if (colon != string::npos)
        {
            stringstream ss(ibm.substr(colon + 1));
            int t;
            if (ss >> t)
            {
                celsius = (float)t;
                return true;
            }
        }
    }

    const char *preferred[] = {"x86_pkg_temp", "cpu", "coretemp", "k10temp", "soc", "acpitz"};
    string firstZone;
    for (const char *want : preferred)
    {
        for (int i = 0; i < 32; i++)
        {
            string base = "/sys/class/thermal/thermal_zone" + to_string(i);
            string type = trim(readFile(base + "/type"));
            if (type.empty())
                continue;
            if (firstZone.empty())
                firstZone = base;
            if (type.find(want) != string::npos)
            {
                string temp = trim(readFile(base + "/temp"));
                if (!temp.empty())
                {
                    celsius = atof(temp.c_str()) / 1000.0f;
                    return true;
                }
            }
        }
    }
    if (!firstZone.empty())
    {
        string temp = trim(readFile(firstZone + "/temp"));
        if (!temp.empty())
        {
            celsius = atof(temp.c_str()) / 1000.0f;
            return true;
        }
    }

    for (int i = 0; i < 16; i++)
    {
        string temp = trim(readFile("/sys/class/hwmon/hwmon" + to_string(i) + "/temp1_input"));
        if (!temp.empty())
        {
            celsius = atof(temp.c_str()) / 1000.0f;
            return true;
        }
    }
    return false;
}

// Fan status, speed and level.
// ThinkPad ACPI exposes all three; generic hwmon only has rpm and pwm.
FanInfo readFan()
{
    FanInfo fan = {false, "n/a", 0, "n/a"};

    ifstream ibm("/proc/acpi/ibm/fan");
    if (ibm.is_open())
    {
        string line;
        while (getline(ibm, line))
        {
            size_t colon = line.find(':');
            if (colon == string::npos)
                continue;
            string key = trim(line.substr(0, colon));
            string value = trim(line.substr(colon + 1));
            if (key == "status")
                fan.status = value;
            else if (key == "speed")
                fan.speed = atoi(value.c_str());
            else if (key == "level")
                fan.level = value;
        }
        fan.available = true;
        return fan;
    }

    for (int i = 0; i < 16; i++)
    {
        string base = "/sys/class/hwmon/hwmon" + to_string(i);
        string rpm = trim(readFile(base + "/fan1_input"));
        if (rpm.empty())
            continue;
        fan.available = true;
        fan.speed = atoi(rpm.c_str());
        fan.status = fan.speed > 0 ? "active" : "enabled";
        string pwmEnable = trim(readFile(base + "/pwm1_enable"));
        string pwm = trim(readFile(base + "/pwm1"));
        if (pwmEnable == "2")
            fan.level = "auto";
        else if (!pwm.empty())
            fan.level = to_string(atoi(pwm.c_str()) * 100 / 255) + "%";
        return fan;
    }
    return fan;
}
