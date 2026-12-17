// SPDX-License-Identifier: GPL-3.0-or-later

package dev.iwinter.panel;

/** One local boot. All timestamps are elapsedRealtime milliseconds. */
final class BootStats {
    final long start, nativeBaseline;
    long launched = -1, connected = -1, ready = -1, first = -1, last = -1;
    long sampled = -1, fps = -1;
    // Foreground frame deliveries only. A resume resets the sample baseline.
    long observedFrames, framesAtSignal = -1;
    long panelCopies, panelIgnored, panelRefreshes, gpuRestores;
    private long signalStamp, nativeAtSignal;
    private boolean changedSignal;
    int displayHz;
    boolean failed, gpu, serviceGpu, appsGpu, avoidInPlace;
    boolean wide16, standardRetry, redraw16;
    String geometry;
    private boolean metalLoop;
    Process child;

    // A long boot is a reason to offer help, never to decide the guest has hung.
    // First boot builds the LaunchServices database and Home Screen layout.
    enum Waiting {
        PREPARATION, PANEL, FRAME, MIXED_FIRST_ONLY, FOLD_IDLE, FOLD_STILL, HOME;
        boolean fold() { return this == FOLD_IDLE || this == FOLD_STILL; }
    }
    private long foregroundSince;
    private long offerAt = -1;
    private boolean restarting, frameDriven, panelConnected;

    // 20G81 shows frames immediately. Only the guest notification marks Home.
    synchronized void watchFrames() {
        frameDriven = true;
        offerAt = start + 30_000;
    }

    synchronized boolean waitsForFrame() { return frameDriven; }

    // A warning from gpu-host or a single service restart is not a crash loop.
    // Only the current boot's ikernel.log is considered, before the first frame.
    private static final java.util.regex.Pattern METAL_ABORT = java.util.regex.Pattern.compile(
            "(?m)^ikernel: abort_with_payload \\(pid (\\d+) /usr/libexec/backboardd\\)"
            + " namespace \\d+ code 0x[0-9a-fA-F]+: Metal failed to build render pipeline\\r?$");

    synchronized boolean checkMetal() {
        return frameDriven && gpu && !appsGpu && launched >= 0 && first < 0 && ready < 0 && !metalLoop && !ended();
    }

    synchronized boolean metalFailed() { return metalLoop && first < 0 && ready < 0 && !ended(); }

    void inspectMetal(CharSequence tail, long now) {
        java.util.regex.Matcher m = METAL_ABORT.matcher(tail);
        if (!m.find()) return;
        String pid = m.group(1);
        while (m.find()) {
            if (pid.equals(m.group(1))) continue;
            synchronized (this) {
                if (!checkMetal()) return;
                metalLoop = true;
                if (offerAt > now) offerAt = now;
            }
            return;
        }
    }

    synchronized boolean preparing() { return launched < 0 && !failed; }

    synchronized void picture(long now) {
        if (first < 0) first = last = now;
    }

    static boolean hasPicture(boolean bitmap, long frames, long baseline) {
        return bitmap || frames > baseline;
    }

    synchronized void watchPhone(boolean firstBoot) {
        offerAt = start + (firstBoot ? 180_000 : 60_000);
    }

    synchronized void dismissHelp() {
        offerAt = -1;
    }

    synchronized Waiting waiting(long now) {
        if (offerAt < 0 || now < offerAt || ended()) return null;
        if (ready >= 0) {
            // finishedstartup can arrive after the last logo frame. The marker
            // alone cannot establish that the panel ever received the desktop.
            if (canCompareFold() && panelConnected && signalStamp != 0 && !changedSignal
                    && framesAtSignal == observedFrames && now - Math.max(ready, foregroundSince) >= 20_000)
                return Waiting.FOLD_STILL;
            return null;
        }
        if (launched < 0) return Waiting.PREPARATION;
        if (connected < 0 || (frameDriven && !panelConnected)) return Waiting.PANEL;
        if (first < 0) return Waiting.FRAME;
        // The logo can be the sole frame of a mixed-mode startup. Offer
        // a choice without inferring a hang from a static screen. Any
        // further observed delivery retires this offer for the session.
        if (frameDriven && gpu && appsGpu && observedFrames == 1
                && now - Math.max(first, foregroundSince) >= 45_000)
            return Waiting.MIXED_FIRST_ONLY;
        // On 20G81 the GPU may deliver the logo and a few subsequent
        // presents, then go idle during wide startup. This only offers a
        // one-boot comparison. Never reboot on a timer or on a static Home.
        if (canCompareFold() && now - Math.max(last, foregroundSince) >= 60_000)
            return Waiting.FOLD_IDLE;
        return frameDriven ? null : Waiting.HOME;
    }

    synchronized boolean canTryStandard() {
        return frameDriven && wide16 && gpu && !appsGpu && !standardRetry && launched >= 0 && !ended();
    }

    private boolean canCompareFold() {
        return canTryStandard() && observedFrames > 0 && observedFrames <= 8 && last >= 0;
    }

    // The marker file and native counter can change between sampling,
    // confirmation and the worker getting the switch lock.
    synchronized boolean matchesSignal(Waiting action, long stamp, long nativeFrames) {
        if (action != Waiting.FOLD_STILL) return stamp == 0;
        return !changedSignal && signalStamp != 0 && stamp == signalStamp
                && nativeAtSignal == nativeFrames && framesAtSignal == observedFrames;
    }

    // A restart may still be in the worker while its replacement is preparing the next boot.
    synchronized Waiting help(long now) {
        return restarting ? null : waiting(now);
    }

    synchronized boolean beginRestart(long now) {
        Waiting stage = help(now);
        if (stage == null || stage == Waiting.PREPARATION) return false;
        restarting = true;
        return true;
    }

    synchronized void endRestart() { restarting = false; }

    // Value-less ikernel flags from kernel/main.cpp; every other option takes one value.
    static int optionWidth(String arg) {
        return "--no-qos-nice".equals(arg) || "--sileo".equals(arg)
                || "--tweaks".equals(arg) || "--avc-decoder".equals(arg)
                || "--hevc-decoder".equals(arg) || "--pacga-trap".equals(arg) ? 1 : 2;
    }

    /** Keep developer arguments intact while excluding iPhone-only flags on other guests. */
    static java.util.List<String> withoutPhonePackageFlags(java.util.List<String> args) {
        java.util.List<String> result = new java.util.ArrayList<>();
        for (int i = 0; i < args.size(); ) {
            String option = args.get(i++);
            if (!option.startsWith("-")) {
                result.add(option);
                result.addAll(args.subList(i, args.size()));
                break;
            }
            if ("--sileo".equals(option) || "--tweaks".equals(option)) continue;
            result.add(option);
            if (optionWidth(option) == 2 && i < args.size()) result.add(args.get(i++));
        }
        return result;
    }

    // ikernel takes option/value pairs up to the guest executable (kernel/main.cpp),
    // except the value-less flags listed in optionWidth.
    static boolean requestsGpu(java.util.List<String> command) {
        boolean gpu = false;
        for (int i = 1; i + 1 < command.size(); ) {
            String option = command.get(i++);
            if (!option.startsWith("-")) break;
            if (optionWidth(option) == 1) continue;
            String value = command.get(i++);
            if ("--gpu".equals(option)) gpu = !value.isEmpty();
        }
        return gpu;
    }

    static boolean cpuCompositor(java.util.List<String> command) {
        for (int i = 1; i + 1 < command.size(); ) {
            String option = command.get(i++);
            if (!option.startsWith("-")) break;
            if (optionWidth(option) == 1) continue;
            String value = command.get(i++);
            if ("--gpu-not".equals(option) && "backboardd".equals(value)) return true;
        }
        return false;
    }

    synchronized boolean ended() {
        return failed || (child != null && !child.isAlive());
    }
    private long frames, since;

    BootStats(long now, long baseline) {
        start = since = foregroundSince = now;
        frames = nativeBaseline = baseline;
    }

    private void countPictures(long now, long count) {
        if (count > frames) {
            observedFrames += count - frames;
            if (first < 0) first = now;
            last = now;
        }
    }

    synchronized void sample(long now, long count, int hz) {
        if (now <= since) return;
        countPictures(now, count);
        if (now - since >= 500 && count >= frames) {
            fps = Math.round((count - frames) * 1000.0 / (now - since));
            sampled = now;
            displayHz = hz;
        }
        frames = count;
        since = now;
    }

    synchronized void resume(long now, long count) {
        // Never pair frames from before a background interval with a new display.
        sampled = fps = -1;
        displayHz = 0;
        if (framesAtSignal >= 0 && nativeAtSignal != count) changedSignal = true;
        since = foregroundSince = now;
        frames = count;
    }

    synchronized void connection(long now) {
        panelConnected = true;
        if (connected < 0) connected = now;
    }

    synchronized void disconnect() { panelConnected = false; }

    synchronized void panelFrame(boolean copied) {
        if (copied) ++panelCopies;
        else ++panelIgnored;
    }

    // Reacquire only when a GPU layer actually had a picture this boot.
    // A rescan request itself is never counted as a delivered frame.
    synchronized boolean requestPanel(long nativeFrames, boolean hasBitmap, boolean needsPanel) {
        if (!frameDriven || !gpu || !panelConnected || ended() || nativeFrames <= nativeBaseline
                || hasBitmap || !needsPanel) return false;
        ++panelRefreshes;
        return true;
    }

    // A CPU thumbnail can be present even when the new SurfaceControl has
    // no GPU frame. Only restore after the GPU actually delivered this boot.
    synchronized boolean requestGpuRestore(long atAttach, long current, boolean layerEmpty) {
        if (!frameDriven || !gpu || appsGpu || !panelConnected || ended() || !layerEmpty
                || atAttach <= nativeBaseline || current != atAttach) return false;
        ++gpuRestores;
        return true;
    }

    synchronized void signal16(long now, long stamp, long nativeFrames, long linkFrames) {
        if (ready >= 0) {
            if (stamp != signalStamp) changedSignal = true;
            return;
        }
        // Capture every picture already delivered, even between two FPS
        // samples. Those cannot be credited to a later SpringBoard signal.
        long count = nativeFrames + linkFrames;
        countPictures(now, count);
        frames = count;
        since = now;
        framesAtSignal = observedFrames;
        nativeAtSignal = nativeFrames;
        signalStamp = stamp;
        home(now);
    }

    synchronized void home(long now) {
        if (ready < 0) ready = now;
    }
}
