// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace idroid::loader {

// ABI references: dyld-1066.10 dyld_cache_format.h (dyld_cache_header,
// dyld_cache_dynamic_data_header) and dyld-1378 DynamicRegion. Use the actual
// cache header: fwprep invokes ikernel before the first full guest boot.
inline bool ios16_dynamic_config(const uint8_t* header, size_t length) {
  if (length < 0x170) return false;
  uint32_t platform, version;
  memcpy(&platform, header + 0xd8, 4);
  memcpy(&version, header + 0x16c, 4);
  return platform == 2 && (version >> 16) == 16;
}

// Write into a fresh zero-filled mapping. Both encodings start with a
// 16-byte identifier, followed by two little-endian 64-bit file identifiers.
// v0 resolves the path via fsgetpath. v3 reads the additional string offsets.
inline bool write_dynamic_config(uint8_t* p, size_t length, bool v0, uint64_t dev, uint64_t ino,
                                 const char* cache_path) {
  constexpr char kCryptex[] = "/System/Cryptexes/OS";
  constexpr uint32_t kRoot = 80, kPath = 256;
  if (length < 32 || (!v0 && (length <= kPath || strlen(cache_path) >= length - kPath))) return false;
  memcpy(p, v0 ? "dyld_data    v0" : "dyld_data    v3", 16);
  memcpy(p + 16, &dev, 8);
  memcpy(p + 24, &ino, 8);
  if (!v0) {
    memcpy(p + 32, &kRoot, 4);
    memcpy(p + 36, &kPath, 4);
    if (!strncmp(cache_path, kCryptex, sizeof kCryptex - 1)) memcpy(p + kRoot, kCryptex, sizeof kCryptex);
    memcpy(p + kPath, cache_path, strlen(cache_path) + 1);
  }
  return true;
}

}  // namespace idroid::loader
