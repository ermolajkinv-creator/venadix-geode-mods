// SPDX-License-Identifier: GPL-3.0-or-later
package dev.iwinter.panel;

import android.app.Activity;
import android.content.*;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.graphics.Typeface;
import android.os.*;
import android.view.View;
import android.view.WindowManager;
import android.widget.*;
import java.io.File;
import java.io.RandomAccessFile;
import java.nio.channels.FileLock;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import rikka.shizuku.Shizuku;

/** Installed iPhone migration. Source data travels only inside the device. */
public final class WinterImport extends Activity {
    private static final String ORIGINAL="dev.idroid.panel";
    private static final int REQUEST=641;
    private static volatile boolean binding;
    private static volatile String failure;
    private static final Handler MAIN=new Handler(Looper.getMainLooper());
    private Ui ui;
    private TextView status;
    private ProgressBar meter;
    private LinearLayout options;
    private Button back;
    private boolean supported;
    private final Shizuku.OnRequestPermissionResultListener permission=(code,result)->{
        if(code==REQUEST) runOnUiThread(()->{
            if(isFinishing() || isDestroyed())return;
            if(result==PackageManager.PERMISSION_GRANTED)connect();
            else failure=getString(R.string.winter_shizuku);
        });
    };

    static boolean active(Context c) {
        if(binding) return true;
        File file=new File(c.getFilesDir(),".winter-lock");
        if(!file.exists()) return false;
        try(RandomAccessFile r=new RandomAccessFile(file,"rw"); FileLock lock=r.getChannel().tryLock()) {
            return lock==null;
        }catch(Exception e){return false;}
    }

    @Override protected void attachBaseContext(Context base){
        super.attachBaseContext(AppLanguage.wrap(ThemePrefs.wrap(base)));
    }

    @Override protected void onCreate(Bundle b){
        super.onCreate(b);
        ui=new Ui(this);
        ScrollView scroll=new ScrollView(this);
        scroll.setBackgroundColor(ui.bg);
        int p=ui.dp(22);
        scroll.setPadding(p,p,p,p);
        LinearLayout body=new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(body);ui.column(body);
        setContentView(scroll);
        ImmersiveMode.attach(this,scroll);
        ui.label(body,"iWinter   /   iPhone 14",14,ui.accent);
        ui.text(body,getString(R.string.winter_import),27,ui.textPrimary,ui.dp(14)).setTypeface(Typeface.DEFAULT_BOLD);
        ui.text(body,getString(R.string.winter_hint),16,ui.textSecondary,ui.dp(10));
        String source;
        try {
            PackageInfo pkg=getPackageManager().getPackageInfo(ORIGINAL,0);
            supported=(pkg.applicationInfo.flags & ApplicationInfo.FLAG_DEBUGGABLE)!=0;
            source=supported?getString(R.string.winter_source,pkg.versionName,Setup.bytes(Setup.freeStorage(this)))
                    :getString(R.string.winter_denied);
        } catch(PackageManager.NameNotFoundException e){source=getString(R.string.winter_absent);}
        ui.text(body,source,15,supported?ui.ok:ui.warn,ui.dp(16));
        status=ui.text(body,"",16,ui.accent,ui.dp(12));
        status.setTextIsSelectable(true);
        meter=ui.progress(body,ui.dp(8));
        options=new LinearLayout(this);options.setOrientation(LinearLayout.VERTICAL);body.addView(options);
        ui.paragraph(options,getText(R.string.winter_warn));
        ui.primary(ui.button(options,getString(R.string.winter_start),v->confirm()));
        LinearLayout card=ui.card(options,getString(R.string.winter_adb));
        ui.row(card,getString(R.string.winter_cmd),getString(R.string.winter_adb_hint),v->{
            String cmd=WinterBridge.command(android.os.Process.myUid()/100000);
            getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("iWinter",cmd));
            Toast.makeText(this,R.string.winter_copied,Toast.LENGTH_SHORT).show();
        });
        back=ui.button(body,getString(R.string.back),v->finish());
        Shizuku.addRequestPermissionResultListener(permission);
        refresh();
    }
    private void confirm() {
        Dialogs.builder(this).setTitle(R.string.winter_import).setMessage(R.string.winter_warn)
            .setNegativeButton(android.R.string.cancel,null)
            .setPositiveButton(R.string.winter_start_now,(dialog,which)->{
                try {
                    if(!Shizuku.pingBinder() || Shizuku.isPreV11()) {
                        failure=getString(R.string.winter_shizuku);
                    } else if(Shizuku.checkSelfPermission()==PackageManager.PERMISSION_GRANTED) connect();
                    else Shizuku.requestPermission(REQUEST);
                }catch(Throwable e){failure=getString(R.string.winter_shizuku)+"\n"+e;}
                refresh();
            }).show();
    }

    private void connect() {
        if(active(this)||Device.PHONE.installed(this)||DownloadService.running()||!supported)return;
        Context app=getApplicationContext();
        binding=true;failure=null;
        Shizuku.UserServiceArgs args=new Shizuku.UserServiceArgs(new ComponentName(app,WinterBridge.class))
                .daemon(false).processNameSuffix("winter_transfer").version(1);
        class Job implements ServiceConnection {
            boolean started,finished;
            void done(String error) {
                if(finished) return;
                finished=true;failure=error;binding=false;
                try { Shizuku.unbindUserService(args,this,true); } catch(Throwable ignored){}
            }
            @Override public void onServiceConnected(ComponentName name,IBinder service) {
                if(started||finished)return;
                started=true;
                new Thread(()->{
                    try {
                        String error=WinterBridge.copy(service);
                        MAIN.post(()->done(error));
                    }catch(Throwable e){MAIN.post(()->done(e.toString()));}
                },"winter-import").start();
            }
            @Override public void onServiceDisconnected(ComponentName name) {done("Shizuku disconnected");}
        }
        Job job=new Job();
        try {
            Shizuku.bindUserService(args,job);
            MAIN.postDelayed(()->{ if(!job.started&&!job.finished)job.done("Shizuku timeout"); },20000);
        }catch(Throwable e){job.done(e.toString());}
    }

    private final Runnable tick=new Runnable(){
        public void run(){refresh();MAIN.postDelayed(this,800);}
    };
    private static void setLabel(TextView view, String text) {
        if (!text.contentEquals(view.getText())) view.setText(text);
    }
    private void refresh() {
        boolean done=Device.PHONE.installed(this), busy=active(this)&&!done;
        if(busy)getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        options.setVisibility(!busy&&!done&&supported&&!DownloadService.running()?View.VISIBLE:View.GONE);
        back.setVisibility(busy?View.GONE:View.VISIBLE);
        setLabel(back,getString(done?R.string.next:R.string.back));
        meter.setVisibility(busy?View.VISIBLE:View.GONE);
        String msg="";
        try{
            File state=new File(getFilesDir(),".winter-state");
            if(state.isFile()&&state.length()<4096)msg=new String(Files.readAllBytes(state.toPath()),StandardCharsets.UTF_8);
        }catch(Exception ignored){}
        if ((busy||done) && status.getCurrentTextColor()!=ui.accent) status.setTextColor(ui.accent);
        if(done){setLabel(status,getString(R.string.winter_complete));return;}
        if(!busy) {
            String error=failure;
            if((error==null||error.isEmpty())&&msg.startsWith("error ")) error=msg.substring(6);
            if (status.getCurrentTextColor()!=ui.warn) status.setTextColor(ui.warn);
            setLabel(status,error==null||error.isEmpty()?"":getString(R.string.winter_error,error));
            return;
        }
        try {
            String[] parts=msg.split(" ");
            long n=Long.parseLong(parts[0]),sum=Long.parseLong(parts[1]);
            meter.setIndeterminate(false);meter.setProgress((int)(1000d*n/Math.max(1,sum)));
            status.setText(getString(R.string.winter_progress,Setup.bytes(n),Setup.bytes(sum),Long.parseLong(parts[2])));
        }catch(Exception ignored){meter.setIndeterminate(true);setLabel(status,getString(R.string.winter_scan));}
    }
    @Override protected void onResume(){super.onResume();MAIN.post(tick);}
    @Override protected void onPause(){MAIN.removeCallbacks(tick);super.onPause();}
    @Override protected void onDestroy(){Shizuku.removeRequestPermissionResultListener(permission);super.onDestroy();}
}
