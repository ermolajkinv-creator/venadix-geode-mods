# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the 20G81 warmup filter on synthetic descriptors without a firmware image."""

from pathlib import Path
import re
import subprocess
import sys
import tempfile

compiler, emulator = sys.argv[1:]
source = Path("tools/fwprep/cache.go").read_text()
overlay = source.split("var phone16GPUOverlay = []codePatch{", 1)[1].split("\n}", 1)[0]
words = re.findall(r"^\s*(0x[0-9a-f]{8}),", overlay, re.MULTILINE)
assert len(words) == 7

# Reproduce the 20G81 descriptor layout documented in fwprep. No guest code.
asm = """
.text
.global filter
filter:
    stp x29, x30, [sp, #-16]!
    sub sp, sp, #512
    add x29, sp, #512
    strb w0, [sp, #314]
    strb w1, [sp, #325]
    strb w2, [sp, #429]
test_block:
""" + "".join(f"    .inst {word}\n" for word in words) + """
    mov w0, w8
    b done
.org test_block + 0x70
    mov w0, #-1
    b done
.org test_block + 0x80
    mov w0, #-2
done:
    add sp, sp, #512
    ldp x29, x30, [sp], #16
    ret
"""

test = """
extern "C" int filter(int, int, int);
int main() {
    for (int id = 0; id < 256; ++id)
        for (int flags = 0; flags < 256; ++flags)
            for (int hdr : {0, 4, 251, 255}) {
                int recipe = id & 127;
                int expected = (flags & 128) || recipe == 86 ? -1 : (hdr & 4) ? -2 : recipe;
                if (filter(id, flags, hdr) != expected) return 1;
            }
}
"""
with tempfile.TemporaryDirectory() as d:
    code = Path(d) / "filter.S"
    main = Path(d) / "test.cpp"
    binary = Path(d) / "test"
    code.write_text(asm)
    main.write_text("#include <initializer_list>\n" + test)
    subprocess.run([compiler, "-O2", "-static", code, main, "-o", binary], check=True)
    subprocess.run([emulator, "-cpu", "cortex-a72", binary], check=True)
print("20G81 Metal warmup: 262144 ARM64 descriptor checks passed")
