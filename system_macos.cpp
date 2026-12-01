// macOS version of system.cpp: CPU model, tasks, CPU load, temperature, fan.
#include "header.h"
#include <sys/sysctl.h>
#include <libproc.h>
#include <sys/proc_info.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

// CPU model, same as `sysctl -n machdep.cpu.brand_string` ("Apple M4").
string CPUinfo()
{
    char buf[256] = {0};
    size_t size = sizeof(buf);
    if (sysctlbyname("machdep.cpu.brand_string", buf, &size, NULL, 0) != 0)
        return "Unknown";
    return buf;
}

// All processes from the kernel. Works for every user without root.
vector<struct kinfo_proc> allKinfo()
{
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0};
    size_t size = 0;
    vector<struct kinfo_proc> list;
    if (sysctl(mib, 4, NULL, &size, NULL, 0) != 0)
        return list;
    size += size / 8; // room for processes started meanwhile
    list.resize(size / sizeof(struct kinfo_proc));
    if (sysctl(mib, 4, list.data(), &size, NULL, 0) != 0)
        return vector<struct kinfo_proc>();
    list.resize(size / sizeof(struct kinfo_proc));
    return list;
}

// Process state letter. Zombie and stopped come from the kernel for every
// process. Running vs sleeping needs thread info, which macOS only gives for
// our own processes (or all of them under sudo); the rest count as sleeping,
// as `top` does when it cannot see them either.
char macProcState(const struct kinfo_proc &kp)
{
    char stat = kp.kp_proc.p_stat;
    if (stat == SZOMB)
        return 'Z';
    if (stat == SSTOP)
        return 'T';
    if (stat == SIDL)
        return 'I';
    struct proc_taskinfo ti;
    if (proc_pidinfo(kp.kp_proc.p_pid, PROC_PIDTASKINFO, 0, &ti, sizeof(ti)) == (int)sizeof(ti) &&
        ti.pti_numrunning > 0)
        return 'R';
    return 'S';
}

TaskCounts getTaskCounts()
{
    TaskCounts counts = {0, 0, 0, 0, 0, 0, 0};
    for (const struct kinfo_proc &kp : allKinfo())
    {
        counts.total++;
        switch (macProcState(kp))
        {
        case 'R':
            counts.running++;
            break;
        case 'Z':
            counts.zombie++;
            break;
        case 'T':
            counts.stopped++;
            break;
        case 'I':
            counts.idle++;
            break;
        default:
            counts.sleeping++;
            break;
        }
    }
    return counts;
}

// CPU ticks of all cores, like the first line of /proc/stat.
CPUStats readCPUStats()
{
    CPUStats s = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    host_cpu_load_info_data_t load;
    mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
    if (host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO, (host_info_t)&load, &count) != KERN_SUCCESS)
        return s;
    s.user = load.cpu_ticks[CPU_STATE_USER];
    s.system = load.cpu_ticks[CPU_STATE_SYSTEM];
    s.idle = load.cpu_ticks[CPU_STATE_IDLE];
    s.nice = load.cpu_ticks[CPU_STATE_NICE];
    return s;
}

// ---------------------------------------------------------------------------
// SMC (System Management Controller): fans on every Mac, temperature on Intel.
// ---------------------------------------------------------------------------

struct SMCVersion
{
    char major, minor, build, reserved;
    UInt16 release;
};

struct SMCPLimit
{
    UInt16 version, length;
    UInt32 cpuPLimit, gpuPLimit, memPLimit;
};

struct SMCKeyInfo
{
    UInt32 dataSize;
    UInt32 dataType;
    char dataAttributes;
};

struct SMCParam
{
    UInt32 key;
    SMCVersion vers;
    SMCPLimit pLimitData;
    SMCKeyInfo keyInfo;
    char result, status, data8;
    UInt32 data32;
    UInt8 bytes[32];
};

static const int SMC_KERNEL_INDEX = 2;
static const char SMC_READ_BYTES = 5;
static const char SMC_READ_KEYINFO = 9;

static UInt32 fourCC(const char *s)
{
    return ((UInt32)s[0] << 24) | ((UInt32)s[1] << 16) | ((UInt32)s[2] << 8) | (UInt32)s[3];
}

static io_connect_t smcConnection()
{
    static io_connect_t conn = 0;
    static bool tried = false;
    if (tried)
        return conn;
    tried = true;
    io_service_t service = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("AppleSMC"));
    if (service == 0)
        return 0;
    if (IOServiceOpen(service, mach_task_self(), 0, &conn) != KERN_SUCCESS)
        conn = 0;
    IOObjectRelease(service);
    return conn;
}

static bool smcCall(SMCParam &in, SMCParam &out)
{
    io_connect_t conn = smcConnection();
    if (conn == 0)
        return false;
    size_t outSize = sizeof(SMCParam);
    return IOConnectCallStructMethod(conn, SMC_KERNEL_INDEX, &in, sizeof(SMCParam), &out, &outSize) == KERN_SUCCESS &&
           out.result == 0;
}

// Reads an SMC key as a number. Handles the common data types.
static bool smcRead(const char *key, double &value)
{
    SMCParam in, out;
    memset(&in, 0, sizeof(in));
    memset(&out, 0, sizeof(out));
    in.key = fourCC(key);
    in.data8 = SMC_READ_KEYINFO;
    if (!smcCall(in, out))
        return false;
    UInt32 size = out.keyInfo.dataSize;
    UInt32 type = out.keyInfo.dataType;

    in.keyInfo.dataSize = size;
    in.data8 = SMC_READ_BYTES;
    memset(&out, 0, sizeof(out));
    if (!smcCall(in, out) || size == 0)
        return false;

    const UInt8 *b = out.bytes;
    if (type == fourCC("flt ") && size == 4)
    {
        float f;
        memcpy(&f, b, 4);
        value = f;
    }
    else if (type == fourCC("fpe2") && size == 2)
        value = ((b[0] << 8) | b[1]) / 4.0;
    else if (type == fourCC("sp78") && size == 2)
        value = (int16_t)((b[0] << 8) | b[1]) / 256.0;
    else if (type == fourCC("ui8 "))
        value = b[0];
    else if (type == fourCC("ui16"))
        value = (b[0] << 8) | b[1];
    else
        return false;
    return true;
}

// ---------------------------------------------------------------------------
// Temperature: Apple Silicon exposes CPU die sensors through IOHID (no root).
// ---------------------------------------------------------------------------

extern "C"
{
    typedef struct __IOHIDEventSystemClient *IOHIDEventSystemClientRef;
    typedef struct __IOHIDServiceClient *IOHIDServiceClientRef;
    typedef struct __IOHIDEvent *IOHIDEventRef;
    IOHIDEventSystemClientRef IOHIDEventSystemClientCreate(CFAllocatorRef allocator);
    int IOHIDEventSystemClientSetMatching(IOHIDEventSystemClientRef client, CFDictionaryRef match);
    CFArrayRef IOHIDEventSystemClientCopyServices(IOHIDEventSystemClientRef client);
    IOHIDEventRef IOHIDServiceClientCopyEvent(IOHIDServiceClientRef service, int64_t type, int32_t options, int64_t timestamp);
    CFTypeRef IOHIDServiceClientCopyProperty(IOHIDServiceClientRef service, CFStringRef property);
    double IOHIDEventGetFloatValue(IOHIDEventRef event, int32_t field);
}

static const int64_t kHIDEventTypeTemperature = 15;
static const int32_t kHIDTemperatureField = 15 << 16;

// CPU die sensors ("PMU tdie*"), looked up once.
static vector<IOHIDServiceClientRef> &cpuSensors()
{
    static vector<IOHIDServiceClientRef> sensors;
    static bool loaded = false;
    if (loaded)
        return sensors;
    loaded = true;

    IOHIDEventSystemClientRef client = IOHIDEventSystemClientCreate(kCFAllocatorDefault);
    if (client == NULL)
        return sensors;
    int page = 0xff00, usage = 5; // Apple vendor page, temperature sensor
    CFNumberRef pageNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &page);
    CFNumberRef usageNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &usage);
    const void *keys[] = {CFSTR("PrimaryUsagePage"), CFSTR("PrimaryUsage")};
    const void *values[] = {pageNum, usageNum};
    CFDictionaryRef match = CFDictionaryCreate(kCFAllocatorDefault, keys, values, 2,
                                               &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    IOHIDEventSystemClientSetMatching(client, match);
    CFRelease(match);
    CFRelease(pageNum);
    CFRelease(usageNum);

    CFArrayRef services = IOHIDEventSystemClientCopyServices(client);
    if (services == NULL)
        return sensors;
    for (CFIndex i = 0; i < CFArrayGetCount(services); i++)
    {
        IOHIDServiceClientRef service = (IOHIDServiceClientRef)CFArrayGetValueAtIndex(services, i);
        CFStringRef product = (CFStringRef)IOHIDServiceClientCopyProperty(service, CFSTR("Product"));
        if (product == NULL)
            continue;
        char name[128] = {0};
        CFStringGetCString(product, name, sizeof(name), kCFStringEncodingUTF8);
        CFRelease(product);
        if (strstr(name, "tdie") != NULL)
        {
            CFRetain(service);
            sensors.push_back(service);
        }
    }
    CFRelease(services);
    return sensors;
}

// CPU temperature in Celsius: the hottest CPU die sensor on Apple Silicon,
// the CPU proximity/die SMC key on Intel Macs.
bool readTemperature(float &celsius)
{
    double hottest = -1000.0;
    for (IOHIDServiceClientRef sensor : cpuSensors())
    {
        IOHIDEventRef event = IOHIDServiceClientCopyEvent(sensor, kHIDEventTypeTemperature, 0, 0);
        if (event == NULL)
            continue;
        double t = IOHIDEventGetFloatValue(event, kHIDTemperatureField);
        CFRelease(event);
        if (t > hottest && t < 150.0)
            hottest = t;
    }
    if (hottest > -1000.0)
    {
        celsius = (float)hottest;
        return true;
    }

    const char *intelKeys[] = {"TC0P", "TC0D", "TC0E", "TC0F"};
    for (const char *key : intelKeys)
    {
        double t;
        if (smcRead(key, t) && t > 0.0)
        {
            celsius = (float)t;
            return true;
        }
    }
    return false;
}

// Fan 0 from the SMC: status, current speed and level (percent between the
// fan's minimum and maximum speed). Fanless Macs (MacBook Air) have none.
FanInfo readFan()
{
    FanInfo fan = {false, "n/a", 0, "n/a"};
    double count = 0;
    if (!smcRead("FNum", count) || count < 1)
        return fan;

    double speed = 0, minSpeed = 0, maxSpeed = 0, mode = 0;
    smcRead("F0Ac", speed);
    smcRead("F0Mn", minSpeed);
    smcRead("F0Mx", maxSpeed);
    bool forced = smcRead("F0Md", mode) && mode == 1;

    fan.available = true;
    fan.speed = (int)speed;
    fan.status = speed > 0 ? "active" : "enabled";
    int percent = 0;
    if (maxSpeed > minSpeed)
        percent = (int)(100.0 * (speed - minSpeed) / (maxSpeed - minSpeed));
    if (percent < 0)
        percent = 0;
    fan.level = string(forced ? "manual " : "auto ") + to_string(percent) + "%";
    return fan;
}
