// SPDX-License-Identifier: GPL-3.0-or-later
// Small iOS 16 counterpart to guest/installer's watchHome. The iOS 27
// installer and its private framework dependencies cannot run on 20G81.
// These are the C interfaces in Darwin's notify.h, dispatch, stdlib,
// unistd and stdio. No SDK headers or firmware files are packaged.
typedef void *Queue;
extern Queue dispatch_get_global_queue(long, unsigned long);
extern void dispatch_main(void) __attribute__((noreturn));
extern unsigned notify_register_dispatch(const char *, int *, Queue, void (^)(int));
extern unsigned notify_get_state(int, unsigned long long *);
extern int mkstemp(char *);
extern int close(int);
extern int rename(const char *, const char *);
extern int unlink(const char *);

#ifndef HOME16_DIRECTORY
#define HOME16_DIRECTORY "/private/var/mobile/Library/Caches/"
#endif

// No contents, no file descriptors shared with Android. Atomic replacement
// lets the observer see a fresh edge even after a subsequent respring.
static int mark(const char *destination) {
  char temp[] = HOME16_DIRECTORY ".iwinter-home-XXXXXX";
  int fd = mkstemp(temp);
  if (fd < 0) return 1;
  if (close(fd) || rename(temp, destination)) {
    unlink(temp);
    return 1;
  }
  return 0;
}

int main(void) {
  int token = 0, visible = 0;
  // finishedstartup can precede the transition out of the boot logo.
  // Record the first affirmative Home state separately. The optional
  // subscription must not break startup tracking if it is unavailable.
  (void)notify_register_dispatch("com.apple.springboard.homescreenunlocked", &visible,
                                 dispatch_get_global_queue(0, 0), ^(int key) {
    static int recorded;
    unsigned long long state = 0;
    if (!notify_get_state(key, &state) && state == 1 &&
        !__atomic_exchange_n(&recorded, 1, __ATOMIC_RELAXED)) {
      if (mark(HOME16_DIRECTORY "iwinter-home-visible"))
        __atomic_store_n(&recorded, 0, __ATOMIC_RELAXED);
    }
  });
  if (notify_register_dispatch("com.apple.springboard.finishedstartup", &token,
                               dispatch_get_global_queue(0, 0), ^(int unused) {
                                 (void)unused;
                                 (void)mark(HOME16_DIRECTORY "iwinter-home-ready");
                               })) return 1;
  (void)mark(HOME16_DIRECTORY "iwinter-home-listening");
  dispatch_main();
}
