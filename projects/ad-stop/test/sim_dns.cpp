// Ad Stop on a computer: the same rules as on the board, with real UDP packets.
//   sim_dns <port to listen on> <service 1 address> <its port> <service 2 address> <its port> [list]
// With the word "list" at the end it first reads a public list from its input into a pretend flash of the board's size.
// It stops when somebody asks for the name quit.adstop.test, or after three minutes.
// Windows:  cl /std:c++17 /EHsc /O2 sim_dns.cpp        Linux and Mac:  g++ -std=c++17 -O2 sim_dns.cpp -o sim_dns
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <fcntl.h>
#include <io.h>
#pragma comment(lib, "ws2_32.lib")
typedef int socklen_t;
#else
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define closesocket close
#endif
#include <chrono>
#include <random>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include "../firmware/ad_stop/block_logic.h"
#include "../firmware/ad_stop/built_in.h"

using namespace adstop;

struct RamFlash {
  std::vector<uint8_t> mem = std::vector<uint8_t>(0x160000, 0xFF);
  uint32_t bytes() const { return (uint32_t)mem.size(); }
  uint32_t look(uint32_t at) const { uint32_t v; memcpy(&v, &mem[at], 4); return v; }
  bool put(uint32_t at, uint32_t v) { uint32_t old; memcpy(&old, &mem[at], 4); old &= v; memcpy(&mem[at], &old, 4); return true; }
  bool wipe(uint32_t from, uint32_t n) { memset(&mem[from], 0xFF, n); return true; }
};

struct Net {
  SOCKET home = INVALID_SOCKET, out = INVALID_SOCKET;
  sockaddr_in service[2];
  std::mt19937 dice{std::random_device{}()};
  void toDevice(uint32_t ip, uint16_t port, const uint8_t *d, int n) {
    sockaddr_in to{};
    to.sin_family = AF_INET; to.sin_addr.s_addr = htonl(ip); to.sin_port = htons(port);
    sendto(home, (const char *)d, n, 0, (sockaddr *)&to, sizeof to);
  }
  void toService(uint8_t via, const uint8_t *d, int n) { sendto(out, (const char *)d, n, 0, (sockaddr *)&service[via], sizeof service[via]); }
  uint16_t random16() { return (uint16_t)dice(); }
};

static uint32_t ms() {
  using namespace std::chrono;
  return (uint32_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

int main(int argc, char **argv) {
  if (argc < 6) { printf("use: sim_dns <port> <service 1> <port> <service 2> <port> [list]\n"); return 2; }
#ifdef _WIN32
  WSADATA w;
  WSAStartup(MAKEWORD(2, 2), &w);
  _setmode(_fileno(stdin), _O_BINARY);
#endif
  static RamFlash flash;
  static BigList<RamFlash> big(flash);
  big.begin();
  if (argc > 6 && !strcmp(argv[6], "list")) {
    Lines<> lines;
    long seen = 0, full = 0;
    auto name = [&](const char *n) { if (big.add(n) < 0) full++; };
    auto line = [&](const char *l) { seen++; listLine(l, name); };
    big.startLoad();
    uint8_t buf[1460];
    for (size_t n; (n = fread(buf, 1, sizeof buf, stdin)) > 0;) lines.feed(buf, (int)n, line);
    lines.end(line);
    const uint32_t got = big.loaded();
    const bool ok = big.finishLoad(1);
    printf("list: %u names from %ld lines, %ld did not fit, %s\n", got, seen, full, ok ? "in use" : "NOT in use");
  }

  static Net net;
  static Server<Net, BigList<RamFlash>> server(net, big);
  server.shortList = SHORT_LIST;
  net.home = socket(AF_INET, SOCK_DGRAM, 0);
  net.out = socket(AF_INET, SOCK_DGRAM, 0);
  sockaddr_in me{};
  me.sin_family = AF_INET; me.sin_port = htons((uint16_t)atoi(argv[1]));
  inet_pton(AF_INET, "127.0.0.1", &me.sin_addr);
  if (bind(net.home, (sockaddr *)&me, sizeof me) != 0) { printf("cannot listen on port %s\n", argv[1]); return 1; }
  me.sin_port = 0;
  bind(net.out, (sockaddr *)&me, sizeof me);
  for (int i = 0; i < 2; i++) {
    net.service[i] = sockaddr_in{};
    net.service[i].sin_family = AF_INET;
    inet_pton(AF_INET, argv[2 + 2 * i], &net.service[i].sin_addr);
    net.service[i].sin_port = htons((uint16_t)atoi(argv[3 + 2 * i]));
  }
  printf("ready\n");
  fflush(stdout);

  const uint32_t start = ms();
  long strangers = 0;
  static uint8_t buf[MAX_PACKET + 64];
  for (bool run = true; run && ms() - start < 180000;) {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(net.home, &set);
    FD_SET(net.out, &set);
    timeval wait{0, 50000};
    select((int)(net.home > net.out ? net.home : net.out) + 1, &set, nullptr, nullptr, &wait);
    sockaddr_in from{};
    socklen_t len = sizeof from;
    if (FD_ISSET(net.home, &set)) {
      const int n = recvfrom(net.home, (char *)buf, sizeof buf, 0, (sockaddr *)&from, &len);
      Question q;
      if (n > 0 && readQuestion(buf, n, q) && !strcmp(q.name, "quit.adstop.test")) run = false;
      else if (n > 0) server.fromDevice(buf, n, ntohl(from.sin_addr.s_addr), ntohs(from.sin_port), ms());
    }
    len = sizeof from;
    if (FD_ISSET(net.out, &set)) {
      const int n = recvfrom(net.out, (char *)buf, sizeof buf, 0, (sockaddr *)&from, &len);
      int via = -1;                                  // an answer counts only when it comes from the address and port we asked
      for (int i = 0; i < 2; i++)
        if (from.sin_addr.s_addr == net.service[i].sin_addr.s_addr && from.sin_port == net.service[i].sin_port) via = i;
      if (n > 0 && via >= 0) server.fromService(buf, n, (uint8_t)via);
      else if (n > 0) strangers++;
    }
    server.tick(ms());
  }
  printf("asked %u, stopped %u, unanswered %u, not readable %u, from strangers %ld, service in use %d\n", server.counts.asked, server.counts.stopped,
         server.unanswered, server.unread, strangers, server.choice.now + 1);
  for (int i = 0; i < server.lastStopped.size() && i < 3; i++) printf("stopped: %s (%s)\n", server.lastStopped.at(i), whyText(server.lastStopped.why(i)));
  closesocket(net.home);
  closesocket(net.out);
  return 0;
}
