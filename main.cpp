#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>


#pragma comment(lib, "iphlpapi.lib")

namespace fs = std::filesystem;

class WinsockScope {
public:
  WinsockScope() {
    WSADATA wsaData{};
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
      throw std::runtime_error("WSAStartup failed.");
    }
  }
  ~WinsockScope() { WSACleanup(); }
  WinsockScope(const WinsockScope &) = delete;
  WinsockScope &operator=(const WinsockScope &) = delete;
};

using MacAddress = std::array<uint8_t, 6>;
using MagicPacket = std::array<uint8_t, 102>;

struct HostEntry {
  std::string mac;
  std::string ip = "255.255.255.255";
  uint16_t port = 9;
};

enum class Command { Wake, AddAlias, RemoveAlias, ListAliases, Help };

struct AppOptions {
  Command cmd = Command::Wake;
  std::string target;
  std::string aliasName;
  std::optional<std::string> ip;
  std::optional<uint16_t> port;
};

std::string Trim(std::string_view sv) {
  const auto start = sv.find_first_not_of(" \t\r\n");
  if (start == std::string_view::npos)
    return "";
  const auto end = sv.find_last_not_of(" \t\r\n");
  return std::string{sv.substr(start, end - start + 1)};
}

fs::path GetConfigFilePath() {
  wchar_t exePath[MAX_PATH]{};
  GetModuleFileNameW(nullptr, exePath, MAX_PATH);
  return fs::path(exePath).parent_path() / "wol_hosts.ini";
}

std::map<std::string, HostEntry> LoadHosts(const fs::path &filePath) {
  std::map<std::string, HostEntry> hosts;
  std::ifstream file(filePath);
  if (!file.is_open())
    return hosts;

  std::string line;
  std::string currentSection;
  bool isFirstLine = true;

  while (std::getline(file, line)) {
    if (isFirstLine) {
      isFirstLine = false;
      if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
          static_cast<unsigned char>(line[1]) == 0xBB &&
          static_cast<unsigned char>(line[2]) == 0xBF) {
        line.erase(0, 3);
      }
    }

    line = Trim(line);
    if (line.empty() || line.starts_with(';') || line.starts_with('#')) {
      continue;
    }

    if (line.starts_with('[') && line.ends_with(']')) {
      currentSection = Trim(line.substr(1, line.size() - 2));
      if (!currentSection.empty()) {
        hosts[currentSection] = HostEntry{};
      }
    } else if (!currentSection.empty()) {
      const auto eqPos = line.find('=');
      if (eqPos == std::string::npos)
        continue;

      std::string key = Trim(line.substr(0, eqPos));
      std::string val = Trim(line.substr(eqPos + 1));

      if (key == "mac") {
        hosts[currentSection].mac = val;
      } else if (key == "ip") {
        hosts[currentSection].ip = val;
      } else if (key == "port") {
        uint16_t p = 9;
        auto [ptr, ec] =
            std::from_chars(val.data(), val.data() + val.size(), p);
        if (ec == std::errc{} && p > 0) {
          hosts[currentSection].port = p;
        }
      }
    }
  }
  return hosts;
}

bool SaveHosts(const fs::path &filePath,
               const std::map<std::string, HostEntry> &hosts) {
  std::ofstream file(filePath, std::ios::trunc);
  if (!file.is_open())
    return false;

  file << "; Wake-on-LAN Saved Hosts Configuration\n\n";
  for (const auto &[name, entry] : hosts) {
    file << std::format("[{}]\n", name);
    file << std::format("mac={}\n", entry.mac);
    file << std::format("ip={}\n", entry.ip);
    file << std::format("port={}\n\n", entry.port);
  }
  return true;
}

void PrintUsage(std::string_view progName) {
  std::cout << std::format(
      "Usage:\n"
      "  {} <MAC_ADDRESS | ALIAS> [-i <IP>] [-p <PORT>]\n"
      "  {} -a <ALIAS> <MAC_ADDRESS> [-i <IP>] [-p <PORT>]\n"
      "  {} -d <ALIAS>\n"
      "  {} -l\n\n"
      "Options:\n"
      "  -i <IP>       Target WAN IP or Broadcast IP (default: "
      "255.255.255.255)\n"
      "  -p <PORT>     Target UDP port (1-65535, default: 9)\n"
      "  -a <ALIAS>    Save/Update a PC alias with MAC, IP, and Port\n"
      "  -d <ALIAS>    Delete a saved PC alias\n"
      "  -l            List all saved PC aliases\n",
      progName, progName, progName, progName);
}

std::optional<AppOptions> ParseArguments(int argc, char *argv[]) {
  if (argc < 2)
    return std::nullopt;

  AppOptions opts;

  for (int i = 1; i < argc; ++i) {
    std::string_view arg = argv[i];

    if (arg == "-h" || arg == "--help") {
      opts.cmd = Command::Help;
      return opts;
    } else if (arg == "-l") {
      opts.cmd = Command::ListAliases;
    } else if (arg == "-a") {
      if (i + 1 >= argc) {
        std::cerr << "Error: -a requires an alias name.\n";
        return std::nullopt;
      }
      opts.cmd = Command::AddAlias;
      opts.aliasName = argv[++i];
    } else if (arg == "-d") {
      if (i + 1 >= argc) {
        std::cerr << "Error: -d requires an alias name.\n";
        return std::nullopt;
      }
      opts.cmd = Command::RemoveAlias;
      opts.aliasName = argv[++i];
    } else if (arg == "-i") {
      if (i + 1 >= argc) {
        std::cerr << "Error: -i requires an IP address.\n";
        return std::nullopt;
      }
      opts.ip = argv[++i];
    } else if (arg == "-p") {
      if (i + 1 >= argc) {
        std::cerr << "Error: -p requires a port number.\n";
        return std::nullopt;
      }
      std::string_view portStr = argv[++i];
      uint16_t parsedPort = 0;
      auto [ptr, ec] = std::from_chars(
          portStr.data(), portStr.data() + portStr.size(), parsedPort);
      if (ec != std::errc{} || ptr != portStr.data() + portStr.size() ||
          parsedPort == 0) {
        std::cerr << std::format("Error: Invalid port number '{}'.\n", portStr);
        return std::nullopt;
      }
      opts.port = parsedPort;
    } else if (!arg.starts_with('-') && opts.target.empty()) {
      opts.target = arg;
    } else {
      std::cerr << std::format("Error: Unexpected argument '{}'.\n", arg);
      return std::nullopt;
    }
  }

  return opts;
}

std::optional<MacAddress> ParseMacAddress(std::string_view macStr) {
  MacAddress mac{};
  std::string normalized{macStr};

  for (char &ch : normalized) {
    if (ch == ':' || ch == '-')
      ch = ' ';
  }

  std::istringstream iss(normalized);
  unsigned int byteVal = 0;
  size_t count = 0;

  while (iss >> std::hex >> byteVal) {
    if (byteVal > 0xFF || count >= 6)
      return std::nullopt;
    mac[count++] = static_cast<uint8_t>(byteVal);
  }

  if (count != 6 || !iss.eof())
    return std::nullopt;
  return mac;
}

MagicPacket CreateMagicPacket(const MacAddress &mac) {
  MagicPacket packet{};
  std::fill_n(packet.begin(), 6, 0xFF);
  for (size_t i = 0; i < 16; ++i) {
    std::copy(mac.begin(), mac.end(), packet.begin() + 6 + (i * 6));
  }
  return packet;
}

// 현재 활성화된 모든 로컬 IPv4 어댑터 주소 목록 조회
std::vector<in_addr> GetActiveLocalIPv4Addresses() {
  std::vector<in_addr> localAddrs;
  ULONG bufLen = 15000;
  std::vector<uint8_t> buffer(bufLen);
  auto *adapterAddresses =
      reinterpret_cast<IP_ADAPTER_ADDRESSES *>(buffer.data());

  if (GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_PREFIX, nullptr,
                           adapterAddresses,
                           &bufLen) == ERROR_BUFFER_OVERFLOW) {
    buffer.resize(bufLen);
    adapterAddresses = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(buffer.data());
  }

  if (GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_PREFIX, nullptr,
                           adapterAddresses, &bufLen) != NO_ERROR) {
    return localAddrs;
  }

  for (auto *adapter = adapterAddresses; adapter != nullptr;
       adapter = adapter->Next) {
    // 루프백 제외, 실제 연결(Up) 상태인 인터페이스만 선택
    if (adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK ||
        adapter->OperStatus != IfOperStatusUp) {
      continue;
    }

    for (auto *unicast = adapter->FirstUnicastAddress; unicast != nullptr;
         unicast = unicast->Next) {
      if (unicast->Address.lpSockaddr->sa_family == AF_INET) {
        auto *saIn =
            reinterpret_cast<sockaddr_in *>(unicast->Address.lpSockaddr);
        localAddrs.push_back(saIn->sin_addr);
      }
    }
  }
  return localAddrs;
}

// 특정 로컬 IP에 바인딩하여 패킷 전송하는 헬퍼 함수
bool SendViaInterface(std::span<const uint8_t> packet,
                      const sockaddr_in &destAddr,
                      std::optional<in_addr> bindAddr) {
  SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (sock == INVALID_SOCKET)
    return false;

  BOOL broadcastEnable = TRUE;
  setsockopt(sock, SOL_SOCKET, SO_BROADCAST,
             reinterpret_cast<const char *>(&broadcastEnable),
             sizeof(broadcastEnable));

  if (bindAddr.has_value()) {
    sockaddr_in localAddr{};
    localAddr.sin_family = AF_INET;
    localAddr.sin_addr = *bindAddr;
    localAddr.sin_port = 0; // 임시 포트 자동 할당
    if (bind(sock, reinterpret_cast<const sockaddr *>(&localAddr),
             sizeof(localAddr)) == SOCKET_ERROR) {
      closesocket(sock);
      return false;
    }
  }

  int sentBytes =
      sendto(sock, reinterpret_cast<const char *>(packet.data()),
             static_cast<int>(packet.size()), 0,
             reinterpret_cast<const sockaddr *>(&destAddr), sizeof(destAddr));

  closesocket(sock);
  return sentBytes == static_cast<int>(packet.size());
}

bool SendMagicPacket(std::span<const uint8_t> packet,
                     const std::string &targetIp, uint16_t port) {
  sockaddr_in destAddr{};
  destAddr.sin_family = AF_INET;
  destAddr.sin_port = htons(port);

  if (inet_pton(AF_INET, targetIp.c_str(), &destAddr.sin_addr) <= 0) {
    std::cerr << std::format("Invalid IP address format: {}\n", targetIp);
    return false;
  }

  // 255.255.255.255 브로드캐스트인 경우 활성화된 모든 랜카드에 각각 바인딩해
  // 발송
  if (targetIp == "255.255.255.255") {
    const auto localAddrs = GetActiveLocalIPv4Addresses();
    if (!localAddrs.empty()) {
      int successCount = 0;
      for (const auto &localIp : localAddrs) {
        char ipBuf[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &localIp, ipBuf, sizeof(ipBuf));
        if (SendViaInterface(packet, destAddr, localIp)) {
          std::cout << std::format("  -> Sent via adapter ({})\n", ipBuf);
          ++successCount;
        }
      }
      return successCount > 0;
    }
  }
  // 특정 IP(서브넷 브로드캐스트 또는 WAN IP) 지정 시 기본 라우팅 테이블로 전송
  return SendViaInterface(packet, destAddr, std::nullopt);
}
int main(int argc, char *argv[]) {
  const auto optsOpt = ParseArguments(argc, argv);
  if (!optsOpt || optsOpt->cmd == Command::Help) {
    PrintUsage(argv[0]);
    return optsOpt ? 0 : 1;
  }
  const auto &opts = *optsOpt;
  const fs::path configPath = GetConfigFilePath();
  auto hosts = LoadHosts(configPath);
  if (opts.cmd == Command::ListAliases) {
    if (hosts.empty()) {
      std::cout << std::format("No saved aliases found in {}\n",
                               configPath.string());
      return 0;
    }
    std::cout << std::format("Saved Hosts ({}):\n", configPath.string());
    std::cout
        << "------------------------------------------------------------\n";
    for (const auto &[name, entry] : hosts) {
      std::cout << std::format("{:<15} | MAC: {:<17} | IP: {:<15} | Port: {}\n",
                               name, entry.mac, entry.ip, entry.port);
    }
    return 0;
  }
  if (opts.cmd == Command::AddAlias) {
    if (opts.target.empty() || !ParseMacAddress(opts.target)) {
      std::cerr
          << "Error: Valid MAC address is required when adding an alias.\n";
      return 1;
    }
    HostEntry entry;
    entry.mac = opts.target;
    entry.ip = opts.ip.value_or("255.255.255.255");
    entry.port = opts.port.value_or(9);
    hosts[opts.aliasName] = entry;
    if (SaveHosts(configPath, hosts)) {
      std::cout << std::format(
          "Saved alias '{}' -> MAC: {}, IP: {}, Port: {}\n", opts.aliasName,
          entry.mac, entry.ip, entry.port);
      return 0;
    } else {
      std::cerr << "Error: Failed to save configuration file.\n";
      return 1;
    }
  }
  if (opts.cmd == Command::RemoveAlias) {
    if (hosts.erase(opts.aliasName) > 0) {
      SaveHosts(configPath, hosts);
      std::cout << std::format("Removed alias '{}'.\n", opts.aliasName);
      return 0;
    } else {
      std::cerr << std::format("Error: Alias '{}' not found.\n",
                               opts.aliasName);
      return 1;
    }
  }
  if (opts.target.empty()) {
    std::cerr << "Error: Target MAC address or alias is required.\n";
    PrintUsage(argv[0]);
    return 1;
  }
  HostEntry targetEntry;
  std::string resolvedName = "Direct MAC";
  if (auto it = hosts.find(opts.target); it != hosts.end()) {
    targetEntry = it->second;
    resolvedName = std::format("Alias ({})", it->first);
  } else {
    targetEntry.mac = opts.target;
  }
  if (opts.ip)
    targetEntry.ip = *opts.ip;
  if (opts.port)
    targetEntry.port = *opts.port;
  const auto macOpt = ParseMacAddress(targetEntry.mac);
  if (!macOpt) {
    std::cerr << std::format(
        "Error: '{}' is neither a saved alias nor a valid MAC address.\n",
        opts.target);
    return 1;
  }
  try {
    WinsockScope wsa;
    const auto packet = CreateMagicPacket(*macOpt);
    std::cout << std::format("Sending magic packet to {}:{} with {} ({})...\n",
                             targetEntry.ip, targetEntry.port, targetEntry.mac,
                             resolvedName);
    if (SendMagicPacket(packet, targetEntry.ip, targetEntry.port)) {
      std::cout << "Magic packet sent successfully!\n";
    } else {
      std::cerr << "Failed to send magic packet.\n";
      return 1;
    }
  } catch (const std::exception &ex) {
    std::cerr << std::format("Exception: {}\n", ex.what());
    return 1;
  }
  return 0;
}