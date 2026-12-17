// SPDX-License-Identifier: GPL-3.0-or-later
#include "dyld_config.h"

#include <cassert>
#include <cstdio>

using namespace idroid::loader;

int main(int argc, char** argv) {
  // Synthetic 20G81 fields, or the user's own main cache for integration testing.
  uint8_t header[0x200] = {};
  header[0xd8] = 2;
  header[0x16d] = 6;
  header[0x16e] = 16;
  if (argc > 1) {
    FILE* f = fopen(argv[1], "rb");
    assert(f && fread(header, 1, sizeof header, f) == sizeof header);
    fclose(f);
  }
  assert(!ios16_dynamic_config(header, 0x16c));
  assert(ios16_dynamic_config(header, sizeof header));
  constexpr char file[] = "/System/Cryptexes/OS/System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64e";
  constexpr uint64_t dev = 0x1000004, ino = 0x12345678abcdef01ull;
  alignas(8) uint8_t page[16384] = {};
  assert(!write_dynamic_config(page, 31, true, dev, ino, file));
  assert(write_dynamic_config(page, 32, ios16_dynamic_config(header, sizeof header), dev, ino, file));
  assert(memcmp(page, "dyld_data    v0", 16) == 0);
  uint64_t ids[2];
  memcpy(ids, page + 16, sizeof ids);
  assert(ids[0] == dev && ids[1] == ino);
  for (size_t i = 32; i < sizeof page; ++i) assert(!page[i]);
  header[0xd8] = 1;
  assert(!ios16_dynamic_config(header, sizeof header));
  header[0xd8] = 2;
  header[0x16e] = 27;
  assert(!ios16_dynamic_config(header, sizeof header));
  assert(!write_dynamic_config(page, 256 + strlen(file), false, dev, ino, file));
  assert(write_dynamic_config(page, sizeof page, ios16_dynamic_config(header, sizeof header), dev, ino, file));
  assert(memcmp(page, "dyld_data    v3", 16) == 0);
  memcpy(ids, page + 16, sizeof ids);
  assert(ids[0] == dev && ids[1] == ino);
  uint32_t offsets[2];
  memcpy(offsets, page + 32, sizeof offsets);
  assert(offsets[0] == 80 && offsets[1] == 256);
  assert(!strcmp(reinterpret_cast<char*>(page) + offsets[0], "/System/Cryptexes/OS"));
  assert(!strcmp(reinterpret_cast<char*>(page) + offsets[1], file));
  memset(page, 0, sizeof page);
  assert(write_dynamic_config(page, sizeof page, false, dev, ino, "/System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64e"));
  assert(page[80] == 0);
  puts("dyld config v0 / v3 passed");
}
