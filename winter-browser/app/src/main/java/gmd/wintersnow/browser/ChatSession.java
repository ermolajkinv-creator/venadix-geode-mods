package gmd.wintersnow.browser;

import android.content.Context;
import java.util.ArrayList;

/** Conversation state belongs to one browser tab and is never serialized. */
final class ChatSession {
    static final class Turn {
        final String question;
        String answer = "";
        boolean complete;
        Turn(String question) { this.question = question; }
    }

    final ArrayList<Turn> turns = new ArrayList<>();
    String draft = "", status = "";
    Runnable changed;
    private LocalMindConnection job;

    boolean busy() { return job != null; }

    void send(Context context) {
        String question = draft.trim();
        if (busy() || question.isEmpty()) return;
        draft = "";
        sendPrompt(context, question);
    }

    void sendPrompt(Context context, String question) {
        if (busy() || question.isEmpty()) return;
        turns.add(new Turn(question));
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
        for (int i = Math.max(0, turns.size()-4); i < turns.size()-1; i++) {
            Turn turn = turns.get(i);
            if (turn.complete) {
                input.add(turn.question);
                input.add(turn.answer);
            }
        }
        input.add(current.question);
        status = "LocalMind отвечает…";
        job = new LocalMindConnection(context,input,(text,done,error)->{
            if (!error) current.answer = text;
            if (done) {
                job = null;
                current.complete = !error;
                status = error ? text : "";
            }
            notifyView();
        });
        notifyView();
        job.start();
    }

    void stop() {
        if (job == null) return;
        job.close(true);
        job = null;
        status = "Ответ остановлен";
        notifyView();
    }

    void clear() {
        if (job != null) job.close(true);
        job = null;
        turns.clear();
        draft = "";
        status = "";
        notifyView();
    }

    private void notifyView() { if (changed != null) changed.run(); }

}
