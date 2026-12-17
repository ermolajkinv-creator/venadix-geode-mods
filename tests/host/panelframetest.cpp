// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the real panel socket writer and ARM64 pixel conversion without a guest.
#include "../../kernel/hostlink.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <poll.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <mutex>
#include <vector>

namespace idroid {
int create_host_thread(pthread_t* t, const pthread_attr_t* a, void* (*fn)(void*), void* arg) {
  return pthread_create(t, a, fn, arg);
}
}

using namespace idroid::hostlink;
static constexpr uint32_t width = 1440, height = 1600;
static std::mutex pixels_lock;
static std::vector<uint32_t> pixels(width * height);

static bool lock_picture(Picture* p) {
  pixels_lock.lock();
  *p = {reinterpret_cast<const uint8_t*>(pixels.data()), width, height, width * 4, false};
  return true;
}

static void receive_frame(int fd, uint32_t rgba) {
  uint32_t header[4];
  for (;;) {
    if (recv(fd, header, sizeof header, MSG_WAITALL) != sizeof header) {
      fprintf(stderr, "no frame for RGBA %#x\n", rgba);
      exit(1);
    }
    if (header[0] != 0x57504449 /* IDPW */) break;
  }
  if (header[0] != 0x42464449 || header[1] != width || header[2] != height) exit(2);
  std::vector<uint32_t> out(width * height);
  if (recv(fd, out.data(), out.size() * 4, MSG_WAITALL) != ssize_t(out.size() * 4)) exit(3);
  for (uint32_t pixel : out) if (pixel != rgba) exit(4);
  printf("ok   panel socket %ux%u RGBA %#x\n", width, height, rgba);
}
int main(int argc, char** argv) {
  if (argc != 2) return 5;
  g_panel_socket = argv[1];
  g_port = 0;
  static std::atomic<int> restores{0};
  set_input_sink([](const Input& in) {
    if (in.kind == Input::kRestoreDisplay) ++restores;
    else if (in.kind != Input::kDisconnected) restores = -100;
  });
  set_scanout(lock_picture, [] { pixels_lock.unlock(); });
  start();
  sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  if (strlen(g_panel_socket) >= sizeof addr.sun_path) return 6;
  strcpy(addr.sun_path, g_panel_socket);
  int fd = -1;
  for (int attempt = 0; attempt < 200; ++attempt) {
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return 7;
    if (!connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr)) break;
    close(fd);
    fd = -1;
    usleep(10000);
  }
  if (fd < 0) return 8;
  timeval timeout{5, 0};
  if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout)) return 9;
  receive_frame(fd, 0xff000000);
  {
    std::lock_guard<std::mutex> hold(pixels_lock);
    std::fill(pixels.begin(), pixels.end(), 0x00112233);
  }
  changed();
  receive_frame(fd, 0xff332211);
  {
    std::lock_guard<std::mutex> hold(pixels_lock);
    std::fill(pixels.begin(), pixels.end(), 0x00ffffff);
  }
  changed();
  receive_frame(fd, 0xffffffff);
  // The client has discarded the white bitmap after the GPU took over.
  // The GPU now hides, but the fallback pixels are identical to the last
  // ones sent. Only this client's explicit IDNP refresh should repeat them.
  uint32_t refresh[] = {0x504e4449, 1, 1, 0, 0};
  if (send(fd, refresh, sizeof refresh, MSG_NOSIGNAL) != sizeof refresh) return 10;
  receive_frame(fd, 0xffffffff);
  changed();
  pollfd check{fd, POLLIN, 0};
  if (poll(&check, 1, 150) != 0) return 11;
  {
    std::lock_guard<std::mutex> hold(pixels_lock);
    std::fill(pixels.begin(), pixels.end(), 0x00445566);
  }
  changed(true);
  if (poll(&check, 1, 150) != 0) return 12;
  changed();
  receive_frame(fd, 0xff665544);
  puts("ok   one-shot panel refresh preserves deduplication and GPU filtering");
  uint32_t restore[] = {0x504e4449, 1, 2, 0, 1};
  if (send(fd, restore, sizeof restore, MSG_NOSIGNAL) != sizeof restore) return 13;
  restore[4] = 0;
  if (send(fd, restore, sizeof restore, MSG_NOSIGNAL) != sizeof restore) return 14;
  for (int i = 0; i < 100 && !restores.load(); ++i) usleep(10000);
  if (restores != 1 || poll(&check, 1, 150) != 0) return 15;
  puts("ok   GPU restore is delivered once, without an extra bitmap or HID event");
  close(fd);
}
