package gmd.wintersnow.tube;

import android.media.MediaCodec;
import android.media.MediaExtractor;
import android.media.MediaMuxer;
import java.io.*;
import java.nio.ByteBuffer;
import java.util.*;
import javax.net.ssl.HttpsURLConnection;
import org.schabi.newpipe.extractor.*;
import org.schabi.newpipe.extractor.stream.*;

/** Save an ordinary public MP4, joining separate picture and sound tracks when needed. */
final class MovieFile {
  interface Status {
    void show(String status);
  }

  static String filename(String title, boolean audioOnly) {
    String clean = title.replaceAll("[\\\\/:*?\"<>|\\p{Cntrl}]", " ").trim();
    if (clean.isEmpty()) clean = "WinterTube";
    return clean.substring(0, Math.min(clean.length(), 96)) + (audioOnly ? ".m4a" : ".mp4");
  }

  private static boolean usable(Stream s, MediaFormat type) {
    return s.getFormat() == type
        && s.isUrl()
        && s.getContent().startsWith("https://")
        && s.getDeliveryMethod() == DeliveryMethod.PROGRESSIVE_HTTP;
  }

  private static VideoStream picture(List<VideoStream> items) {
    return items.stream()
        .filter(s -> usable(s, MediaFormat.MPEG_4))
        .max(Comparator.comparingInt(s -> s.getHeight() > 1080 ? -s.getHeight() : s.getHeight()))
        .orElse(null);
  }

  static File save(Videos.Clip clip, File dir, boolean audioOnly, Status status) throws Exception {
    YouTube.init();
    StreamExtractor ex = ServiceList.YouTube.getStreamExtractor(clip.url());
    ex.fetchPage();
    VideoStream combined = picture(ex.getVideoStreams());
    if (audioOnly) {
      AudioStream audio = bestAudio(ex.getAudioStreams());
      File result = new File(dir, "sound.m4a");
      if (audio != null) {
        transfer(audio, result, status, "Аудио");
      } else if (combined != null) {
        File source = new File(dir, "original.mp4");
        transfer(combined, source, status, "Исходное видео");
        status.show("Сохраняем звуковую дорожку");
        extractAudio(source, result);
      } else {
        throw new IOException("Для этого ролика нет доступной дорожки M4A");
      }
      verifyAudio(result);
      return result;
    }
    File result = new File(dir, "movie.mp4");
    if (combined != null) {
      transfer(combined, result, status, "Видео");
      verifyMovie(result);
      return result;
    }
    VideoStream video = picture(ex.getVideoOnlyStreams());
    AudioStream audio = bestAudio(ex.getAudioStreams());
    if (video == null || audio == null)
      throw new IOException("Для этого ролика нет доступного MP4 со звуком");
    File v = new File(dir, "picture.mp4"), a = new File(dir, "sound.m4a");
    transfer(video, v, status, "Видео");
    transfer(audio, a, status, "Звук");
    status.show("Соединяем видео и звук");
    mux(v, a, result);
    verifyMovie(result);
    return result;
  }

  private static AudioStream bestAudio(List<AudioStream> streams) {
    return streams.stream().filter(s -> usable(s, MediaFormat.M4A))
        .max(Comparator.comparingInt(AudioStream::getAverageBitrate))
        .orElse(null);
  }

  static void verifyAudio(File file) throws IOException {
    MediaExtractor extractor = new MediaExtractor();
    try {
      extractor.setDataSource(file.toString());
      if (extractor.getTrackCount() != 1) throw new IOException("Ожидалась одна звуковая дорожка");
      track(extractor, "audio/mp4a-latm");
      if (extractor.getSampleSize() <= 0) throw new IOException("Звуковая дорожка пуста");
    } finally {
      extractor.release();
    }
  }

  static void verifyMovie(File file) throws IOException {
    MediaExtractor extractor = new MediaExtractor();
    try {
      extractor.setDataSource(file.toString());
      boolean video = false, audio = false;
      for (int i = 0; i < extractor.getTrackCount(); i++) {
        String mime = extractor.getTrackFormat(i).getString(android.media.MediaFormat.KEY_MIME);
        if (mime != null) {
          video |= mime.startsWith("video/");
          audio |= mime.startsWith("audio/");
        }
      }
      if (!video || !audio) throw new IOException("Файл не содержит видео и звук");
    } finally {
      extractor.release();
    }
  }

  private static void transfer(Stream stream, File dest, Status status, String part)
      throws IOException {
    long expected = stream.getItagItem() == null ? -1 : stream.getItagItem().getContentLength();
    long offset = 0, lastUi = 0;
    byte[] buffer = new byte[65536];
    try (OutputStream out = new BufferedOutputStream(new FileOutputStream(dest))) {
      do {
        HttpsURLConnection c = YouTube.connect(stream.getContent());
        c.setRequestProperty("Accept-Encoding", "identity");
        c.setRequestProperty("Range", "bytes=" + offset + "-" + (offset + 8 * 1024 * 1024 - 1));
        try {
          int code = c.getResponseCode();
          if (code != 200 && code != 206) throw new IOException("Видеосервер вернул HTTP " + code);
          long end = -1;
          if (code == 206) {
            String range = c.getHeaderField("Content-Range");
            java.util.regex.Matcher m =
                java.util.regex.Pattern.compile("bytes (\\d+)-(\\d+)/(\\d+)")
                    .matcher(range == null ? "" : range);
            if (!m.matches() || Long.parseLong(m.group(1)) != offset)
              throw new IOException("Сервер вернул другую часть видео");
            end = Long.parseLong(m.group(2)) + 1;
            expected = Long.parseLong(m.group(3));
            if (end <= offset || end > expected)
              throw new IOException("Некорректная длина части видео");
          } else {
            if (offset != 0) throw new IOException("Сервер прервал передачу видео");
            if (c.getContentLengthLong() > 0) expected = c.getContentLengthLong();
          }
          try (InputStream in = c.getInputStream()) {
            int n;
            while ((n = in.read(buffer)) != -1) {
              if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
              out.write(buffer, 0, n);
              offset += n;
              long time = android.os.SystemClock.elapsedRealtime();
              if (time - lastUi > 650) {
                status.show(
                    part
                        + " · "
                        + (expected > 0
                            ? offset * 100 / expected + "%"
                            : offset / (1024 * 1024) + " МБ"));
                lastUi = time;
              }
            }
          }
          if (end >= 0 && offset != end) throw new EOFException("Передача прервалась");
          if (code == 200) break;
        } finally {
          c.disconnect();
        }
      } while (offset < expected);
    }
    if (offset == 0 || expected > 0 && offset != expected) throw new IOException("Неполный файл");
  }

  static void mux(File video, File audio, File result) throws IOException {
    MediaExtractor v = new MediaExtractor(), a = new MediaExtractor();
    MediaMuxer mux = null;
    try {
      v.setDataSource(video.toString());
      a.setDataSource(audio.toString());
      android.media.MediaFormat pic = track(v, "video/"), sound = track(a, "audio/");
      mux = new MediaMuxer(result.toString(), MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);
      int vi = mux.addTrack(pic), ai = mux.addTrack(sound);
      if (pic.containsKey(android.media.MediaFormat.KEY_ROTATION))
        mux.setOrientationHint(pic.getInteger(android.media.MediaFormat.KEY_ROTATION));
      mux.start();
      ByteBuffer buffer = ByteBuffer.allocateDirect(1024 * 1024);
      MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
      if (v.getSampleTrackIndex() < 0 || a.getSampleTrackIndex() < 0)
        throw new IOException("Одна из дорожек пуста");
      // AAC encoder priming may start before zero. Only the track index marks end-of-stream.
      long offset = Math.max(0, -Math.min(v.getSampleTime(), a.getSampleTime()));
      while (v.getSampleTrackIndex() >= 0 || a.getSampleTrackIndex() >= 0) {
        if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
        boolean useVideo =
            a.getSampleTrackIndex() < 0
                || v.getSampleTrackIndex() >= 0 && v.getSampleTime() <= a.getSampleTime();
        MediaExtractor src = useVideo ? v : a;
        buffer = writeSample(src, mux, useVideo ? vi : ai, buffer, info, offset);
      }
      mux.stop();
    } finally {
      try {
        if (mux != null) mux.release();
      } finally {
        v.release();
        a.release();
      }
    }
  }

  private static ByteBuffer writeSample(MediaExtractor src, MediaMuxer mux, int destination,
      ByteBuffer buffer, MediaCodec.BufferInfo info, long offset) throws IOException {
    long length = src.getSampleSize();
    if (length > 32L * 1024 * 1024 || length < 0)
      throw new IOException("Недопустимый размер кадра");
    if (length > buffer.capacity()) buffer = ByteBuffer.allocateDirect((int) length);
    buffer.clear();
    int read = src.readSampleData(buffer, 0);
    if (read < 0) throw new EOFException();
    int flags =
        (src.getSampleFlags() & MediaExtractor.SAMPLE_FLAG_SYNC) != 0
            ? MediaCodec.BUFFER_FLAG_KEY_FRAME
            : 0;
    info.set(0, read, src.getSampleTime() + offset, flags);
    mux.writeSampleData(destination, buffer, info);
    src.advance();
    return buffer;
  }

  static void extractAudio(File movie, File output) throws IOException {
    MediaExtractor src = new MediaExtractor();
    try {
      src.setDataSource(movie.toString());
      android.media.MediaFormat sound = track(src, "audio/mp4a-latm");
      if (src.getSampleTrackIndex() < 0) throw new IOException("Звуковая дорожка пуста");
      MediaMuxer mux = new MediaMuxer(output.toString(), MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);
      try {
        int destination = mux.addTrack(sound);
        mux.start();
        long offset = -src.getSampleTime();
        ByteBuffer buffer = ByteBuffer.allocateDirect(65536);
        MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
        while (src.getSampleTrackIndex() >= 0) {
          if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
          buffer = writeSample(src, mux, destination, buffer, info, offset);
        }
        mux.stop();
      } finally {
        mux.release();
      }
    } finally {
      src.release();
    }
  }

  private static android.media.MediaFormat track(MediaExtractor extractor, String prefix)
      throws IOException {
    for (int i = 0; i < extractor.getTrackCount(); i++) {
      android.media.MediaFormat f = extractor.getTrackFormat(i);
      String mime = f.getString(android.media.MediaFormat.KEY_MIME);
      if (mime != null && mime.startsWith(prefix)) {
        extractor.selectTrack(i);
        return f;
      }
    }
    throw new IOException("В файле отсутствует дорожка " + prefix);
  }
}
