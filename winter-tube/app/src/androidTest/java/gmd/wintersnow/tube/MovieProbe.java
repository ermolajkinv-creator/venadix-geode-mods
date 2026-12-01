package gmd.wintersnow.tube;

import android.app.Activity;
import android.app.Instrumentation;
import android.content.Context;
import android.media.MediaExtractor;
import android.os.Bundle;
import java.io.*;
import java.nio.file.Files;

public final class MovieProbe extends Instrumentation {
  @Override
  public void onCreate(Bundle args) {
    super.onCreate(args);
    start();
  }

  @Override
  public void onStart() {
    Bundle result = new Bundle();
    try {
      checkTracks();
      result.putString("movie", "Joined picture and sound verified");
      finish(Activity.RESULT_OK, result);
    } catch (Throwable failure) {
      result.putString("failure", android.util.Log.getStackTraceString(failure));
      finish(Activity.RESULT_CANCELED, result);
    }
  }

  private static File fixture(Context test, File dir, String name) throws IOException {
    File file = new File(dir, name);
    try (InputStream in = test.getAssets().open(name)) {
      Files.copy(in, file.toPath());
    }
    return file;
  }

  private static int sampleCount(File file) throws IOException {
    MediaExtractor src = new MediaExtractor();
    try {
      src.setDataSource(file.toString());
      src.selectTrack(0);
      int count = 0;
      while (src.getSampleTrackIndex() >= 0) {
        if (src.getSampleSize() <= 0) throw new IOException("Empty sample");
        count++;
        src.advance();
      }
      if (count < 2) throw new IOException("Truncated audio");
      return count;
    } finally {
      src.release();
    }
  }

  private void checkTracks() throws Exception {
    Context test = getContext();
    File dir =
        Files.createTempDirectory(getTargetContext().getCacheDir().toPath(), "tracks").toFile();
    File v = fixture(test, dir, "video.mp4"),
        a = fixture(test, dir, "audio.m4a"),
        result = new File(dir, "done.mp4");
    try {
      MovieFile.mux(v, a, result);
      MovieFile.verifyMovie(result);
      MovieFile.verifyAudio(a);
      File audioOnly = new File(dir, "export.m4a");
      try {
        MovieFile.extractAudio(result, audioOnly);
        MovieFile.verifyAudio(audioOnly);
        if (sampleCount(a) != sampleCount(audioOnly)) throw new IOException("Lost AAC samples");
        try {
          MovieFile.verifyAudio(result);
          throw new AssertionError("A video file passed audio-only validation");
        } catch (IOException expected) {
          // A combined MP4 must not be reported as an M4A export.
        }
      } finally {
        audioOnly.delete();
      }
      for (int track = 0; track < 2; track++) {
        MediaExtractor both = new MediaExtractor();
        try {
          both.setDataSource(result.toString());
          if (both.getTrackCount() != 2) throw new IOException("Expected two tracks");
          both.selectTrack(track);
          if (both.getSampleSize() <= 0) throw new IOException("Empty track");
        } finally {
          both.release();
        }
      }
      try {
        MovieFile.verifyMovie(v);
        throw new AssertionError("An incomplete download was accepted");
      } catch (IOException expected) {
        if (expected.getMessage().isEmpty()) throw expected;
      }
    } finally {
      result.delete();
      v.delete();
      a.delete();
      dir.delete();
    }
  }
}
