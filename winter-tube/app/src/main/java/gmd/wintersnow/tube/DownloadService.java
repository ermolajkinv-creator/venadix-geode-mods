package gmd.wintersnow.tube;

import android.app.*;
import android.content.*;
import android.net.Uri;
import android.os.*;
import android.widget.Toast;
import java.io.*;
import java.util.concurrent.*;
import org.schabi.newpipe.extractor.exceptions.ReCaptchaException;

public final class DownloadService extends Service {
  private static final int NOTICE = 38;
  private static final String CHANNEL = "video-download";
  private final ExecutorService queue = Executors.newSingleThreadExecutor();
  private NotificationManager notices;

  private Notification notice(String name, String stage) {
    Intent open = new Intent(this, TubeActivity.class);
    return new Notification.Builder(this, CHANNEL)
        .setSmallIcon(android.R.drawable.stat_sys_download)
        .setContentTitle(name)
        .setContentText(stage)
        .setOnlyAlertOnce(true)
        .setOngoing(true)
        .setContentIntent(PendingIntent.getActivity(this, 0, open, PendingIntent.FLAG_IMMUTABLE))
        .build();
  }

  @Override
  public void onCreate() {
    super.onCreate();
    notices = getSystemService(NotificationManager.class);
    notices.createNotificationChannel(
        new NotificationChannel(CHANNEL, "Скачивание видео", NotificationManager.IMPORTANCE_LOW));
  }

  @Override
  public int onStartCommand(Intent intent, int flags, int startId) {
    if (intent == null
        || intent.getData() == null
        || Videos.parse(intent.getStringExtra("url")) == null) {
      stopSelf(startId);
      return START_NOT_STICKY;
    }
    Uri dest = intent.getData();
    Videos.Clip clip = Videos.parse(intent.getStringExtra("url"));
    String name = intent.getStringExtra("title");
    boolean audioOnly = intent.getBooleanExtra("audioOnly", false);
    String title = name == null ? clip.display() : name;
    startForeground(NOTICE, notice(title, "В очереди"));
    getSharedPreferences("tube", MODE_PRIVATE)
        .edit()
        .putString("lastDownload", "Скачиваем · " + title)
        .apply();
    queue.execute(
        () -> {
          File dir = new File(getCacheDir(), "download-" + startId + "-" + System.nanoTime());
          String result;
          try {
            if (!dir.mkdir()) throw new IOException("Не удалось создать временную папку");
            notices.notify(NOTICE, notice(title, audioOnly ? "Ищем аудио" : "Ищем видео и звук"));
            File done =
                MovieFile.save(clip, dir, audioOnly, status -> notices.notify(NOTICE, notice(title, status)));
            try (InputStream in = new FileInputStream(done);
                OutputStream out = getContentResolver().openOutputStream(dest, "wt")) {
              if (out == null) throw new IOException("Не удалось открыть выбранный файл");
              byte[] buf = new byte[65536];
              int n;
              while ((n = in.read(buf)) != -1) out.write(buf, 0, n);
            }
            result = "Скачано · " + title;
          } catch (Exception e) {
            try (android.os.ParcelFileDescriptor file =
                getContentResolver().openFileDescriptor(dest, "r")) {
              if (file != null
                  && file.getStatSize() == 0
                  && android.provider.DocumentsContract.isDocumentUri(this, dest))
                android.provider.DocumentsContract.deleteDocument(getContentResolver(), dest);
            } catch (Exception ignored) {
            }
            String reason =
                e instanceof ReCaptchaException
                    ? "YouTube запросил проверку"
                    : e.getLocalizedMessage();
            if (reason != null && (reason.contains("LOGIN_REQUIRED") || reason.contains("Sign in to confirm")))
              reason = "YouTube запросил вход для этого соединения";
            result = "Не удалось скачать «" + title + "»" + (reason == null ? "" : ". " + reason);
          } finally {
            File[] children = dir.listFiles();
            if (children != null) for (File file : children) file.delete();
            dir.delete();
          }
          String message = result;
          getSharedPreferences("tube", MODE_PRIVATE)
              .edit()
              .putString("lastDownload", message)
              .apply();
          new Handler(Looper.getMainLooper())
              .post(
                  () -> {
                    Toast.makeText(this, message, Toast.LENGTH_LONG).show();
                    stopSelfResult(startId);
                  });
        });
    return START_NOT_STICKY;
  }

  @Override
  public IBinder onBind(Intent i) {
    return null;
  }

  @Override
  public void onDestroy() {
    queue.shutdownNow();
    super.onDestroy();
  }
}
