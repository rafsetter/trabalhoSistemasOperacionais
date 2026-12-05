#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace hw
{
    struct NetworkAdapter
    {
        std::wstring name;             // "Ethernet", "Wi-Fi"
        std::wstring description;      // nome do hardware
        std::wstring type;
        std::wstring macAddress;
        bool connected = false;
        uint64_t linkSpeedBitsPerSec = 0;
        std::vector<std::wstring> ipv4;
        std::vector<std::wstring> ipv6;
    };

    // Ignora a interface de loopback.
    std::vector<NetworkAdapter> QueryNetworkAdapters();
}
