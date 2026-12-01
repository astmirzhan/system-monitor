// macOS version of mem.cpp: RAM, swap and the process list.
#include "header.h"
#include <sys/sysctl.h>
#include <libproc.h>
#include <sys/proc_info.h>
#include <mach/mach.h>
#include <mach/mach_time.h>

// RAM like the "PhysMem" line of `top` (used = total - free pages) and swap
// like `sysctl vm.swapusage`.
MemInfo readMemInfo()
{
    MemInfo info = {0, 0, 0, 0};

    uint64_t total = 0;
    size_t size = sizeof(total);
    sysctlbyname("hw.memsize", &total, &size, NULL, 0);

    vm_statistics64_data_t vm;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    vm_size_t pageSize = 0;
    host_page_size(mach_host_self(), &pageSize);
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vm, &count) == KERN_SUCCESS)
    {
        unsigned long long freeBytes = (unsigned long long)vm.free_count * pageSize;
        info.ramUsed = freeBytes < total ? total - freeBytes : 0;
    }
    info.ramTotal = total;

    struct xsw_usage swap;
    size = sizeof(swap);
    if (sysctlbyname("vm.swapusage", &swap, &size, NULL, 0) == 0)
    {
        info.swapTotal = swap.xsu_total;
        info.swapUsed = swap.xsu_used;
    }
    return info;
}

// Every process. Name, pid and state are visible for all of them. CPU time
// and memory only for our own processes, unless the app runs with sudo.
vector<Proc> readProcesses()
{
    static mach_timebase_info_data_t timebase = {0, 0};
    if (timebase.denom == 0)
        mach_timebase_info(&timebase);

    vector<Proc> list;
    for (const struct kinfo_proc &kp : allKinfo())
    {
        Proc p;
        p.pid = kp.kp_proc.p_pid;
        char name[2 * MAXCOMLEN + 1] = {0};
        if (proc_name(p.pid, name, sizeof(name)) > 0)
            p.name = name;
        else
            p.name = kp.kp_proc.p_comm;
        p.state = macProcState(kp);
        p.hasUsage = false;
        p.cpuSeconds = 0.0;
        p.rss = 0;

        struct proc_taskinfo ti;
        if (proc_pidinfo(p.pid, PROC_PIDTASKINFO, 0, &ti, sizeof(ti)) == (int)sizeof(ti))
        {
            // Task times are in mach time units (not ns on Apple Silicon).
            double units = (double)(ti.pti_total_user + ti.pti_total_system);
            p.cpuSeconds = units * timebase.numer / timebase.denom / 1e9;
            p.rss = ti.pti_resident_size;
            // `top` shows the memory footprint in its MEM column.
            rusage_info_v2 ru;
            if (proc_pid_rusage(p.pid, RUSAGE_INFO_V2, (rusage_info_t *)&ru) == 0)
                p.rss = ru.ri_phys_footprint;
            p.hasUsage = true;
        }
        list.push_back(p);
    }
    return list;
}
