// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <stddef.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

// Abstract socket names are shared with other apps, including the original
// iDroid and copies in work profiles. Both endpoints run under this app's UID.
static inline socklen_t display_address(struct sockaddr_un* address) {
  address->sun_family = AF_UNIX;
  address->sun_path[0] = 0;
  int n = snprintf(address->sun_path + 1, sizeof address->sun_path - 1,
                   "dev.iwinter.panel.display.%u", (unsigned)getuid());
  return (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + n);
}

static inline int display_same_user(int fd) {
  struct ucred peer;
  socklen_t len = sizeof peer;
  return getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &len) == 0 &&
         len == sizeof peer && peer.uid == getuid();
}
