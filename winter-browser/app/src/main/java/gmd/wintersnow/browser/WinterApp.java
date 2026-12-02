package gmd.wintersnow.browser;

import android.app.Application;

public final class WinterApp extends Application {
    private Browser browser;

    @Override public void onCreate() {
        super.onCreate();
        // These are the two private files extracted by Winter Browser 1.3.
        java.io.File dir = getNoBackupFilesDir();
        String previousAsset = "qwen2.5-0.5b-instruct-q4_k_m.gguf";
        for (String suffix : new String[]{"", ".part"}) {
            java.io.File file = new java.io.File(dir, previousAsset + suffix);
            if (file.isFile()) file.delete();
        }
    }

    Browser browser() {
        if (browser == null) browser = new Browser(this);
        return browser;
    }
}
