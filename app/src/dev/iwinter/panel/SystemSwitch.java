// SPDX-License-Identifier: GPL-3.0-or-later
package dev.iwinter.panel;

import android.app.Activity;
import android.app.Dialog;
import android.content.Context;
import android.content.Intent;
import android.widget.Toast;

/** Both Settings and the panel use the same single-guest transition. UI state belongs to the main thread. */
final class SystemSwitch {
    private static boolean changing;

    private SystemSwitch() {}

    private static boolean blocked(Activity host) {
        if (host.isFinishing() || host.isDestroyed() || changing) return true;
        if (DownloadService.running() || DownloadService.cleaning() || DownloadService.installing()) {
            Toast.makeText(host, R.string.settings_device_busy, Toast.LENGTH_LONG).show();
            return true;
        }
        if (Installer.busy() || SettingsActivity.deletingSystem() || WinterImport.active(host)) {
            Toast.makeText(host, R.string.winter_system_busy, Toast.LENGTH_LONG).show();
            return true;
        }
        return false;
    }

    static Dialog confirm(Activity host, Device destination) {
        Device previous = Device.current(host);
        if (previous == destination || blocked(host)) return null;
        boolean installed = destination.installed(host);
        String detail = host.getString(R.string.winter_switch_detail, previous.title());
        if (destination == Device.PHONE16) detail += "\n\n" + host.getString(R.string.winter_ios16_exp);
        if (!installed) detail += "\n\n" + host.getString(R.string.winter_first_install,
                destination.title(), Setup.bytes(destination.downloadTotal()));
        return Dialogs.builder(host)
                .setTitle(host.getString(R.string.settings_device_switch, destination.title()))
                .setMessage(detail)
                .setNegativeButton(android.R.string.cancel, null)
                .setPositiveButton(installed ? R.string.winter_switch_go : R.string.winter_configure,
                        (dialog, which) -> {
                            if (Device.current(host) != previous || blocked(host)) return;
                            changing = true;
                            Context app = host.getApplicationContext();
                            Toast.makeText(host, host.getString(R.string.winter_switching, destination.title()),
                                    Toast.LENGTH_SHORT).show();
                            new Thread(() -> {
                                Kernel.switchTo(app, destination);
                                host.runOnUiThread(() -> {
                                    changing = false;
                                    if (Device.current(app) != destination)
                                        Toast.makeText(app, R.string.winter_switch_error, Toast.LENGTH_LONG).show();
                                    // MainActivity checks Setup.needed before booting the selected guest.
                                    if (host.isDestroyed()) return;
                                    host.startActivity(new Intent(host, MainActivity.class)
                                            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK));
                                    host.finish();
                                });
                            }, "switch system").start();
                        }).show();
    }
}
