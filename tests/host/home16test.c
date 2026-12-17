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
static int fail = 1;
Queue dispatch_get_global_queue(long priority, unsigned long flags) {
  assert(priority == 0 && flags == 0);
  return &fail;
}
unsigned notify_register_dispatch(const char *event, int *token, Queue queue, void (^callback)(int)) {
  assert(!strcmp(event, "com.apple.springboard.finishedstartup") && queue == &fail);
  if (fail) return 1;
  *token = 25;
  post = callback;
  return 0;
}
void dispatch_main(void) {
  struct stat before, after;
  assert(!access("iwinter-home-listening", F_OK));
  assert(access("iwinter-home-ready", F_OK));
  post(25);
  assert(!stat("iwinter-home-ready", &before));
  post(25);
  assert(!stat("iwinter-home-ready", &after) && before.st_ino != after.st_ino);
  puts("Home16: event required, atomic respring OK");
  exit(0);
}
int main(void) {
  assert(listen16() == 1);
  assert(access("iwinter-home-listening", F_OK) && access("iwinter-home-ready", F_OK));
  fail = 0;
  return listen16();
}
