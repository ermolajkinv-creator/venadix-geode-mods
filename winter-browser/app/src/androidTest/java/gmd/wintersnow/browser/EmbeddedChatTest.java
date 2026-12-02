package gmd.wintersnow.browser;

import android.content.Context;
import android.os.SystemClock;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.EditText;
import androidx.test.core.app.ActivityScenario;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import org.junit.Test;
import org.junit.Assume;
import org.junit.runner.RunWith;
import java.util.ArrayList;
import java.util.concurrent.atomic.AtomicReference;
import static org.junit.Assert.*;

@RunWith(AndroidJUnit4.class)
public class EmbeddedChatTest {
    private static View find(View view,String label){
        if(label.contentEquals(view.getContentDescription()==null?"":view.getContentDescription())) return view;
        if(view instanceof ViewGroup){
            ViewGroup group=(ViewGroup)view;
            for(int i=0;i<group.getChildCount();i++){
                View found=find(group.getChildAt(i),label);
                if(found!=null)return found;
            }
        }
        return null;
    }
    private static View control(BrowserActivity a,String label){
        View view=find(a.getWindow().getDecorView(),label);assertNotNull(label,view);return view;
    }
    private static void tap(BrowserActivity a,String label){assertTrue(control(a,label).performClick());}
    private static Browser browser(BrowserActivity a){return ((WinterApp)a.getApplication()).browser();}

    @Test public void missingProviderOffersSetupAndPreservesQuestion() {
        Context context=InstrumentationRegistry.getInstrumentation().getTargetContext();
        Assume.assumeTrue(LocalMindConnection.provider(context)==null);
        try(ActivityScenario<BrowserActivity> scenario=ActivityScenario.launch(BrowserActivity.class)){
            scenario.onActivity(a->{
                tap(a,"Вкладки");tap(a,"Новая вкладка");
                assertFalse(control(a,"Отправить в LocalMind").isEnabled());
                ((EditText)control(a,"Спросить LocalMind")).setText("Мой вопрос");
                tap(a,"Отправить в LocalMind");
                ChatSession chat=browser(a).current.chat;
                assertFalse(chat.busy());assertTrue(chat.canRetry());assertTrue(chat.status.contains("LocalMind"));
                assertEquals("Мой вопрос",chat.turns.get(0).question);
                tap(a,"Вернуться к сайту");
                assertTrue(browser(a).current.url.isEmpty());
                assertEquals("",((EditText)control(a,"Спросить LocalMind")).getText().toString());
            });
        }
    }

    @Test public void actualOfflineAnswerAndPrivateSessionLifetime() throws Exception {
        Context context=InstrumentationRegistry.getInstrumentation().getTargetContext();
        boolean paired="true".equals(InstrumentationRegistry.getArguments().getString("paired"));
        if(paired)assertNotNull("Missing signed LocalMind service",LocalMindConnection.provider(context));
        else Assume.assumeNotNull(LocalMindConnection.provider(context));
        try(ActivityScenario<BrowserActivity> scenario=ActivityScenario.launch(BrowserActivity.class)){
            AtomicReference<ChatSession> normal=new AtomicReference<>(),secret=new AtomicReference<>();
            scenario.onActivity(a->{
                tap(a,"Вкладки");tap(a,"Новая вкладка");
                ((EditText)control(a,"Спросить LocalMind")).setText("What is 2 + 2? Reply with only one digit.");
                tap(a,"Отправить в LocalMind");normal.set(browser(a).current.chat);
                assertTrue(normal.get().busy());
            });
            scenario.recreate();
            long until=SystemClock.elapsedRealtime()+180000;
            AtomicReference<Boolean> waiting=new AtomicReference<>(true);
            do{
                scenario.onActivity(a->waiting.set(normal.get().busy()));
                if(waiting.get()) Thread.sleep(150);
            }while(waiting.get() && SystemClock.elapsedRealtime()<until);
            try {
                scenario.onActivity(a->{
                    assertSame(normal.get(),browser(a).current.chat);
                    assertFalse("Inference timeout",normal.get().busy());
                    ChatSession.Turn answer=normal.get().turns.get(0);
                    assertTrue(normal.get().status,answer.complete);
                    assertFalse("The selected model returned an empty answer",answer.answer.trim().isEmpty());
                    tap(a,"Вкладки");tap(a,"Инкогнито");tap(a,"ИИ");secret.set(browser(a).current.chat);
                    assertNotSame(normal.get(),secret.get());
                    assertTrue(secret.get().turns.isEmpty());
                    assertNotEquals(0,a.getWindow().getAttributes().flags & WindowManager.LayoutParams.FLAG_SECURE);
                    ((EditText)control(a,"Сообщение")).setText("private-chat-marker");
                    tap(a,"Отправить");tap(a,"Вкладки");tap(a,"Обычный");
                    assertFalse(secret.get().busy());assertTrue(secret.get().turns.isEmpty());
                    tap(a,"ИИ");assertSame(normal.get(),browser(a).current.chat);
                    tap(a,"Вкладки");tap(a,"Инкогнито");tap(a,"ИИ");assertTrue(browser(a).current.chat.turns.isEmpty());
                    tap(a,"Вкладки");tap(a,"Обычный");
                    String prefs=context.getSharedPreferences("ordinary-browser",0).getString("state","");
                    assertFalse(prefs.contains("private-chat-marker"));assertFalse(prefs.contains("one digit"));
                });
            } finally {
                scenario.onActivity(a->{
                    Browser b=browser(a);
                    if(b.isPrivate()) b.mode(false);
                    for(Browser.Tab tab:new ArrayList<>(b.normal))if(tab.chat!=null)b.close(tab);
                });
            }
        }
    }
}
