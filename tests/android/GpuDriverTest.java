// SPDX-License-Identifier: GPL-3.0-or-later

package dev.iwinter.panel;

import java.io.File;
import java.nio.file.Files;
import java.util.Arrays;
import java.util.List;

public class GpuDriverTest {
    private static void checkAttempt(Gpu.Attempt a, Gpu.Driver driver, boolean small, boolean adapt, Gpu.Probe mode) {
        if (a.driver != driver || a.small != small || a.adapt != adapt || a.probe != mode)
            throw new AssertionError(a.name() + " / small=" + a.small + " / " + a.probe);
    }

    private static void checkCompositor() {
        List<String> base = Arrays.asList("ikernel", "--gpu", "@host", "--gpu-not", "cameracaptured");
        String flag = "CA_DISABLE_INPLACE_SHADERS=1";
        for (Gpu.Mode16 mode : Gpu.Mode16.values()) {
            for (Device device : Device.values()) {
                List<String> trial = new java.util.ArrayList<>(base);
                trial.addAll(Arrays.asList("--refresh", "120"));
                Gpu.configureCompositor(device, trial, base.size());
                List<String> expected = new java.util.ArrayList<>(trial);
                boolean enabled = device == Device.PHONE16 && mode == Gpu.Mode16.REDRAW;
                if (enabled) expected.addAll(base.size(), Arrays.asList(
                        "--system-env", "CA_DISABLE_DIRTY_REGIONS=1",
                        "--system-env", "CA_DISABLE_ASYNCHRONOUS=1",
                        "--system-env", "CA_DISABLE_TILE_SHADERS=1"));
                if (Gpu.configureRedraw(device, mode, trial, base.size()) != enabled
                        || !expected.equals(trial) || !BootStats.requestsGpu(trial)
                        || BootStats.cpuCompositor(trial))
                    throw new AssertionError("incorrect redraw setup " + device + mode + trial);
            }
        }
        for (String[] extra : new String[][] {
                {"--gpu", ""}, {"--gpu-not", "backboardd"}, {"--gpu-only", "OtherApp"},
                {"--system-env", "CA_DISABLE_TILE_SHADERS=0"},
                {"--no-qos-nice", "--guest-env", "CA_DISABLE_DIRTY_REGIONS=0"}
        }) {
            List<String> trial = new java.util.ArrayList<>(base);
            trial.addAll(Arrays.asList(extra));
            List<String> copy = new java.util.ArrayList<>(trial);
            if (Gpu.configureRedraw(Device.PHONE16, Gpu.Mode16.REDRAW, trial, base.size())
                    || !trial.equals(copy)) throw new AssertionError("overrode custom GPU setup");
        }
        for (int used : new int[]{13, 14, 16}) {
            List<String> trial = new java.util.ArrayList<>(base);
            for (int i = 0; i < used; i++) trial.addAll(Arrays.asList("--system-env", "X" + i + "=1"));
            int before = trial.size();
            if (Gpu.configureRedraw(Device.PHONE16, Gpu.Mode16.REDRAW, trial, base.size()) != (used == 13)
                    || trial.size() != before + (used == 13 ? 6 : 0))
                throw new AssertionError("partial group or guest environment overflow");
        }
        for (Device device : Device.values()) {
            List<String> cmd = new java.util.ArrayList<>(base);
            cmd.addAll(Arrays.asList("--refresh", "120"));
            boolean configured = Gpu.configureCompositor(device, cmd, base.size());
            if (configured != (device == Device.PHONE16) || !BootStats.requestsGpu(cmd))
                throw new AssertionError("renderer changed for " + device);
            List<String> expected = new java.util.ArrayList<>(base);
            if (device == Device.PHONE16) expected.addAll(Arrays.asList("--system-env", flag));
            expected.addAll(Arrays.asList("--refresh", "120"));
            if (!cmd.equals(expected)) throw new AssertionError("unexpected CA parameters " + cmd);
        }
        for (String[] extra : new String[][] {
                {"--gpu", ""}, {"--gpu-not", "backboardd"},
                {"--system-env", "CA_DISABLE_INPLACE_SHADERS=0"},
                {"--no-qos-nice", "--guest-env", "CA_DISABLE_INPLACE_SHADERS=0"}
        }) {
            List<String> cmd = new java.util.ArrayList<>(base);
            cmd.addAll(Arrays.asList(extra));
            if (Gpu.configureCompositor(Device.PHONE16, cmd, base.size()) || cmd.contains(flag))
                throw new AssertionError("overrode explicit developer configuration " + cmd);
        }
        if (BootStats.cpuCompositor(Arrays.asList("ikernel", "--gpu-not", "cameracaptured",
                "/sbin/launchd", "--gpu-not", "backboardd"))
                || !BootStats.cpuCompositor(Arrays.asList("ikernel", "--gpu", "@test", "--gpu-not",
                        "cameracaptured", "--gpu-not", "backboardd", "--system-env", "X=1")))
            throw new AssertionError("incorrect compositor command parsing");
        List<String> cmd = new java.util.ArrayList<>(Arrays.asList("ikernel", "--system-env",
                "CA_DISABLE_ASYNCHRONOUS=1"));
        if (Gpu.configureCompositor(Device.PHONE16, cmd, cmd.size()) || cmd.size() != 3)
            throw new AssertionError("CPU rendering changed");
        cmd.addAll(Arrays.asList("--gpu", "@test"));
        if (!Gpu.configureCompositor(Device.PHONE16, cmd, 3) || !cmd.get(4).equals(flag))
            throw new AssertionError("GPU enabled from ikernel.args");
    }

    // Exercise the same bounded tail read as the startup watcher. The probe
    // and gpu-host logs can contain refusals without a single guest crash.
    private static void checkBootLog(File home) throws Exception {
        File log = new File(home, "ikernel.log");
        try {
            StringBuilder output = new StringBuilder("preparation\n".repeat(2000));
            for (int pid : new int[]{32, 97, 102, 107, 116, 120}) {
                output.append("ikernel: panel link on /test/panel.sock\n")
                        .append("ikernel: abort_with_payload (pid ").append(pid)
                        .append(" /usr/libexec/backboardd) namespace 13 code 0x4: ")
                        .append("Metal failed to build render pipeline\n")
                        .append("  frame  0 0x100\n".repeat(10));
            }
            output.append("  kq 52 wl 0x50088b780 servicing 1 servicer 0x4a03\n".repeat(900))
                    .append("    knote ident 0x9103 filter -8 flags 0x385\n".repeat(850))
                    .append("ikernel: guest breakpoint (brk) (identityservicesd pid 93)\n");
            Files.writeString(log.toPath(), output);
            StringBuilder tail = new StringBuilder();
            LogShare.appendExcerpt(tail, log, 16384, true);
            if (tail.indexOf("knote") >= 0 || tail.indexOf("  kq") >= 0 || tail.indexOf("identityservicesd") < 0)
                throw new AssertionError("queue noise hid the useful tail");
            BootStats stats = new BootStats(0, 0);
            stats.watchFrames();
            stats.launched = 100;
            stats.gpu = true;
            stats.inspectMetal(tail, 15000);
            if (!stats.metalFailed() || stats.help(15000) == null)
                throw new AssertionError("no diagnostic for a 20G81 backboardd crash loop");
        } finally {
            Files.deleteIfExists(log.toPath());
        }
    }

    private static void checkBootExcerpt(File home) throws Exception {
        File host = new File(home, "gpu-host.log"), probe = new File(home, "gpu-probe.log");
        File job = new File(home, "fwprep-job.log"), kernel = new File(home, "ikernel.log");
        File registry = new File(home, "fwprep-registry.log");
        File marker = new File(home, "root/private/var/mobile/Library/Caches/iwinter-home-visible");
        File startup = new File(marker.getParentFile(), "iwinter-home-ready");
        try {
            Files.writeString(host.toPath(), "pipeline refused\n");
            Files.writeString(probe.toPath(), "old probe\n");
            Files.writeString(job.toPath(), "20G81 Portrait prewarm overlay verified\n");
            Files.writeString(registry.toPath(), "20G81 virtual backlight calibration verified\n");
            Files.writeString(kernel.toPath(), "ikernel: panel link on /test\n" + "  kev B kq 168\n".repeat(160)
                    + "ikernel: guest breakpoint (brk) (/usr/sbin/mediaserverd pid 150)\n"
                    + "  libsystem_c.dylib's message: computeFunction must not be nil.");
            BootStats b = new BootStats(1000, 0);
            b.watchFrames();
            b.launched = 1100;
            b.connection(1300);
            StringBuilder cpu = new StringBuilder();
            LogShare.appendPhone16(cpu, home, b);
            if (cpu.indexOf("home_signal=none") < 0 || cpu.indexOf("finished=false") < 0
                    || cpu.indexOf("home_visible_event=false") < 0)
                throw new AssertionError("a connected panel is not Home");
            String text = cpu.toString();
            if (text.contains("pipeline refused") || text.contains("old probe") || text.contains("kev B")
                    || !text.contains("panel=300ms first_frame=none") || !text.contains("ikernel: panel link")
                    || !text.contains("mediaserverd") || !text.contains("computeFunction must not be nil.")
                    || !text.contains("Portrait prewarm overlay verified")
                    || !text.contains("virtual backlight calibration verified"))
                throw new AssertionError("incorrect CPU boot excerpt " + text);
            b.gpu = b.appsGpu = true;
            StringBuilder apps = new StringBuilder();
            LogShare.appendPhone16(apps, home, b);
            if (apps.indexOf("GPU (apps only, backboardd=CPU)") < 0 || apps.indexOf("pipeline refused") < 0
                    || apps.indexOf("CA_DISABLE_INPLACE_SHADERS") >= 0 || b.checkMetal())
                throw new AssertionError("incorrect mixed boot excerpt " + apps);
            Files.writeString(kernel.toPath(), "private startup data\n"
                    + "20G81 display: SpringBoard mapped pid=57\n"
                    + "20G81 display: swap=1 layers=1 primary=7\n"
                    + "20G81 display: scanout surface=7 1440x1600\n"
                    + "20G81 display: backboardd opened accelerator type=0x52474658\n"
                    + "20G81 display: present=1 swap=1 surface=7 route=panel-link\n"
                    + "20G81 display: present=2 swap=2 surface=8 route=gpu-host\n"
                    + "ikernel: guest fault (/usr/libexec/backboardd pid 32): signal 11\n"
                    + "ikernel: jetsam: pid 100 (Widget) shed at memory level 16\n".repeat(3000));
            StringBuilder busy = new StringBuilder();
            LogShare.appendPhone16(busy, home, b);
            if (busy.indexOf("swap=1 layers=1 primary=7") < 0 || busy.indexOf("1440x1600") < 0
                    || busy.indexOf("SpringBoard mapped pid=57") < 0
                    || busy.indexOf("backboardd opened accelerator") < 0
                    || busy.indexOf("surface=8 route=gpu-host") < 0
                    || busy.indexOf("backboardd pid 32") < 0 || busy.indexOf("private startup") >= 0
                    || busy.indexOf("first_frame=none") < 0 || busy.indexOf("jetsam") < 0)
                throw new AssertionError("startup milestones lost");
            b.appsGpu = false;
            b.redraw16 = true;
            b.avoidInPlace = true;
            b.picture(1750);
            b.sample(1800, 3, 120);
            Files.createDirectories(marker.getParentFile().toPath());
            Files.createFile(startup.toPath());
            b.panelFrame(false);
            StringBuilder away = new StringBuilder();
            LogShare.appendPhone16(away, home, b);
            if (away.indexOf("home_signal=marker_only frames_after_home=unknown") < 0
                    || away.indexOf("finished=true") < 0 || away.indexOf("home_visible_event=false") < 0
                    || away.indexOf("bitmap_copies=0 ignored_behind_gpu=1") < 0 || b.ready >= 0)
                throw new AssertionError("incorrect background startup report " + away);
            b.signal16(1900, 1, 3, 0);
            b.resume(2200, 25);
            b.sample(2300, 26, 120);
            b.sample(2400, 26, 120);
            Files.createFile(marker.toPath());
            StringBuilder gpu = new StringBuilder();
            LogShare.appendPhone16(gpu, home, b);
            if (gpu.indexOf("first_frame=750ms") < 0 || gpu.indexOf("CA_DISABLE_INPLACE_SHADERS=1") < 0
                    || gpu.indexOf("observed_frames=4 last_frame=1300ms") < 0
                    || gpu.indexOf("frames_after_home=1") < 0
                    || gpu.indexOf("home_visible_event=true") < 0
                    || gpu.indexOf("full_redraw=requested") < 0
                    || gpu.indexOf("pipeline refused") < 0 || gpu.indexOf("old probe") >= 0)
                throw new AssertionError("incorrect GPU boot excerpt " + gpu);
            StringBuilder saved = new StringBuilder();
            LogShare.appendPhone16(saved, home, null);
            if (saved.indexOf("unknown") < 0 || saved.indexOf("old probe") < 0)
                throw new AssertionError("missing saved log context");
            // Exercise the common excerpt's byte and line boundaries too.
            Files.writeString(kernel.toPath(), "old\nabc\n中文");
            StringBuilder limited = new StringBuilder();
            LogShare.appendExcerpt(limited, kernel, 7);
            if (!limited.toString().equals("\n--- ikernel.log ---\n中文")) throw new AssertionError(limited);
            for (String end : new String[]{"", "\n"}) {
                Files.writeString(kernel.toPath(), "old\n" + "line\n".repeat(99) + "last" + end);
                limited.setLength(0);
                LogShare.appendExcerpt(limited, kernel, 4096);
                if (!limited.toString().equals("\n--- ikernel.log ---\n" + "line\n".repeat(99) + "last" + end))
                    throw new AssertionError("100 line limit");
            }
        } finally {
            for (File f : new File[]{host, probe, job, registry, kernel, startup}) Files.deleteIfExists(f.toPath());
            for (File f = marker; !f.equals(home); f = f.getParentFile()) {
                if (f.isDirectory() && f.list().length != 0) break;
                Files.deleteIfExists(f.toPath());
            }
        }
    }

    private static void checkAttempts() {
        PhoneDisplay wide = new PhoneDisplay(390, 3, false, 2256, 2504, true, true);
        PhoneDisplay light = wide.forCompositor(true, false);
        PhoneDisplay normal = new PhoneDisplay(390, 3);
        if (!"2160x2400@3".equals(wide.spec()) || !"1440x1600@2".equals(light.spec())
                || wide.forCompositor(false, false) != wide || wide.forCompositor(true, true) != wide
                || normal.forCompositor(true, false) != normal)
            throw new AssertionError("incorrect backing scale");
        List<String> forced = Arrays.asList("--phone-display", wide.spec());
        if (!light.effective(forced).spec().equals(wide.spec())) throw new AssertionError("lost override");
        for (Device device : new Device[]{Device.PHONE16, Device.PHONE, Device.PAD}) {
            List<String> options = new java.util.ArrayList<>(Arrays.asList("ikernel", "--gpu", "@host"));
            Gpu.rendererOptions(device, true, options);
            if (!BootStats.cpuCompositor(options) || !BootStats.requestsGpu(options)
                    || options.contains("--gpu-only") || options.contains("SpringBoard")
                    || options.contains("mediaserverd") != (device == Device.PHONE16)
                    || options.contains("AegirPoster") != (device == Device.PHONE16))
                throw new AssertionError("incorrect apps mode " + options);
            options = new java.util.ArrayList<>(Arrays.asList("ikernel", "--gpu", "@host"));
            Gpu.rendererOptions(device, false, options);
            if (BootStats.cpuCompositor(options) || !BootStats.requestsGpu(options)
                    || options.contains("--gpu-only") || options.contains("SpringBoard")
                    || options.contains("mediaserverd") != (device == Device.PHONE16)
                    || options.contains("AegirPoster") != (device == Device.PHONE16))
                throw new AssertionError("incorrect GPU mode " + options);
        }
        List<Gpu.Driver> system = Arrays.asList(Gpu.Driver.SYSTEM);
        List<Gpu.Driver> bundled = Arrays.asList(Gpu.Driver.TURNIP, Gpu.Driver.SYSTEM, Gpu.Driver.PANVK);
        if (!Gpu.bundleFor(Device.PHONE16).equals("assets/gpu-ios16/reims-graphics.bundle/")
                || !Gpu.bundleFor(Device.PHONE).equals("assets/gpu/reims-graphics.bundle/")
                || !Gpu.bundleFor(Device.PAD).equals(Gpu.bundleFor(Device.PHONE))
                || !Gpu.bundleFor(Device.WATCH).startsWith("assets/gpu-watch/")
                || !Gpu.bundleFor(Device.MAC).startsWith("assets/gpu-mac/"))
            throw new AssertionError("incorrect Metal driver for guest version");
        for (boolean cpu : new boolean[]{true, false}) {
            List<Gpu.Attempt> legacy = Gpu.attempts(Device.PHONE16, bundled, true, false, cpu);
            if (legacy.isEmpty()) throw new AssertionError("missing iOS 16 GPU attempts");
            for (Gpu.Attempt a : legacy)
                if (a.probe != Gpu.Probe.YES && a.probe != Gpu.Probe.EXPERIMENTAL)
                    throw new AssertionError("partial renderer for iOS 16");
            List<Gpu.Attempt> mixed = Gpu.attempts(Device.PHONE16, bundled, true, true, cpu);
            if (mixed.size() < bundled.size()) throw new AssertionError("missing apps-only attempts");
            for (Gpu.Attempt a : mixed)
                if (a.probe != Gpu.Probe.APPS) throw new AssertionError("mixed boot promoted to full GPU");
        }
        // All normal drivers, in the requested order, before any small-floor attempt.
        List<Gpu.Attempt> phone = Gpu.attempts(Device.PHONE, bundled, true, false);
        checkAttempt(phone.get(0), Gpu.Driver.TURNIP, false, false, Gpu.Probe.YES);
        checkAttempt(phone.get(1), Gpu.Driver.SYSTEM, false, false, Gpu.Probe.YES);
        checkAttempt(phone.get(2), Gpu.Driver.PANVK, false, false, Gpu.Probe.EXPERIMENTAL);
        checkAttempt(phone.get(3), Gpu.Driver.SYSTEM, true, true, Gpu.Probe.APPS);
        checkAttempt(phone.get(4), Gpu.Driver.TURNIP, true, false, Gpu.Probe.SERVICES);
        checkAttempt(phone.get(5), Gpu.Driver.SYSTEM, true, false, Gpu.Probe.SERVICES);
        checkAttempt(phone.get(6), Gpu.Driver.PANVK, true, false, Gpu.Probe.EXPERIMENTAL);
        // A package without the shim retains the wallpaper and camera path.
        List<Gpu.Attempt> bare = Gpu.attempts(Device.PHONE, system, false, false);
        if (bare.size() != 2) throw new AssertionError("unexpected attempt without shim");
        checkAttempt(bare.get(1), Gpu.Driver.SYSTEM, true, false, Gpu.Probe.SERVICES);
        checkAttempt(Gpu.attempts(Device.PHONE, system, true, true).get(0),
                Gpu.Driver.SYSTEM, false, false, Gpu.Probe.APPS);
        // Drawing on the CPU is a developer's: no attempt that leaves iOS to it otherwise.
        List<Gpu.Attempt> gpuOnly = Gpu.attempts(Device.PHONE, bundled, true, false, false);
        if (gpuOnly.size() != 5) throw new AssertionError("attempts without CPU drawing");
        for (Gpu.Attempt a : gpuOnly)
            if (a.probe.cpuRendering()) throw new AssertionError(a.name() + " draws on the CPU");
        if (Gpu.attempts(Device.PHONE, bundled, true, false, true).size() != phone.size())
            throw new AssertionError("attempts with CPU drawing allowed");
        List<Gpu.Attempt> watch = Gpu.attempts(Device.WATCH, system, true, false);
        checkAttempt(watch.get(1), Gpu.Driver.SYSTEM, true, false, Gpu.Probe.APPS);
        checkAttempt(watch.get(2), Gpu.Driver.SYSTEM, true, true, Gpu.Probe.APPS);
        List<Gpu.Attempt> pad = Gpu.attempts(Device.PAD, system, false, false);
        if (pad.size() != 2) throw new AssertionError("iPad without adapter");
        checkAttempt(pad.get(0), Gpu.Driver.SYSTEM, false, false, Gpu.Probe.YES);
        checkAttempt(pad.get(1), Gpu.Driver.SYSTEM, true, false, Gpu.Probe.SERVICES);
        // An app-capable driver still wins over wallpaper-only acceleration.
        List<Gpu.Attempt> adapted = Gpu.attempts(Device.PAD, system, true, false);
        if (adapted.size() != 3) throw new AssertionError("iPad with adapter");
        checkAttempt(adapted.get(1), Gpu.Driver.SYSTEM, true, true, Gpu.Probe.APPS);
        checkAttempt(adapted.get(2), Gpu.Driver.SYSTEM, true, false, Gpu.Probe.SERVICES);
        checkAttempt(Gpu.attempts(Device.MAC, system, true, false).get(1),
                Gpu.Driver.SYSTEM, true, true, Gpu.Probe.YES);

        // Remembered small/adapt attempts jump ahead of full-floor probes on the next boot.
        List<Gpu.Attempt> panvkSmall = Gpu.attempts(Device.PHONE,
                Arrays.asList(Gpu.Driver.PANVK, Gpu.Driver.SYSTEM, Gpu.Driver.TURNIP), true, false);
        Gpu.promoteRemembered(panvkSmall, Arrays.asList("panvk", "current", "small"), "current");
        checkAttempt(panvkSmall.get(0), Gpu.Driver.PANVK, true, false, Gpu.Probe.EXPERIMENTAL);
        checkAttempt(panvkSmall.get(1), Gpu.Driver.PANVK, false, false, Gpu.Probe.EXPERIMENTAL);

        List<Gpu.Attempt> systemAdapt = Gpu.attempts(Device.PHONE, system, true, false);
        Gpu.promoteRemembered(systemAdapt, Arrays.asList("system", "current", "adapt"), "current");
        checkAttempt(systemAdapt.get(0), Gpu.Driver.SYSTEM, true, true, Gpu.Probe.APPS);

        // Stale stamps or an explicit/preferred driver ahead of the saved one are not overridden.
        List<Gpu.Attempt> stale = Gpu.attempts(Device.PHONE,
                Arrays.asList(Gpu.Driver.PANVK, Gpu.Driver.SYSTEM), true, false);
        Gpu.promoteRemembered(stale, Arrays.asList("panvk", "old", "small"), "current");
        checkAttempt(stale.get(0), Gpu.Driver.PANVK, false, false, Gpu.Probe.EXPERIMENTAL);

        List<Gpu.Attempt> overridden = Gpu.attempts(Device.PHONE,
                Arrays.asList(Gpu.Driver.SYSTEM, Gpu.Driver.PANVK), true, false);
        Gpu.promoteRemembered(overridden, Arrays.asList("panvk", "current", "small"), "current");
        checkAttempt(overridden.get(0), Gpu.Driver.SYSTEM, false, false, Gpu.Probe.YES);

        // A transient startup timeout does not persist a reduced mode, so the next boot
        // retries the full floor and recovers once the temporary failure clears.
        Gpu.Attempt adaptedAttempt = systemAdapt.get(0);
        if (!Gpu.formatRecord(adaptedAttempt, "current", true).equals("system\ncurrent\nadapt\n"))
            throw new AssertionError("expected persisted adapt mode");
        String afterTimeout = Gpu.formatRecord(adaptedAttempt, "current", false);
        if (!afterTimeout.equals("system\ncurrent\n"))
            throw new AssertionError("timeout must not persist reduced mode: " + afterTimeout);
        List<Gpu.Attempt> recovered = Gpu.attempts(Device.PHONE, system, true, false);
        Gpu.promoteRemembered(recovered, Arrays.asList(afterTimeout.trim().split("\n")), "current");
        checkAttempt(recovered.get(0), Gpu.Driver.SYSTEM, false, false, Gpu.Probe.YES);
    }

    public static void main(String[] args) throws Exception {
        checkAttempts();
        checkCompositor();
        // At 8 GB there is no memory warning. The CPU result alone keeps the notice.
        if (!Gpu.Probe.SERVICES.cpuRendering() || !Gpu.Probe.NO_HOST.cpuRendering()
                || !Gpu.Probe.REFUSED.cpuRendering() || Gpu.Probe.YES.cpuRendering()
                || Gpu.Probe.EXPERIMENTAL.cpuRendering()
                || Gpu.Probe.APPS.cpuRendering()) throw new AssertionError("CPU performance notice");
        File home = Files.createTempDirectory("gpu-driver").toFile();
        File driver = new File(home, "gpu-driver"), log = new File(home, "gpu-host.log");
        File isp = new File(home, "root/System/Library/MediaCapture/ISP.mediacapture");
        try {
            checkBootLog(home);
            checkBootExcerpt(home);
            List<String> expected = new java.util.ArrayList<>(Arrays.asList(
                    "--gpu", "@dev.iwinter.panel.gpu", "--gpu-only", "MercuryPosterExtension",
                    "--gpu-only", "CollectionsPoster"));
            if (!Gpu.serviceOptions(home, true, true).equals(expected)) throw new AssertionError("no ISP");
            List<String> noCapture = Arrays.asList("--gpu", "@dev.iwinter.panel.gpu",
                    "--gpu-not", "cameracaptured");
            if (!Gpu.serviceOptions(home, false, true).equals(noCapture)) throw new AssertionError("no ISP, full");
            Files.createDirectories(isp.getParentFile().toPath());
            Files.createFile(isp.toPath());
            if (!Gpu.serviceOptions(home, true, false).equals(expected)) throw new AssertionError("off, restricted");
            if (!Gpu.serviceOptions(home, false, false).equals(noCapture)) throw new AssertionError("off, full");
            if (!Gpu.serviceOptions(home, false, true).equals(Arrays.asList("--gpu", "@dev.iwinter.panel.gpu")))
                throw new AssertionError("on again, full");
            expected.addAll(Arrays.asList("--gpu-only", "cameracaptured"));
            if (!Gpu.serviceOptions(home, true, true).equals(expected)) throw new AssertionError("ISP preview");
            if (!Gpu.preferTurnip(null, "current", Device.PHONE, true)) throw new AssertionError("unstamped null home");
            if (!Gpu.preferTurnip(home, "current", Device.PHONE, true)) throw new AssertionError("unstamped soc");
            Files.write(driver.toPath(), Arrays.asList("system", "old"));
            if (!Gpu.preferTurnip(home, "current", Device.PHONE, true)) throw new AssertionError("upgrade from old system stamp");
            Files.write(driver.toPath(), Arrays.asList("system", "current"));
            if (Gpu.preferTurnip(home, "current", Device.PHONE, true)) throw new AssertionError("explicit system overrides soc");
            if (Gpu.preferTurnip(home, "current", Device.MAC)) throw new AssertionError("no log");
            Files.write(log.toPath(), Arrays.asList("reims-vgpu: device lost (rt-device-lost)"));
            if (!Gpu.preferTurnip(home, "current", Device.MAC)) throw new AssertionError("lost GPU");
            if (Gpu.preferTurnip(home, "new", Device.MAC)) throw new AssertionError("update");
            if (Gpu.preferTurnip(home, "current", Device.PHONE)) throw new AssertionError("phone");
            Files.write(driver.toPath(), Arrays.asList("turnip", "current"));
            if (!Gpu.preferTurnip(home, "current", Device.PHONE)) throw new AssertionError("remembered");
            Files.write(driver.toPath(), Arrays.asList("turnip", "current", "small"));
            if (!Gpu.preferTurnip(home, "current", Device.PHONE)) throw new AssertionError("remembered small");
            Files.write(driver.toPath(), Arrays.asList("system", "current", "adapt"));
            if (!Gpu.preferTurnip(home, "current", Device.MAC)) throw new AssertionError("lost adapted GPU");
            Files.write(driver.toPath(), Arrays.asList("panvk", "current"));
            if (Gpu.preferTurnip(home, "current", Device.PHONE)) throw new AssertionError("panvk");
            if (!Gpu.hostFlags(home).isEmpty()) throw new AssertionError("missing gpu-host.args");
            if (!Gpu.needsIdentityPanel(Device.PAD, null))
                throw new AssertionError("iPad must wait for identity before GPU mode");
            if (!Gpu.needsIdentityPanel(Device.PHONE, null))
                throw new AssertionError("phone without display must wait for identity");
            if (Gpu.needsIdentityPanel(Device.PHONE, new PhoneDisplay(390, 3)))
                throw new AssertionError("phone with PhoneDisplay should overlap GPU startup");
            if (Gpu.needsIdentityPanel(Device.WATCH, null))
                throw new AssertionError("watch does not read identity panel");
            if (Gpu.needsIdentityPanel(Device.MAC, null))
                throw new AssertionError("mac does not read identity panel");
            File argsFile = new File(home, "gpu-host.args");
            try {
                Files.write(argsFile.toPath(), Arrays.asList(""));
                if (!Gpu.hostFlags(home).isEmpty()) throw new AssertionError("empty gpu-host.args");
                Files.write(argsFile.toPath(), Arrays.asList("-v", "--trace"));
                if (!Gpu.hostFlags(home).equals(Arrays.asList("-v", "--trace")))
                    throw new AssertionError("populated gpu-host.args");
            } finally {
                Files.deleteIfExists(argsFile.toPath());
            }
        } finally {
            for (File f = isp; !f.equals(home); f = f.getParentFile()) Files.deleteIfExists(f.toPath());
            Files.deleteIfExists(log.toPath());
            Files.deleteIfExists(driver.toPath());
            Files.delete(home.toPath());
        }
    }
}
