package gmd.wintersnow.browser;

import android.net.Uri;
import java.util.Locale;

final class Address {
    private Address() {}

    static boolean web(String raw) {
        if (raw == null || raw.trim().isEmpty()) return false;
        Uri uri = Uri.parse(raw);
        String scheme = uri.getScheme();
        return ("https".equalsIgnoreCase(scheme) || "http".equalsIgnoreCase(scheme))
                && uri.getHost() != null && !uri.getHost().isEmpty() && uri.getUserInfo() == null;
    }

    static String fromInput(String input) {
        String text = input.trim();
        if (text.isEmpty()) return null;
        if (web(text) && !text.matches(".*\\s.*")) return text;
        if (!text.matches(".*\\s.*") && !text.contains("://")) {
            String candidate = "https://" + text;
            String host = Uri.parse(candidate).getHost();
            if (web(candidate) && (host.contains(".") || host.equals("localhost") || host.contains(":"))) return candidate;
        }
        return "https://duckduckgo.com/?q=" + Uri.encode(text);
    }

    static String host(String raw) {
        String host = Uri.parse(raw).getHost();
        return host == null ? raw : host.toLowerCase(Locale.ROOT);
    }
}
