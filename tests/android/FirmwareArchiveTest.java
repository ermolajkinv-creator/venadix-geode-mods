// SPDX-License-Identifier: GPL-3.0-or-later
package dev.iwinter.panel;

/** ZIP metadata checks for the same downloader classes that go into the APK. */
public final class FirmwareArchiveTest {
    private static void check(boolean ok) {
        if (!ok) throw new AssertionError();
    }

    private static FirmwareDownload.Member entry(String name, int method, long packed, long unpacked) {
        FirmwareDownload.Member m = new FirmwareDownload.Member();
        m.name = name;
        m.method = method;
        m.compressedSize = packed;
        m.size = unpacked;
        return m;
    }

    public static void main(String[] args) {
        Device d = Device.PHONE16;
        // Real entries from the central directory of iPhone14,7_16.6.1_20G81.
        check(entry("Firmware/all_flash/DeviceTree.d27ap.im4p", 8, 49789, 49769).matches(d, 0));
        check(entry("096-57613-084.dmg", 8, 2391009, 10485760).matches(d, 1));
        FirmwareDownload.Member os = entry("096-57564-083.dmg", 8, 1124023445L, 2902458368L);
        check(os.matches(d, 2));
        check(!os.matches(Device.PHONE, 2));
        long reserve = 256L << 20;
        check(os.spaceNeeded(0) == 1124023445L + 2902458368L + reserve);
        check(os.spaceNeeded(os.compressedSize) == 2902458368L + reserve);
        for (long size : new long[]{-1L, 0L, 2902458367L, 2902458369L, Long.MAX_VALUE}) {
            check(!entry(os.name, 8, os.compressedSize, size).matches(d, 2));
        }
        check(!entry(os.name, 0, os.compressedSize, os.size).matches(d, 2));
        check(!entry(os.name, 8, os.compressedSize - 1, os.size).matches(d, 2));
        check(!entry("different.dmg", 8, os.compressedSize, os.size).matches(d, 2));
        FirmwareDownload.Member system = entry("096-57494-082.dmg", 0, 5228526978L, 5228526978L);
        check(system.matches(d, 3));
        check(system.spaceNeeded(1228526978L) == 4000000000L + reserve);
        check(!entry(system.name, 8, system.size, system.size).matches(d, 3));
        check(entry("141-12233-179.dmg", 8, 32865328, 54525952).matches(Device.MAC, 1));
        check(entry("141-10327-223.dmg.aea", 0, 8388608000L, 8388608000L).matches(Device.PHONE, 2));
        check(entry("141-08453-168.dmg.aea", 0, 5033164800L, 5033164800L).matches(Device.WATCH, 1));
        check(entry("141-10472-224.dmg.aea", 0, 8053063680L, 8053063680L).matches(Device.PAD, 2));
        System.out.println("FirmwareArchiveTest passed");
    }
}
