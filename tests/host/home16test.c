// SPDX-License-Identifier: GPL-3.0-or-later
// Run the actual listener with a stand-in Darwin notification center.
// No firmware needed. Use a fresh temporary working directory.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define HOME16_DIRECTORY ""
#define main listen16
#include "../../guest/home16/home16.c"
#undef main

void *_NSConcreteGlobalBlock[32];
static void (^post)(int);
static void (^home)(int);
static unsigned long long state;
static unsigned read_error;
static int fail = 1;
Queue dispatch_get_global_queue(long priority, unsigned long flags) {
  assert(priority == 0 && flags == 0);
  return &fail;
}
unsigned notify_register_dispatch(const char *event, int *token, Queue queue, void (^callback)(int)) {
  assert(queue == &fail);
  if (fail) return 1;
  if (!strcmp(event, "com.apple.springboard.homescreenunlocked")) {
    *token = 26;
    home = callback;
    return 0;
  }
  assert(!strcmp(event, "com.apple.springboard.finishedstartup"));
  *token = 25;
  post = callback;
  return 0;
}
unsigned notify_get_state(int token, unsigned long long *out) {
  assert(token == 26);
  *out = state;
  return read_error;
}
void dispatch_main(void) {
  struct stat before, after;
  assert(!access("iwinter-home-listening", F_OK));
  assert(access("iwinter-home-ready", F_OK));
  post(25);
  assert(!stat("iwinter-home-ready", &before));
  post(25);
  assert(!stat("iwinter-home-ready", &after) && before.st_ino != after.st_ino);
  assert(access("iwinter-home-visible", F_OK));
  home(26);
  assert(access("iwinter-home-visible", F_OK));
  state = 1;
  read_error = 1;
  home(26);
  assert(access("iwinter-home-visible", F_OK));
  read_error = 0;
  home(26);
  assert(!stat("iwinter-home-visible", &before));
  home(26);
  assert(!stat("iwinter-home-visible", &after) && before.st_ino == after.st_ino);
  puts("Home16: startup, respring and first affirmative Home event OK");
  exit(0);
}
int main(void) {
  assert(listen16() == 1);
  assert(access("iwinter-home-listening", F_OK) && access("iwinter-home-ready", F_OK));
  fail = 0;
  return listen16();
}
