#include "header.h"

// Receive and transmit counters of every interface from /proc/net/dev.
vector<NetDev> readNetDevs()
{
    vector<NetDev> devs;
    ifstream file("/proc/net/dev");
    string line;
    getline(file, line); // header line 1
    getline(file, line); // header line 2
    while (getline(file, line))
    {
        size_t colon = line.find(':');
        if (colon == string::npos)
            continue;
        NetDev d;
        stringstream nameStream(line.substr(0, colon));
        nameStream >> d.name;
        // Large counters can touch the colon ("eth0:123"), so split there.
        stringstream ss(line.substr(colon + 1));
        ss >> d.rx.bytes >> d.rx.packets >> d.rx.errs >> d.rx.drop >> d.rx.fifo >> d.rx.frame >> d.rx.compressed >> d.rx.multicast >> d.tx.bytes >> d.tx.packets >> d.tx.errs >> d.tx.drop >> d.tx.fifo >> d.tx.colls >> d.tx.carrier >> d.tx.compressed;
        if (!ss.fail())
            devs.push_back(d);
    }
    return devs;
}
