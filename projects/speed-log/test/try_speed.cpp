// The test the board runs, from a computer: the same request, and the same rules for reading the answer.
// It asks the real test server, so it uses data: as many bytes as you tell it. Nothing is saved.
//   Windows:       cl /EHsc try_speed.cpp
//   Linux, macOS:  g++ -std=c++17 try_speed.cpp -o try_speed
//   try_speed [bytes] [connections] [window] [server] [path]
// With a third number, each connection takes in only that many bytes before the server has to wait.
// The board's number is 5760. That shows on a computer what the board's limit does to the result.
// With a server and a path it asks another server. A path that ends with = gets the number of bytes added.
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
typedef SOCKET sock_t;
static void quiet(sock_t s) { u_long on = 1; ioctlsocket(s, FIONBIO, &on); }
static bool wouldWait() { return WSAGetLastError() == WSAEWOULDBLOCK; }
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int sock_t;
#define closesocket close
static void quiet(sock_t s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
static bool wouldWait() { return errno == EWOULDBLOCK || errno == EAGAIN; }
#endif
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../firmware/speed_log/speed_logic.h"

using namespace speedlog;

static std::string HOST = "speed.cloudflare.com", PATH = "/__down?bytes=";

static uint64_t micros() { return (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static uint32_t millis() { return (uint32_t)(micros() / 1000); }

int main(int argc, char **argv) {
  Plan plan;
  if (argc > 1) plan.bytes = (uint32_t)atol(argv[1]);
  if (argc > 2) plan.streams = atoi(argv[2]);
  plan.fix();
  const int window = argc > 3 ? atoi(argv[3]) : 0, n = plan.streams;
  if (argc > 4) HOST = argv[4];
  if (argc > 5) PATH = argv[5];
#ifdef _WIN32
  WSADATA w;
  WSAStartup(MAKEWORD(2, 2), &w);
#endif
  addrinfo hints = {}, *found = nullptr;
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  if (getaddrinfo(HOST.c_str(), "80", &hints, &found) != 0 || !found) { printf("The name %s was not found.\n", HOST.c_str()); return 1; }

  sock_t line[MAX_STREAMS];
  uint32_t knock = 255;
  for (int i = 0; i < n; i++) {
    line[i] = socket(AF_INET, SOCK_STREAM, 0);
    if (window) setsockopt(line[i], SOL_SOCKET, SO_RCVBUF, (const char *)&window, sizeof window);   // before the knock, so the server is told
    const uint64_t t = micros();
    if (connect(line[i], found->ai_addr, (int)found->ai_addrlen) != 0) { printf("Failed: the test server did not answer.\n"); return 1; }
    const uint32_t ms = (uint32_t)((micros() - t + 500) / 1000);
    if (ms < knock) knock = ms;
    int on = 1;
    setsockopt(line[i], IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof on);
  }
  const std::string ask = std::string("GET ") + PATH + (PATH.back() == '=' ? std::to_string(plan.each()) : "") + " HTTP/1.1\r\nHost: " + HOST +
                          "\r\nUser-Agent: speed-log\r\nAccept: */*\r\nRange: bytes=0-" + std::to_string(plan.each() - 1) + "\r\nConnection: close\r\n\r\n";
  for (int i = 0; i < n; i++) {
    send(line[i], ask.data(), (int)ask.size(), 0);
    quiet(line[i]);
  }

  static uint8_t buf[1460];
  Head head[MAX_STREAMS];
  Meter meter;
  bool notFile = false, gone[MAX_STREAMS] = {false};
  meter.begin(n, millis());
  while (!notFile && !meter.done(millis())) {
    bool any = false;
    for (int i = 0; i < n && !notFile; i++) {
      if (gone[i]) continue;
      const int got = (int)recv(line[i], (char *)buf, sizeof buf, 0);
      if (got > 0) {
        any = true;
        const uint32_t now = millis();
        const int inHead = head[i].feed(buf, got);
        if (head[i].hopeless()) notFile = true;
        else if (got > inHead) meter.got(i, (uint32_t)(got - inHead), now);
        if (meter.of(i) >= plan.each()) meter.end(i);
      } else if (got == 0 || !wouldWait()) {
        gone[i] = true;
        meter.end(i);
      }
    }
    if (!any) {                                  // wait for more, a millisecond at the most
      fd_set set;
      FD_ZERO(&set);
      sock_t top = 0;
      for (int i = 0; i < n; i++) if (!gone[i]) { FD_SET(line[i], &set); if (line[i] > top) top = line[i]; }
      timeval tv = {0, 1000};
      select((int)top + 1, &set, nullptr, nullptr, &tv);
    }
  }
  const uint32_t now = millis();
  for (int i = 0; i < n; i++) closesocket(line[i]);
  freeaddrinfo(found);
  if (notFile) { printf("Failed: the test server sent something that is not the file. It said %d.\n", head[0].status); return 1; }

  const Test t = meter.result((uint8_t)knock, now);
  printf("%d connections, %u bytes asked for, %u bytes came. The server answered in %u ms.\n", n, plan.bytes, meter.all(), knock);
  if (t.what != GOOD) { printf("Failed: it stopped in the middle, or it was too little to measure (%u ms).\n", meter.measuredMs()); return 1; }
  printf("Measured: %.2f Mbit/s, over %u ms.\n", t.speed / 100.0, meter.measuredMs());
  printf("A board that far from the server cannot measure more than about %.1f Mbit/s.\n", limit(t.ms, n) / 100.0);
  return 0;
}
