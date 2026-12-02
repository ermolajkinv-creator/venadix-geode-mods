package gmd.wintersnow.browser;

import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** Conversation state belongs to one browser tab and is never serialized. */
final class ChatSession {
    static final class Turn {
        final String question;
        String answer = "";
        boolean complete;
        Turn(String question) { this.question = question; }
    }

    private static final String MODEL = "qwen2.5-0.5b-instruct-q4_k_m.gguf";
    private static final ExecutorService worker = Executors.newSingleThreadExecutor();
    private static final Handler ui = new Handler(Looper.getMainLooper());
    final ArrayList<Turn> turns = new ArrayList<>();
    String draft = "", status = "";
    Runnable changed;
    private Job job;

    boolean busy() { return job != null; }

    void send(Context context) {
        String question = draft.trim();
        if (busy() || question.isEmpty()) return;
        turns.add(new Turn(question));
        draft = "";
        run(context);
    }

    boolean canRetry() {
        return !busy() && !turns.isEmpty() && !turns.get(turns.size()-1).complete;
    }

    void retry(Context context) {
        if (canRetry()) run(context);
    }

    private void run(Context context) {
        Turn current = turns.get(turns.size()-1);
        current.answer = "";
        ArrayList<String> input = new ArrayList<>();
        input.add("Ты помощник Winter. Отвечай кратко и понятно на языке вопроса.");
        for (int i = Math.max(0, turns.size()-7); i < turns.size()-1; i++) {
            Turn turn = turns.get(i);
            if (turn.complete) {
                input.add(turn.question);
                input.add(turn.answer);
            }
        }
        input.add(current.question);
        byte[][] utf8 = new byte[input.size()][];
        for (int i = 0; i < utf8.length; i++) utf8[i] = input.get(i).getBytes(StandardCharsets.UTF_8);
        job = new Job(this, current, context.getApplicationContext(), utf8);
        status = "Подготовка модели…";
        worker.execute(job);
        notifyView();
    }

    void stop() {
        if (job == null) return;
        job.cancelled = true;
        job = null;
        status = "Ответ остановлен";
        notifyView();
    }

    void clear() {
        if (job != null) job.cancelled = true;
        job = null;
        turns.clear();
        draft = "";
        status = "";
        notifyView();
    }

    private void notifyView() { if (changed != null) changed.run(); }

    static final class Job implements Runnable {
        private final ChatSession session;
        private final Turn turn;
        private final Context app;
        private final byte[][] input;
        private volatile boolean cancelled;

        Job(ChatSession session, Turn turn, Context app, byte[][] input) {
            this.session = session;
            this.turn = turn;
            this.app = app;
            this.input = input;
        }

        private native void generate(byte[] path, byte[][] messages);
        private boolean isCancelled() { return cancelled; }

        // Called from JNI on the worker. A token can end in the middle of a UTF-8 character.
        private void update(byte[] bytes) {
            String text = new String(bytes, StandardCharsets.UTF_8);
            int length = text.length();
            String visible = length > 0 && text.charAt(length-1) == '\uFFFD' ? text.substring(0,length-1) : text;
            ui.post(() -> {
                if (session.job != this) return;
                turn.answer = visible;
                session.notifyView();
            });
        }

        private File prepare() throws IOException {
            File directory = app.getNoBackupFilesDir();
            File target = new File(directory, MODEL);
            try (AssetFileDescriptor asset = app.getAssets().openFd(MODEL)) {
                if (target.isFile() && target.length() == asset.getLength()) return target;
                if (directory.getUsableSpace() < asset.getLength())
                    throw new IOException("Для подготовки модели освободи 470 МБ и нажми «Повторить».");
                File partial = new File(directory, MODEL + ".part");
                try {
                    try (InputStream source = asset.createInputStream(); FileOutputStream out = new FileOutputStream(partial)) {
                        byte[] buffer = new byte[256 * 1024];
                        int n;
                        while ((n = source.read(buffer)) != -1) {
                            if (cancelled) throw new IOException("Подготовка остановлена");
                            out.write(buffer,0,n);
                        }
                    }
                    if (partial.length() != asset.getLength() || !partial.renameTo(target))
                        throw new IOException("Не удалось сохранить модель. Проверь свободное место.");
                } finally { if (partial.exists()) partial.delete(); }
            }
            return target;
        }

        @Override public void run() {
            if (cancelled) return;
            Process.setThreadPriority(Process.THREAD_PRIORITY_BACKGROUND);
            String error = null;
            try {
                File file = prepare();
                if (cancelled) return;
                System.loadLibrary("localmind_gguf");
                ui.post(() -> {
                    if (session.job == this) { session.status = "Модель отвечает…"; session.notifyView(); }
                });
                generate(file.getAbsolutePath().getBytes(StandardCharsets.UTF_8),input);
            } catch (IOException | RuntimeException e) {
                error = e.getMessage() == null ? "Не удалось получить ответ" : e.getMessage();
            } catch (LinkageError e) {
                error = "Движок модели недоступен на этом устройстве";
            } catch (OutOfMemoryError e) {
                error = "Недостаточно памяти. Закрой другие приложения и повтори.";
            }
            String failure = error;
            ui.post(() -> {
                if (session.job != this) return;
                session.job = null;
                turn.complete = failure == null;
                session.status = failure == null ? "" : failure;
                session.notifyView();
            });
        }
    }
}
