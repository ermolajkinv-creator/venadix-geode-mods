package gmd.wintersnow.tube;

import android.graphics.*;
import android.net.Uri;
import android.os.*;
import android.util.LruCache;
import android.widget.ImageView;
import java.io.*;
import java.net.*;
import java.util.*;
import java.util.concurrent.*;
import java.util.function.BiConsumer;
import org.json.JSONObject;

final class MediaInfo {
  private final ExecutorService pool = Executors.newFixedThreadPool(3);
  private final Handler ui = new Handler(Looper.getMainLooper());
  private final LruCache<String, Bitmap> images =
      new LruCache<String, Bitmap>(4 * 1024 * 1024) {
        protected int sizeOf(String k, Bitmap b) {
          return b.getAllocationByteCount();
        }
      };
  private final Map<String, List<java.lang.ref.WeakReference<ImageView>>> waiting = new HashMap<>();
  private final Set<String> titles = new HashSet<>();
  private boolean closed;

  private static byte[] read(String address, int max) throws IOException {
    HttpURLConnection conn = (HttpURLConnection) new URL(address).openConnection();
    conn.setConnectTimeout(5000);
    conn.setReadTimeout(6000);
    conn.setInstanceFollowRedirects(false);
    try {
      if (conn.getResponseCode() != 200) return null;
      try (InputStream s = conn.getInputStream();
          ByteArrayOutputStream dst = new ByteArrayOutputStream()) {
        byte[] buf = new byte[4096];
        int n;
        while ((n = s.read(buf)) != -1) {
          if (dst.size() + n > max) return null;
          dst.write(buf, 0, n);
        }
        return dst.toByteArray();
      }
    } finally {
      conn.disconnect();
    }
  }

  void image(String id, ImageView dst) {
    dst.setTag(id);
    switch (id) {
      case "YE7VzlLtp-4":
        dst.setImageResource(R.drawable.bunny);
        return;
      case "eRsGyueVLvQ":
        dst.setImageResource(R.drawable.sintel);
        return;
      case "R6MlUcmOul8":
        dst.setImageResource(R.drawable.steel);
        return;
      default:
        dst.setImageDrawable(null);
    }
    Bitmap found = images.get(id);
    if (found != null) {
      dst.setImageBitmap(found);
      return;
    }
    List<java.lang.ref.WeakReference<ImageView>> group = waiting.get(id);
    if (group != null) {
      group.add(new java.lang.ref.WeakReference<>(dst));
      return;
    }
    group = new ArrayList<>();
    group.add(new java.lang.ref.WeakReference<>(dst));
    waiting.put(id, group);
    pool.execute(
        () -> {
          Bitmap result = null;
          try {
            byte[] data = read("https://i.ytimg.com/vi/" + id + "/mqdefault.jpg", 350000);
            if (data != null) result = BitmapFactory.decodeByteArray(data, 0, data.length);
          } catch (IOException ignored) {
          }
          Bitmap bitmap = result;
          ui.post(
              () -> {
                List<java.lang.ref.WeakReference<ImageView>> refs = waiting.remove(id);
                if (closed || bitmap == null || refs == null) return;
                images.put(id, bitmap);
                for (java.lang.ref.WeakReference<ImageView> ref : refs) {
                  ImageView v = ref.get();
                  if (v != null && id.equals(v.getTag())) v.setImageBitmap(bitmap);
                }
              });
        });
  }

  void title(String id, BiConsumer<String, String> ready) {
    if (!titles.add(id)) return;
    pool.execute(
        () -> {
          String name = null;
          try {
            byte[] b =
                read(
                    "https://www.youtube.com/oembed?format=json&url="
                        + Uri.encode(Videos.watch(id, 0)),
                    65536);
            if (b != null)
              name =
                  new JSONObject(new String(b, java.nio.charset.StandardCharsets.UTF_8))
                      .optString("title", "");
          } catch (Exception ignored) {
          }
          String value = name;
          ui.post(
              () -> {
                titles.remove(id);
                if (!closed && value != null && !value.isEmpty()) ready.accept(id, value);
              });
        });
  }

  void close() {
    closed = true;
    pool.shutdownNow();
    waiting.clear();
    images.evictAll();
    ui.removeCallbacksAndMessages(null);
  }
}
