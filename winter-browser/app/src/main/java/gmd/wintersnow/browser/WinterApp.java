package gmd.wintersnow.browser;

import android.app.Application;

public final class WinterApp extends Application {
    private Browser browser;

    Browser browser() {
        if (browser == null) browser = new Browser(this);
        return browser;
    }
}
