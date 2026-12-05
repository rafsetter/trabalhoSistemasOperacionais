// winsock2.h precisa vir antes de windows.h
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

#include "hwcore/NetworkInfo.h"
#include "Internal.h"

#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")

namespace hw
{
    namespace
    {
        const wchar_t* InterfaceTypeName(IFTYPE type)
        {
            switch (type)
            {
                case IF_TYPE_ETHERNET_CSMACD: return L"Ethernet";
                case IF_TYPE_IEEE80211:       return L"Wi-Fi";
                case IF_TYPE_PPP:             return L"PPP";
                case IF_TYPE_TUNNEL:          return L"Túnel";
                case IF_TYPE_WWANPP:
                case IF_TYPE_WWANPP2:         return L"Celular";
                default:                      return L"Outro";
            }
        }

        std::wstring AddressToString(const SOCKADDR* address)
        {
            wchar_t text[INET6_ADDRSTRLEN] {};

            if (address->sa_family == AF_INET)
                InetNtopW(AF_INET, &reinterpret_cast<const sockaddr_in*>(address)->sin_addr, text, std::size(text));
            else if (address->sa_family == AF_INET6)
                InetNtopW(AF_INET6, &reinterpret_cast<const sockaddr_in6*>(address)->sin6_addr, text, std::size(text));

            return text;
        }
    }

    std::vector<NetworkAdapter> QueryNetworkAdapters()
    {
        std::vector<NetworkAdapter> adapters;

        const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
        ULONG size = 16 * 1024;
        std::vector<BYTE> buffer;
        ULONG result = ERROR_BUFFER_OVERFLOW;

        for (int attempt = 0; attempt < 3 && result == ERROR_BUFFER_OVERFLOW; ++attempt)
        {
            buffer.resize(size);
            result = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()), &size);
        }

        if (result != NO_ERROR)
            return adapters;

        for (auto* item = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()); item; item = item->Next)
        {
            if (item->IfType == IF_TYPE_SOFTWARE_LOOPBACK)
                continue;

            NetworkAdapter adapter;
            adapter.name = item->FriendlyName ? item->FriendlyName : L"";
            adapter.description = item->Description ? item->Description : L"";
            adapter.type = InterfaceTypeName(item->IfType);
            adapter.connected = item->OperStatus == IfOperStatusUp;

            if (item->ReceiveLinkSpeed != ULONG64(-1))
                adapter.linkSpeedBitsPerSec = item->ReceiveLinkSpeed;

            for (ULONG i = 0; i < item->PhysicalAddressLength; ++i)
            {
                wchar_t hex[4];
                swprintf_s(hex, i == 0 ? L"%02X" : L"-%02X", item->PhysicalAddress[i]);
                adapter.macAddress += hex;
            }

            for (auto* unicast = item->FirstUnicastAddress; unicast; unicast = unicast->Next)
            {
                const SOCKADDR* address = unicast->Address.lpSockaddr;
                if (address->sa_family == AF_INET)
                    adapter.ipv4.push_back(AddressToString(address));
                else if (address->sa_family == AF_INET6)
                    adapter.ipv6.push_back(AddressToString(address));
            }

            adapters.push_back(adapter);
        }

        return adapters;
    }
}
