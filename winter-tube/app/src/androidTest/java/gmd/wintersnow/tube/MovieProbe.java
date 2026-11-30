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
      MediaExtractor both = new MediaExtractor();
      try {
        both.setDataSource(result.toString());
        if (both.getTrackCount() != 2) throw new IOException("Expected two tracks");
        for (int track = 0; track < 2; track++) {
          both.selectTrack(track);
          if (both.getSampleSize() <= 0) throw new IOException("Empty track");
          both.unselectTrack(track);
          both.seekTo(0, MediaExtractor.SEEK_TO_PREVIOUS_SYNC);
        }
      } finally {
        both.release();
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
