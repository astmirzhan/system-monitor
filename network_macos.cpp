// macOS version of network.cpp: per-interface counters, like `netstat -ib`.
#include "header.h"
#include <sys/sysctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <net/if_dl.h>
#include <net/route.h>
#include <net/if_mib.h>

// Lists interfaces through the routing socket (NET_RT_IFLIST2), then reads each
// one's counters from the interface MIB, which keeps full 64-bit byte counts
// (the routing socket wraps them at 4 GB). Same numbers as `netstat -ib`.
// macOS has no fifo, frame, compressed or carrier counters: they stay 0.
vector<NetDev> readNetDevs()
{
    vector<NetDev> devs;
    int mib[6] = {CTL_NET, PF_ROUTE, 0, 0, NET_RT_IFLIST2, 0};
    size_t size = 0;
    if (sysctl(mib, 6, NULL, &size, NULL, 0) != 0)
        return devs;
    vector<char> buf(size);
    if (sysctl(mib, 6, buf.data(), &size, NULL, 0) != 0)
        return devs;

    for (char *p = buf.data(); p < buf.data() + size;)
    {
        struct if_msghdr *msg = (struct if_msghdr *)p;
        if (msg->ifm_msglen == 0)
            break;
        p += msg->ifm_msglen;
        if (msg->ifm_type != RTM_IFINFO2)
            continue;

        struct if_msghdr2 *msg2 = (struct if_msghdr2 *)msg;
        struct sockaddr_dl *link = (struct sockaddr_dl *)(msg2 + 1);
        NetDev d;
        memset(&d.rx, 0, sizeof(d.rx));
        memset(&d.tx, 0, sizeof(d.tx));
        d.name = string(link->sdl_data, link->sdl_nlen);

        struct ifmibdata mibData;
        size_t mibSize = sizeof(mibData);
        int ifmib[6] = {CTL_NET, PF_LINK, NETLINK_GENERIC, IFMIB_IFDATA, msg2->ifm_index, IFDATA_GENERAL};
        if (sysctl(ifmib, 6, &mibData, &mibSize, NULL, 0) != 0)
            continue;
        const struct if_data64 &data = mibData.ifmd_data;
        d.rx.bytes = data.ifi_ibytes;
        d.rx.packets = data.ifi_ipackets;
        d.rx.errs = data.ifi_ierrors;
        d.rx.drop = data.ifi_iqdrops;
        d.rx.multicast = data.ifi_imcasts;
        d.tx.bytes = data.ifi_obytes;
        d.tx.packets = data.ifi_opackets;
        d.tx.errs = data.ifi_oerrors;
        d.tx.drop = mibData.ifmd_snd_drops;
        d.tx.colls = data.ifi_collisions;
        devs.push_back(d);
    }
    return devs;
}
