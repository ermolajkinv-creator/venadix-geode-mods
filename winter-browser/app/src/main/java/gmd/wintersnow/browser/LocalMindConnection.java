package gmd.wintersnow.browser;

import android.app.Activity;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;
import android.widget.Toast;
import java.util.ArrayList;

/** A single request to a signed LocalMind service over Android Binder. */
final class LocalMindConnection implements ServiceConnection {
    static final String RELEASE = "https://github.com/ermolajkinv-creator/LocalMind/releases/tag/v1.6-winter.1";
    private static final String SERVICE = "com.localmind.chat.BrowserChatService";
    private static final String[] PACKAGES = {"com.localmind.chat.winter", "com.localmind.chat.beta"};
    interface Listener {
        void receive(String text, boolean done, boolean error);
    }

    static ComponentName provider(Context context) {
        PackageManager pm = context.getPackageManager();
        for (String pkg : PACKAGES) {
            ComponentName name = new ComponentName(pkg,SERVICE);
            try {
                ServiceInfo service = pm.getServiceInfo(name,0);
                if (service.exported && service.enabled && (pkg+".permission.CHAT").equals(service.permission)
                    && pm.checkSignatures(context.getPackageName(),pkg)==PackageManager.SIGNATURE_MATCH) return name;
            } catch (PackageManager.NameNotFoundException ignored) {}
        }
        return null;
    }

    static void configure(Activity activity) {
        ComponentName service = provider(activity);
        Intent open = service == null ? new Intent(Intent.ACTION_VIEW,Uri.parse(RELEASE))
                : activity.getPackageManager().getLaunchIntentForPackage(service.getPackageName());
        try {
            if(open==null) throw new android.content.ActivityNotFoundException();
            activity.startActivity(open);
        } catch (android.content.ActivityNotFoundException e) {
            Toast.makeText(activity,"Не удалось открыть LocalMind",Toast.LENGTH_LONG).show();
        }
    }

    private final Context app;
    private final ArrayList<String> input;
    private final Listener listener;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final Messenger mailbox;
    private final Runnable timeout = ()->fail("LocalMind не ответил вовремя. Открой приложение и проверь выбранную модель.");
    private Messenger remote;
    private boolean bound, closed;

    LocalMindConnection(Context context, ArrayList<String> input, Listener listener) {
        app = context.getApplicationContext();
        this.input = input;
        this.listener = listener;
        mailbox = new Messenger(new Handler(Looper.getMainLooper(),this::onReply));
    }

    void start() {
        ComponentName service = provider(app);
        if (service==null) { fail("Для чата установи LocalMind 1.6 для Winter Browser и выбери в нём модель."); return; }
        try {
            bound = app.bindService(new Intent().setComponent(service),this,Context.BIND_AUTO_CREATE);
            if (!bound) { fail("Не удалось подключиться к LocalMind"); return; }
            ui.postDelayed(timeout,20000);
        } catch (SecurityException e) { fail("Android не разрешил подключиться к LocalMind"); }
    }

    @Override public void onServiceConnected(ComponentName name, IBinder binder) {
        if (closed) return;
        remote = new Messenger(binder);
        Message request = Message.obtain(null,1);
        request.replyTo = mailbox;
        Bundle data = new Bundle();
        data.putStringArrayList("turns",new ArrayList<>(input));
        request.setData(data);
        try {
            remote.send(request);
            input.clear();
            waitForResponse();
        } catch (RemoteException e) { fail("Связь с LocalMind прервана"); }
    }

    private void waitForResponse() {
        ui.removeCallbacks(timeout);
        ui.postDelayed(timeout,300000);
    }

    private boolean onReply(Message message) {
        if (closed) return true;
        String text = message.getData().getString("text","");
        switch (message.what) {
            case 3: waitForResponse(); listener.receive(text,false,false); break;
            case 4: close(false); listener.receive(text,true,false); break;
            case 5: fail(text); break;
            default: fail("Версии Winter Browser и LocalMind несовместимы");
        }
        return true;
    }
    private void fail(String error) {
        if (closed) return;
        close(true);
        listener.receive(error,true,true);
    }
    void close(boolean cancel) {
        if (closed) return;
        closed=true;
        ui.removeCallbacks(timeout);
        input.clear();
        if (cancel && remote!=null) {
            Message stop = Message.obtain(null,2);stop.replyTo=mailbox;
            try { remote.send(stop); } catch (RemoteException ignored) {}
        }
        remote=null;
        if (bound) { app.unbindService(this); bound=false; }
    }
    @Override public void onServiceDisconnected(ComponentName name) { fail("LocalMind отключился. Можно повторить запрос."); }
    @Override public void onBindingDied(ComponentName name) { fail("LocalMind обновился. Повтори запрос."); }
    @Override public void onNullBinding(ComponentName name) { fail("Установи версию LocalMind для Winter Browser"); }
}
