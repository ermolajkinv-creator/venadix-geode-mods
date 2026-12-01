package gmd.wintersnow.tube;

import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import javax.net.ssl.HttpsURLConnection;
import org.schabi.newpipe.extractor.NewPipe;
import org.schabi.newpipe.extractor.downloader.*;
import org.schabi.newpipe.extractor.exceptions.ReCaptchaException;
import org.schabi.newpipe.extractor.localization.ContentCountry;
import org.schabi.newpipe.extractor.localization.Localization;

final class YouTube extends Downloader {
  private static boolean initialized;

  static synchronized void init() {
    if (initialized) return;
    Locale loc = Locale.getDefault();
    String country = loc.getCountry().isEmpty() ? "US" : loc.getCountry();
    String lang = loc.getLanguage().isEmpty() ? "en" : loc.getLanguage();
    NewPipe.init(new YouTube(), new Localization(lang, country), new ContentCountry(country));
    initialized = true;
  }

  static HttpsURLConnection connect(String address) throws IOException {
    URL url = new URL(address);
    if (!"https".equals(url.getProtocol())) throw new IOException("HTTPS required");
    HttpsURLConnection conn = (HttpsURLConnection) url.openConnection();
    conn.setConnectTimeout(12000);
    conn.setReadTimeout(25000);
    return conn;
  }

  @Override
  public Response execute(Request request) throws IOException, ReCaptchaException {
    HttpsURLConnection c = connect(request.url());
    try {
      c.setRequestMethod(request.httpMethod());
      request
          .headers()
          .forEach(
              (key, values) -> {
                for (String value : values) c.addRequestProperty(key, value);
              });
      byte[] data = request.dataToSend();
      if (data != null) {
        c.setDoOutput(true);
        try (OutputStream o = c.getOutputStream()) {
          o.write(data);
        }
      }
      int code = c.getResponseCode();
      if (code == 429) throw new ReCaptchaException("YouTube запросил проверку", request.url());
      String body = "";
      try (InputStream input = code >= 400 ? c.getErrorStream() : c.getInputStream()) {
        if (input != null) {
          ByteArrayOutputStream out = new ByteArrayOutputStream();
          byte[] buf = new byte[16384];
          int n;
          while ((n = input.read(buf)) != -1) {
            if (out.size() + n > 24 * 1024 * 1024) throw new IOException("Ответ слишком большой");
            out.write(buf, 0, n);
          }
          body = new String(out.toByteArray(), StandardCharsets.UTF_8);
        }
      }
      return new Response(
          code, c.getResponseMessage(), c.getHeaderFields(), body, c.getURL().toString());
    } finally {
      c.disconnect();
    }
  }
}
