package gmd.wintersnow.browser;

import android.content.Context;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.EditText;
import androidx.test.core.app.ActivityScenario;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.BufferedReader;
import java.io.Closeable;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.atomic.AtomicReference;

import static org.junit.Assert.*;

@RunWith(AndroidJUnit4.class)
public class PrivateTransitionTest {
    /** One origin using an HttpOnly cookie and JavaScript storage, both read by a fresh document. */
    private static final class Origin implements Closeable {
        final ServerSocket server;
        final Thread loop;
        Origin() throws IOException {
            server=new ServerSocket(0,16,InetAddress.getByName("127.0.0.1"));
            loop=new Thread(()->{
                while(!server.isClosed()) try(Socket client=server.accept()) {serve(client);}
                catch(IOException ignored) { /* Stop once the test closes the socket. */ }
            });
            loop.setDaemon(true);loop.start();
        }
        String url(String path){return "http://127.0.0.1:"+server.getLocalPort()+"/"+path;}
        void serve(Socket client)throws IOException {
            client.setSoTimeout(5000);
            BufferedReader in=new BufferedReader(new InputStreamReader(client.getInputStream(),StandardCharsets.US_ASCII));
            String request=in.readLine();if(request==null)return;
            String path=request.split(" ")[1], cookie="empty";
            for(String line;(line=in.readLine())!=null&&!line.isEmpty();)
                if(line.toLowerCase(java.util.Locale.ROOT).startsWith("cookie:")) {
                    if(line.contains("scope=ordinary"))cookie="ordinary";
                    if(line.contains("scope=secret"))cookie="secret";
                }
            String set=path.startsWith("/write-normal")?"ordinary":path.startsWith("/private-marker")?"secret":null;
            String js=set==null?"":"localStorage.setItem('scope','"+set+"');";
            String page="<!doctype html><meta charset=utf-8><title>Loading</title><p>Winter origin test</p><script>"
                    +js+"document.title='proof-"+(set==null?cookie:set)+"-'+(localStorage.getItem('scope')||'empty');</script>";
            byte[] body=page.getBytes(StandardCharsets.UTF_8);
            String headers="HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\n"
                    +(set==null?"":"Set-Cookie: scope="+set+"; HttpOnly; SameSite=Lax; Path=/\r\n")
                    +"Content-Length: "+body.length+"\r\nConnection: close\r\n\r\n";
            OutputStream out=client.getOutputStream();out.write(headers.getBytes(StandardCharsets.US_ASCII));out.write(body);out.flush();
        }
        @Override public void close()throws IOException {server.close();}
    }
    private static View find(View v,String label) {
        if(label.contentEquals(v.getContentDescription()==null?"":v.getContentDescription()))return v;
        if(v instanceof ViewGroup){
            ViewGroup group=(ViewGroup)v;
            for(int i=0;i<group.getChildCount();i++){View result=find(group.getChildAt(i),label);if(result!=null)return result;}
        }
        return null;
    }
    private static View control(BrowserActivity a,String label) {
        View target=find(a.getWindow().getDecorView(),label);assertNotNull(label,target);return target;
    }
    private static void tap(ActivityScenario<BrowserActivity> s,String label) {
        s.onActivity(a->assertTrue(label,control(a,label).performClick()));
    }
    private static void visit(ActivityScenario<BrowserActivity> s,String url,String expected) throws Exception {
        s.onActivity(a->{((EditText)control(a,"Адрес или поиск")).setText(url);control(a,"Перейти").performClick();});
        long until=android.os.SystemClock.elapsedRealtime()+90000;
        AtomicReference<String> status=new AtomicReference<>("");
        do {
            s.onActivity(a->{
                Browser.Tab tab=((WinterApp)a.getApplication()).browser().current;
                status.set(tab.url+" "+tab.title+" "+tab.loading+" "+tab.failed);
            });
            if(status.get().equals(url+" "+expected+" false false"))return;
            Thread.sleep(150);
        }while(android.os.SystemClock.elapsedRealtime()<until);
        fail("Page did not settle: "+status.get()+" expected "+expected);
    }
    @Test public void twoPrivateTabsAreErasedAndOrdinaryCookiesAndHistorySurvive() throws Exception {
        Context app=InstrumentationRegistry.getInstrumentation().getTargetContext();
        try(Origin site=new Origin();ActivityScenario<BrowserActivity> s=ActivityScenario.launch(BrowserActivity.class)){
            java.util.List<Browser.Tab> beforePrivate = new java.util.ArrayList<>();
            s.onActivity(a->beforePrivate.addAll(((WinterApp)a.getApplication()).browser().normal));
            visit(s,site.url("write-normal"),"proof-ordinary-ordinary");
            visit(s,site.url("normal-check"),"proof-ordinary-ordinary");
            tap(s,"Вкладки");tap(s,"Инкогнито");
            visit(s,site.url("first-private-check"),"proof-empty-empty");
            visit(s,site.url("private-marker"),"proof-secret-secret");
            tap(s,"Вкладки");tap(s,"Новая вкладка");
            visit(s,site.url("private-second"),"proof-secret-secret");
            s.recreate();
            s.onActivity(a->{
                Browser b=((WinterApp)a.getApplication()).browser();
                assertEquals(2,b.hidden.size());
                assertNotEquals(0,a.getWindow().getAttributes().flags & WindowManager.LayoutParams.FLAG_SECURE);
                assertFalse(app.getSharedPreferences("ordinary-browser",0).getString("state","").contains("private"));
            });
            tap(s,"Вкладки");tap(s,"Обычный");
            s.onActivity(a->{
                Browser b=((WinterApp)a.getApplication()).browser();
                assertTrue(b.hidden.isEmpty());assertEquals(beforePrivate,b.normal);
                assertEquals(site.url("normal-check"),b.current.url);
                for(Browser.Visit entry:b.history) assertFalse(entry.url.contains("private"));
            });
            visit(s,site.url("normal-after"),"proof-ordinary-ordinary");
            tap(s,"Вкладки");tap(s,"Инкогнито");
            s.onActivity(a->{
                Browser b=((WinterApp)a.getApplication()).browser();
                assertEquals(1,b.hidden.size());assertEquals("",b.current.url);assertFalse(b.current.back);
            });
            visit(s,site.url("private-fresh"),"proof-empty-empty");
            tap(s,"Вкладки");tap(s,"Обычный");
            assertFalse(app.getSharedPreferences("ordinary-browser",0).getString("state","").contains("private"));
        }
    }
}
