// SPDX-License-Identifier: GPL-3.0-or-later

package dev.iwinter.panel;

public class BootStatsTest {
    private static void expect(BootStats b, long at, BootStats.Waiting expected) {
        if (b.help(at) != expected)
            throw new AssertionError("at " + at + " expected " + expected + " got " + b.help(at));
    }

    private static void slowBoot() {
        BootStats phone = new BootStats(100, 70);
        expect(phone, 999999, null);  // other devices and custom programs never opt in
        phone.watchPhone(false);
        expect(phone, 60099, null);
        expect(phone, 60100, BootStats.Waiting.PREPARATION);
        phone.launched = 61000;
        expect(phone, 62000, BootStats.Waiting.PANEL);
        phone.connection(63000);
        phone.sample(64000, 70, 60);  // frames of an earlier guest do not count
        expect(phone, 64000, BootStats.Waiting.FRAME);
        phone.sample(65000, 71, 60);
        expect(phone, 65000, BootStats.Waiting.HOME);
        phone.home(66000);
        phone.sample(300000, 71, 60);  // a static Home Screen
        expect(phone, 300000, null);

        BootStats first = new BootStats(100, 0);
        first.watchPhone(true);
        first.launched = 1000;
        first.resume(179000, 99);
        expect(first, 180099, null);
        expect(first, 180100, BootStats.Waiting.PANEL);
        if (!first.beginRestart(180100) || first.beginRestart(180100)) throw new AssertionError();
        expect(first, 180101, null);
        BootStats replacement = new BootStats(181000, 0);
        replacement.watchPhone(false);
        expect(replacement, 241000, BootStats.Waiting.PREPARATION);
        if (replacement.beginRestart(241000)) throw new AssertionError("cannot stop preparation");
        expect(first, 241000, null);
        first.endRestart();
        expect(first, 241001, BootStats.Waiting.PANEL);
        first.dismissHelp();
        expect(first, 500000, null);

        BootStats next = new BootStats(500000, 0);
        next.watchPhone(false);
        expect(next, 560000, BootStats.Waiting.PREPARATION);
        next.failed = true;
        expect(next, 560001, null);
    }

    private static void firstPicture() {
        BootStats b = new BootStats(1000, 100);
        b.watchFrames();
        expect(b, 30999, null);
        expect(b, 31000, BootStats.Waiting.PREPARATION);
        if (b.beginRestart(32000)) throw new AssertionError("restart during preparation");
        b.launched = 33000;
        expect(b, 34000, BootStats.Waiting.PANEL);
        b.connection(35000);
        b.sample(36000, 100, 60);
        expect(b, 200000, BootStats.Waiting.FRAME);
        if (BootStats.hasPicture(false, 100, b.nativeBaseline)) throw new AssertionError("previous guest");
        b.disconnect();
        expect(b, 210000, BootStats.Waiting.PANEL);
        b.resume(220000, 101);
        b.connection(220100);
        if (!BootStats.hasPicture(false, 101, b.nativeBaseline)) throw new AssertionError("native frame on resume");
        b.picture(220200);
        expect(b, 220300, null);
        if (b.ready >= 0 || b.beginRestart(220400)) throw new AssertionError("a frame is not a Home signal");
        BootStats cpu = new BootStats(240000, 101);
        cpu.watchFrames();
        cpu.launched = 241000;
        cpu.connection(242000);
        if (!BootStats.hasPicture(true, 101, cpu.nativeBaseline)) throw new AssertionError("CPU bitmap");
        cpu.sample(243000, 102, 120);
        expect(cpu, 500000, null);
        if (cpu.first != 243000 || cpu.ready >= 0) throw new AssertionError("CPU frame");
    }

    private static void foldIdle() {
        // SM-F976B on 0.10.15. Four GPU presents can all be launch frames.
        BootStats b = new BootStats(0, 0);
        b.watchFrames();
        b.gpu = b.wide16 = true;
        b.launched = 100;
        b.connection(2447);
        b.sample(5011, 1, 120);
        b.sample(12018, 4, 120);
        expect(b, 72017, null);
        expect(b, 72018, BootStats.Waiting.FOLD_IDLE);
        if (!b.beginRestart(73000)) throw new AssertionError("no one-boot comparison");
        expect(b, 74000, null);
        b.endRestart();
        b.resume(90000, 4);
        expect(b, 149999, null);
        expect(b, 150000, BootStats.Waiting.FOLD_IDLE);
        b.standardRetry = true;
        expect(b, 150001, null);
        b.standardRetry = false;
        b.wide16 = false;
        expect(b, 150002, null);
        b.wide16 = true;
        b.sample(151000, 5, 120);
        expect(b, 151001, null);
        b.home(152000);
        expect(b, 270000, null);
        if (b.beginRestart(270010)) throw new AssertionError("Home must cancel recovery");
    }

    private static BootStats afterLogo() {
        // SM-F976B on 0.10.16, including an old native frame baseline.
        BootStats b = new BootStats(0, 100);
        b.watchFrames();
        b.gpu = b.wide16 = true;
        b.launched = 100;
        b.connection(1591);
        b.sample(3462, 101, 120);
        b.sample(11468, 106, 120);
        b.signal16(12401, 7, 106, 0);
        b.sample(16004, 106, 120);
        return b;
    }

    private static void foldAfterSignal() {
        BootStats b = afterLogo();
        BootStats.Waiting still = BootStats.Waiting.FOLD_STILL;
        if (b.framesAtSignal != 6 || b.last != 11468 || b.ready != 12401)
            throw new AssertionError("startup observation drift");
        expect(b, 32400, null);
        expect(b, 32401, still);
        if (!b.matchesSignal(still, 7, 106) || b.matchesSignal(still, 8, 106)
                || b.matchesSignal(still, 7, 107) || b.matchesSignal(still, 0, 106)
                || b.matchesSignal(BootStats.Waiting.FOLD_IDLE, 7, 106)
                || b.matchesSignal(null, 7, 106)) throw new AssertionError("stale confirmation");
        if (!b.beginRestart(33000) || b.beginRestart(33000)) throw new AssertionError("duplicate retry");
        b.sample(33100, 107, 120);
        if (b.waiting(33101) != null) throw new AssertionError("late frame should cancel restart");
        b.endRestart();
        expect(b, 100000, null);
        if (!b.canTryStandard()) throw new AssertionError("manual comparison after extra frames");
        b.failed = true;
        if (b.canTryStandard()) throw new AssertionError("manual comparison on a dead session");
        b = afterLogo();
        b.disconnect();
        expect(b, 60000, null);
        b.connection(62000);
        b.resume(62000, 106);
        expect(b, 81999, null);
        expect(b, 82000, still);
        b.signal16(83000, 8, 106, 0); // respring
        expect(b, 110000, null);
        b = afterLogo();
        b.resume(40000, 110);
        expect(b, 80000, null);
        b = afterLogo();
        b.standardRetry = true;
        if (b.canTryStandard()) throw new AssertionError("nested comparison");
        expect(b, 60000, null);
        b = afterLogo();
        b.appsGpu = true;
        if (b.canTryStandard()) throw new AssertionError("mixed comparison");
        expect(b, 60000, null);
        b = afterLogo();
        b.wide16 = false;
        if (b.canTryStandard()) throw new AssertionError("already standard");
        expect(b, 60000, null);
        b = afterLogo();
        b.dismissHelp();
        expect(b, 60000, null);

        BootStats race = new BootStats(0, 10);
        race.watchFrames();
        race.gpu = race.wide16 = true;
        race.launched = 100;
        race.connection(1200);
        race.sample(5000, 12, 120);
        race.signal16(5500, 4, 15, 1);  // between samples
        race.sample(6000, 16, 120);
        if (race.observedFrames != 6 || race.framesAtSignal != 6 || race.last != 5500)
            throw new AssertionError("pre-signal delivery counted after startup");
        expect(race, 35000, still);
        race.sample(36000, 17, 120);
        expect(race, 99000, null);
    }

    private static void mixedFrameOffer() {
        BootStats b = new BootStats(1000, 77);
        b.watchFrames();
        b.gpu = b.appsGpu = true;
        b.launched = 1150;
        b.connection(3924);
        b.sample(5002, 78, 120);
        expect(b, 50001, null);
        expect(b, 50002, BootStats.Waiting.MIXED_FIRST_ONLY);
        if (!b.beginRestart(50003)) throw new AssertionError("missing mixed mode action");
        expect(b, 50004, null);
        b.endRestart();
        b.disconnect();
        expect(b, 51000, BootStats.Waiting.PANEL);
        b.resume(60000, 100);
        b.connection(60001);
        expect(b, 104999, null);
        expect(b, 105000, BootStats.Waiting.MIXED_FIRST_ONLY);
        b.appsGpu = false;
        expect(b, 105010, null);
        b.appsGpu = true;
        b.sample(105020, 101, 120);
        if (b.observedFrames != 2 || b.beginRestart(105030))
            throw new AssertionError("stale GPU action after second frame");
        expect(b, 300000, null);
    }

    private static void metalDiagnostics() {
        String abort = "ikernel: abort_with_payload (pid 32 /usr/libexec/backboardd) namespace 13 code 0x4: "
                + "Metal failed to build render pipeline\n  frame  0 0x100\n";
        String next = abort.replace("pid 32", "pid 97");
        String loop = "\n--- ikernel.log ---\n" + abort + "ikernel: panel link on /test\n" + next;
        BootStats b = new BootStats(100, 0);
        b.watchFrames();
        b.launched = 200;
        b.inspectMetal(loop, 300);
        if (b.metalFailed()) throw new AssertionError("CPU boot");
        b.gpu = true;
        b.connection(400);
        for (String other : new String[]{"", abort, next.replace("backboardd", "mediaserverd"),
                next.replace("Metal failed", "Something else failed"),
                "gpu-host: pipeline refused: client 16043 backboardd, render pipeline inplace_copy_lph: status 1\n"}) {
            b.inspectMetal(abort + other, 1000);
            if (b.metalFailed() || !b.checkMetal()) throw new AssertionError("false positive");
            expect(b, 1000, null);
        }
        b.disconnect();
        b.inspectMetal(loop, 2000);
        if (!b.metalFailed() || b.checkMetal()) throw new AssertionError("missed repeated abort");
        expect(b, 2000, BootStats.Waiting.PANEL);
        b.connection(2200);
        expect(b, 2200, BootStats.Waiting.FRAME);
        b.picture(2400);
        if (b.metalFailed() || b.checkMetal()) throw new AssertionError("stale warning");
        expect(b, 40000, null);

        BootStats other = new BootStats(0, 0);
        other.launched = 1;
        other.gpu = true;
        other.watchPhone(false);
        other.inspectMetal(loop, 2000);
        if (other.metalFailed()) throw new AssertionError("unrelated guest");
        other.watchFrames();
        other.dismissHelp();
        other.inspectMetal(loop, 2100);
        expect(other, 40000, null);
    }

    private static void panelHandoff() {
        BootStats b = new BootStats(0, 10);
        b.watchFrames();
        b.launched = 100;
        b.gpu = true;
        b.connection(2473);
        b.sample(3843, 14, 120);
        b.disconnect();
        if (b.requestPanel(14, false, true)) throw new AssertionError("stopped link");
        b.resume(12000, 14);
        b.connection(12010);
        if (b.requestPanel(10, false, true) || b.requestPanel(14, true, true)
                || b.requestPanel(14, false, false) || !b.requestPanel(14, false, true))
            throw new AssertionError("incorrect handoff decision");
        b.panelFrame(false);
        if (b.panelRefreshes != 1 || b.panelIgnored != 1 || b.observedFrames != 4 || b.last != 3843)
            throw new AssertionError("request or ignored bitmap counted as a frame");
        b.panelFrame(true);
        b.sample(12500, 15, 120);
        if (b.panelCopies != 1 || b.observedFrames != 5 || b.last != 12500)
            throw new AssertionError("missing fallback");
        b.gpu = false;
        if (b.requestPanel(14, false, true)) throw new AssertionError("CPU only");
        b.gpu = true;
        b.failed = true;
        if (b.requestPanel(14, false, true)) throw new AssertionError("boot ended");
    }

    private static void gpuReattach() {
        BootStats b = new BootStats(0, 10);
        b.watchFrames();
        b.gpu = true;
        b.launched = 100;
        b.connection(2453);
        if (b.requestGpuRestore(10, 10, true)) throw new AssertionError("cold start");
        b.sample(5003, 14, 120);
        b.disconnect();
        if (b.requestGpuRestore(14, 14, true)) throw new AssertionError("no panel");
        b.resume(20300, 14);
        b.connection(20366);
        b.signal16(20366, 1, 14, 0);
        b.panelFrame(true);
        b.sample(21339, 15, 120);
        if (b.requestPanel(14, true, true) || !b.requestGpuRestore(14, 14, true)
                || b.requestGpuRestore(14, 15, true) || b.requestGpuRestore(14, 14, false))
            throw new AssertionError("wrong GPU reattach");
        b.appsGpu = true;
        if (b.requestGpuRestore(14, 14, true)) throw new AssertionError("apps only");
        b.appsGpu = false;
        b.gpu = false;
        if (b.requestGpuRestore(14, 14, true)) throw new AssertionError("CPU only");
        b.gpu = true;
        b.failed = true;
        if (b.requestGpuRestore(14, 14, true) || b.gpuRestores != 1 || b.panelRefreshes != 0
                || b.observedFrames != 5 || b.last != 21339)
            throw new AssertionError("restore request changed delivery counters");
    }

    public static void main(String[] args) {
        panelHandoff();
        gpuReattach();
        slowBoot();
        firstPicture();
        mixedFrameOffer();
        foldIdle();
        foldAfterSignal();
        metalDiagnostics();
        java.util.List<String> filtered = BootStats.withoutPhonePackageFlags(java.util.Arrays.asList(
                "--sileo", "--guest-env", "VALUE=--tweaks", "--tweaks", "--gpu", "@host",
                "/bin/example", "--sileo"));
        if (!filtered.equals(java.util.Arrays.asList("--guest-env", "VALUE=--tweaks",
                "--gpu", "@host", "/bin/example", "--sileo")))
            throw new AssertionError("phone-only flags must not leak to iPad or consume option values");
        for (String flag : new String[]{"--avc-decoder", "--hevc-decoder", "--pacga-trap"}) {
            filtered = BootStats.withoutPhonePackageFlags(java.util.Arrays.asList(
                    flag, "--sileo", "--tweaks", "--gpu", "@host"));
            if (!filtered.equals(java.util.Arrays.asList(flag, "--gpu", "@host")))
                throw new AssertionError("package flags after " + flag + " must be removed");
        }
        if (!BootStats.requestsGpu(java.util.Arrays.asList("ikernel", "--root", "dir", "--gpu", "@host")))
            throw new AssertionError("GPU host");
        if (!BootStats.requestsGpu(java.util.Arrays.asList("ikernel", "--sileo", "--gpu", "@host")))
            throw new AssertionError("GPU after package flag");
        if (!BootStats.requestsGpu(java.util.Arrays.asList("ikernel", "--sileo", "--tweaks", "--gpu", "@host")))
            throw new AssertionError("GPU after tweak flag");
        for (String flag : new String[]{"--no-qos-nice", "--pacga-trap", "--avc-decoder", "--hevc-decoder"}) {
            if (BootStats.optionWidth(flag) != 1) throw new AssertionError("expected width 1 for " + flag);
            if (!BootStats.requestsGpu(java.util.Arrays.asList("ikernel", flag, "--gpu", "@host")))
                throw new AssertionError("GPU host after " + flag);
            if (!BootStats.requestsGpu(java.util.Arrays.asList("ikernel", "--only", flag, "--gpu", "@host")))
                throw new AssertionError("GPU host after value " + flag);
            for (String[] command : new String[][]{
                    {"ikernel", flag, "--only", "--gpu", "--refresh", "60"},
                    {"ikernel", "--only", flag, "/bin/example", "--gpu", "socket"},
                    {"ikernel", flag, "/bin/example", "--gpu", "socket"},
                    {"ikernel", "--gpu", "@host", flag, "--gpu", ""}
            }) {
                if (BootStats.requestsGpu(java.util.Arrays.asList(command)))
                    throw new AssertionError("CPU mode with " + flag);
            }
        }
        for (String opt : new String[]{"--gpu", "--serial", "--only", null}) {
            if (BootStats.optionWidth(opt) != 2) throw new AssertionError("expected width 2 for " + opt);
        }
        for (String[] command : new String[][]{
                {"ikernel", "--root", "dir", "/bin/example", "--gpu", "socket"},
                {"ikernel", "--only", "--gpu", "--refresh", "60"},
                {"ikernel", "--gpu-not", "camera", "--gpu-record", "file"},
                {"ikernel", "--gpu"},
                {"ikernel", "--gpu", ""}
        }) {
            if (BootStats.requestsGpu(java.util.Arrays.asList(command))) throw new AssertionError("CPU mode");
        }
        BootStats b = new BootStats(100, 500);
        if (b.ended()) throw new AssertionError();
        BootStats failure = new BootStats(100, 0);
        failure.failed = true;
        if (!failure.ended() || b.ended()) throw new AssertionError();
        b.sample(1100, 500, 60);
        if (b.first != -1 || b.fps != 0) throw new AssertionError();
        b.connection(1200);
        b.home(1400);
        b.sample(2100, 560, 120);
        if (b.first != 2100 || b.fps != 60 || b.displayHz != 120) throw new AssertionError();
        b.sample(3100, 560, 120);
        b.home(3200);
        b.connection(3300);
        if (b.last != 2100 || b.fps != 0 || b.ready != 1400 || b.connected != 1200)
            throw new AssertionError();
        b.resume(9000, 20);
        b.sample(9100, 20, 60);
        if (b.sampled != -1 || b.fps != -1 || b.displayHz != 0 || b.last != 2100)
            throw new AssertionError("stale sample after resume");
        b.sample(11100, 60, 60);
        if (b.fps != 20 || b.displayHz != 60 || b.first != 2100) throw new AssertionError();
        System.out.println("BootStats OK");
    }
}
