package gmd.wintersnow.island;

import android.app.Notification;
import android.service.notification.NotificationListenerService;
import android.service.notification.StatusBarNotification;

public final class NotificationFeed extends NotificationListenerService {
    @Override
    public void onNotificationPosted(StatusBarNotification event) {
        IslandService host = IslandService.active;
        if (host == null || event == null || getPackageName().equals(event.getPackageName()))
            return;
        Notification n = event.getNotification();
        if (event.isOngoing()
                || (n.flags & Notification.FLAG_GROUP_SUMMARY) != 0
                || n.visibility == Notification.VISIBILITY_SECRET) return;
        String app = event.getPackageName();
        try {
            app =
                    getPackageManager()
                            .getApplicationLabel(getPackageManager().getApplicationInfo(app, 0))
                            .toString();
        } catch (android.content.pm.PackageManager.NameNotFoundException ignored) {
        }
        CharSequence title =
                n.extras == null ? null : n.extras.getCharSequence(Notification.EXTRA_TITLE);
        host.display(event.getKey(), app, title == null ? "" : title.toString());
    }

    @Override
    public void onNotificationRemoved(StatusBarNotification event) {
        if (IslandService.active != null && event != null)
            IslandService.active.removeEvent(event.getKey());
    }
}
