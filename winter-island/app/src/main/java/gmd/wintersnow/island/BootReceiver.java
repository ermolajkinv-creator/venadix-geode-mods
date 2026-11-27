package gmd.wintersnow.island;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.provider.Settings;

public final class BootReceiver extends BroadcastReceiver {
    @Override
    public void onReceive(Context context, Intent intent) {
        if (Intent.ACTION_BOOT_COMPLETED.equals(intent.getAction())
                && new Config(context).enabled
                && Settings.canDrawOverlays(context)) {
            context.startForegroundService(new Intent(context, IslandService.class));
        }
    }
}
