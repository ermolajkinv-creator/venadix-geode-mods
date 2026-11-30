package gmd.wintersnow.tube;

import static org.junit.Assert.*;

import android.content.Context;
import android.media.MediaExtractor;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import java.io.*;
import java.nio.file.Files;
import org.junit.Test;
import org.junit.runner.RunWith;

@RunWith(AndroidJUnit4.class)
public final class DownloadedMovieTest {
  private static File fixture(Context test, File dir, String name) throws IOException {
    File file = new File(dir, name);
    try (InputStream in = test.getAssets().open(name)) {
      Files.copy(in, file.toPath());
    }
    return file;
  }

  @Test
  public void mergesStandalonePictureAndSoundIntoPlayableMp4() throws Exception {
    Context test = InstrumentationRegistry.getInstrumentation().getContext();
    File dir = Files.createTempDirectory(test.getCacheDir().toPath(), "tracks").toFile();
    File v = fixture(test, dir, "video.mp4"),
        a = fixture(test, dir, "audio.m4a"),
        result = new File(dir, "done.mp4");
    try {
      MovieFile.mux(v, a, result);
      MovieFile.verifyMovie(result);
      MediaExtractor both = new MediaExtractor();
      try {
        both.setDataSource(result.toString());
        assertEquals(2, both.getTrackCount());
        for (int track = 0; track < 2; track++) {
          both.selectTrack(track);
          assertTrue(both.getSampleSize() > 0);
          both.unselectTrack(track);
          both.seekTo(0, MediaExtractor.SEEK_TO_PREVIOUS_SYNC);
        }
      } finally {
        both.release();
      }
      try {
        MovieFile.verifyMovie(v);
        fail("A video without an audio track must not be reported as a complete download");
      } catch (IOException expected) {
        assertFalse(expected.getMessage().isEmpty());
      }
    } finally {
      result.delete();
      v.delete();
      a.delete();
      dir.delete();
    }
  }
}
