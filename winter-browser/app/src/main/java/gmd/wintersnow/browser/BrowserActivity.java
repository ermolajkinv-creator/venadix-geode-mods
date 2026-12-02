package gmd.wintersnow.browser;

import gmd.wintersnow.integration.WinterIntegration;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.os.Bundle;
import android.text.InputType;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import org.mozilla.geckoview.GeckoSession;
import org.mozilla.geckoview.GeckoView;
import java.util.ArrayList;
import java.util.List;

public final class BrowserActivity extends Activity implements Browser.Screen {
    private static final int PAPER=0xFFF1F6FA, NIGHT=0xFF131A2B, BLACK=0xFF132D3F;
    private static final int WHITE=0xFFF4F6FC, MUTED=0xFF49616F, FOG=0xFFB7C0D6;
    private static final int ICE=0xFFB1E4F8, IRIS=0xFFD4C8FD;
    private Browser browser;
    private LinearLayout shell, addressRow, rail, tray;
    private TextView ai, counter;
    private ChatPanel chatPanel;
    private ChatSession shownChat;
    private EditText address;
    private FrameLayout stage;
    private GeckoView web;
    private LinearLayout landing;
    private View landingLayer;
    private ProgressBar progress;
    private Symbol go;
    private boolean paintedPrivate, foreground, initializedColors;
    private Browser.Tab homeTab;
    private int homeState;
    private String homeRecent = "";

    @Override public void onCreate(Bundle state) {
        super.onCreate(null); // The application owns the tab model. Android must not parcel private view contents.
        browser = ((WinterApp)getApplication()).browser();
        privacyWindow(browser.isPrivate());
        makeUi();
        browser.screen = this;
        if (state == null && Intent.ACTION_VIEW.equals(getIntent().getAction()) && Address.web(getIntent().getDataString()))
            browser.navigate(getIntent().getDataString());
        browser.activate();
    }
    @Override protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        if (Intent.ACTION_VIEW.equals(intent.getAction()) && Address.web(intent.getDataString())) {
            browser.newTab(); browser.navigate(intent.getDataString());
        }
    }
    @Override protected void onResume() {
        super.onResume(); foreground = true;
        if (browser != null) {
            browser.screen = this;
            refresh();
            if(chatPanel!=null)chatPanel.refreshProvider();
            GeckoSession visible = web.getSession();
            if (visible != null && visible.isOpen()) visible.setActive(true);
        }
    }
    @Override protected void onPause() {
        foreground = false;
        if (web != null && web.getSession()!=null) web.getSession().setActive(false);
        super.onPause();
    }
    @Override protected void onDestroy() {
        if (browser != null && browser.screen == this) {
            detachPage(); browser.screen = null;
            if (isFinishing() && browser.isPrivate()) browser.mode(false);
        }
        super.onDestroy();
    }
    @Override protected void onSaveInstanceState(Bundle out) {
        super.onSaveInstanceState(out);
        out.clear();
    }
    @Override public void onBackPressed() {
        if (tray != null) closeTray();
        else if (browser.current.chat != null) { hideInput(); browser.returnToPages(); }
        else if (address.hasFocus()) { finishInput(); refresh(); }
        else if (browser.current.back && browser.current.session != null) browser.current.session.goBack();
        else if (browser.tabs().size()>1) browser.close(browser.current);
        else if (browser.isPrivate()) switchMode(false);
        else super.onBackPressed();
    }

    private int dp(int n) { return Math.round(n*getResources().getDisplayMetrics().density); }
    private boolean darkChrome() { return browser.isPrivate() || WinterIntegration.dark(this); }
    private int bg() { return darkChrome()?NIGHT:PAPER; }
    private int fg() { return darkChrome()?WHITE:BLACK; }
    private int muted() { return darkChrome()?FOG:MUTED; }
    private int panel() { return darkChrome()?0xFF252E43:0xFFE1EBF0; }
    private int accent() { return WinterIntegration.accent(this,true,browser.isPrivate()?IRIS:ICE); }
    private GradientDrawable shape(int color,int radius) {
        return WinterIntegration.surface(this,color,radius);
    }
    private TextView text(String value, int size) {
        TextView t=new TextView(this);t.setText(value);t.setTextSize(size);t.setTextColor(fg());
        t.setGravity(Gravity.CENTER_VERTICAL);return t;
    }
    private LinearLayout row() {
        LinearLayout l=new LinearLayout(this);l.setGravity(Gravity.CENTER_VERTICAL); return l;
    }
    private LinearLayout column() {
        LinearLayout l=new LinearLayout(this);l.setOrientation(LinearLayout.VERTICAL);return l;
    }
    private LinearLayout.LayoutParams fill() { return new LinearLayout.LayoutParams(0,-1,1); }
    private void pad(View v,int x,int y) {v.setPadding(dp(x),dp(y),dp(x),dp(y));}
    private void clickable(View v,String label,Runnable action) {
        v.setContentDescription(label);v.setFocusable(true);v.setOnClickListener(clicked->action.run());
    }
    private Symbol control(LinearLayout into,String icon,String label,Runnable action,boolean expand) {
        Symbol s=new Symbol(this,icon);clickable(s,label,action);
        into.addView(s,expand?fill():new LinearLayout.LayoutParams(dp(48),dp(48)));return s;
    }
    private void makeUi() {
        shell=column();shell.setFocusableInTouchMode(true);shell.setBackgroundColor(bg());
        shell.setSaveFromParentEnabled(false);
        if (Build.VERSION.SDK_INT>=26) shell.setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO_EXCLUDE_DESCENDANTS);
        setContentView(shell);
        if(Build.VERSION.SDK_INT>=35) shell.setOnApplyWindowInsetsListener((v,insets)->{
            android.graphics.Insets bars=insets.getInsets(WindowInsets.Type.systemBars()|WindowInsets.Type.displayCutout()|WindowInsets.Type.ime());
            v.setPadding(bars.left,bars.top,bars.right,bars.bottom);return insets;
        });
        stage=new FrameLayout(this);
        shell.addView(stage,new LinearLayout.LayoutParams(-1,0,1));
        createSurface();
        progress=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
        progress.setMax(100);shell.addView(progress,-1,dp(2));
        rail=row();pad(rail,6,0);shell.addView(rail,-1,dp(60));
        addressRow=row();pad(addressRow,10,0);
        rail.addView(addressRow,new LinearLayout.LayoutParams(0,dp(46),1));
        address=new EditText(this);address.setSingleLine(true);address.setTextSize(15);
        address.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_URI|InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        address.setImeOptions(EditorInfo.IME_ACTION_GO|EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING|EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        address.setSaveEnabled(false);address.setSelectAllOnFocus(true);address.setBackgroundColor(0x00000000);
        address.setContentDescription("Адрес или поиск");address.setHint("Адрес или поиск");address.setPadding(0,0,dp(8),0);
        address.setOnEditorActionListener((v,id,event)->{
            if (id==EditorInfo.IME_ACTION_GO || (event!=null && event.getKeyCode()==KeyEvent.KEYCODE_ENTER && event.getAction()==KeyEvent.ACTION_DOWN)) {
                submit();return true;
            }
            return false;
        });
        addressRow.addView(address,fill());
        go=control(addressRow,"go","Перейти",this::submit,false);
        address.setOnFocusChangeListener((v,focus)->go.setVisibility(focus?View.VISIBLE:View.GONE));
        go.setVisibility(View.GONE);
        ai=text("✦",24);ai.setGravity(Gravity.CENTER);clickable(ai,"ИИ",this::openChat);
        rail.addView(ai,dp(48),dp(48));
        counter=text("1",16);counter.setGravity(Gravity.CENTER);counter.setTypeface(Typeface.DEFAULT,Typeface.BOLD);
        clickable(counter,"Вкладки",this::tabsDialog);rail.addView(counter,dp(48),dp(48));
        control(rail,"menu","Меню",this::menu,false);
        shell.requestFocus();
    }
    private void createSurface() {
        web=new GeckoView(this);
        web.setSaveEnabled(false);
        web.setSaveFromParentEnabled(false);
        stage.addView(web,0,new FrameLayout.LayoutParams(-1,-1));
    }
    private void focusAddress() {
        address.requestFocus();address.selectAll();
        ((InputMethodManager)getSystemService(INPUT_METHOD_SERVICE)).showSoftInput(address,InputMethodManager.SHOW_IMPLICIT);
    }
    private void finishInput() {
        if(address.hasFocus()) {
            ((InputMethodManager)getSystemService(INPUT_METHOD_SERVICE)).hideSoftInputFromWindow(address.getWindowToken(),0);
            shell.requestFocus();
        }
    }
    private void submit() {
        String url=Address.fromInput(address.getText().toString());
        if(url==null){focusAddress();return;}
        finishInput();browser.navigate(url);
    }
    private void hideInput(){
        ((InputMethodManager)getSystemService(INPUT_METHOD_SERVICE)).hideSoftInputFromWindow(shell.getWindowToken(),0);
        shell.requestFocus();
    }
    private void openChat(){
        closeTray();
        if (!WinterIntegration.embeddedChat(this)) {
            showDialog(new AlertDialog.Builder(this).setTitle("Включить чат на устройстве?")
                .setMessage("Сообщения обработает модель, выбранная в LocalMind.")
                .setPositiveButton("Включить",(d,w)->{WinterIntegration.setEmbeddedChat(this,true);openChat();})
                .setNegativeButton("Отмена",null).create());
            return;
        }
        if(browser.current.chat==null){hideInput();browser.openChat();}
    }
    private void updateChatSetting(){
        homeTab=null;
        if(!WinterIntegration.embeddedChat(this)){
            for(Browser.Tab tab:new ArrayList<>(browser.normal))if(tab.chat!=null)tab.chat.clear();
            for(Browser.Tab tab:new ArrayList<>(browser.hidden))if(tab.chat!=null)tab.chat.clear();
            browser.returnToPages();
        }
        refresh();
    }
    private void switchMode(boolean wantPrivate) {
        closeTray();
        if(wantPrivate==browser.isPrivate()){
            if(browser.current.chat!=null){hideInput();browser.returnToPages();}
            return;
        }
        ((InputMethodManager)getSystemService(INPUT_METHOD_SERVICE)).hideSoftInputFromWindow(shell.getWindowToken(),0);
        finishInput();
        if(wantPrivate) privacyWindow(true);
        browser.mode(wantPrivate);
        browser.returnToPages();
        if(!wantPrivate) {
            // Keep the old compositor frame out of system previews until the ordinary UI has drawn.
            shell.postOnAnimation(()->shell.postOnAnimation(()->{if(!browser.isPrivate())privacyWindow(false);}));
        }
    }
    private void privacyWindow(boolean privateMode) {
        if(privateMode)getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_SECURE);
        if(Build.VERSION.SDK_INT>=33)setRecentsScreenshotEnabled(!privateMode);
    }
    private void detachChat(){
        if(chatPanel!=null){
            chatPanel.disconnect();stage.removeView(chatPanel);chatPanel=null;shownChat=null;
        }
    }
    @Override public void detachPage() {
        closeTray();
        detachChat();
        web.coverUntilFirstPaint(bg());
        if(web.getSession()!=null)web.releaseSession();
        web.setVisibility(View.INVISIBLE);
        address.setText("");
    }
    private void paint() {
        boolean p=browser.isPrivate();
        paintedPrivate=p;initializedColors=true;
        shell.setBackgroundColor(bg());rail.setBackgroundColor(bg());stage.setBackgroundColor(bg());
        getWindow().setStatusBarColor(bg());getWindow().setNavigationBarColor(bg());
        getWindow().getDecorView().setSystemUiVisibility(darkChrome()?0:View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR
                |(Build.VERSION.SDK_INT>=26?View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR:0));
        counter.setTextColor(fg());
        GradientDrawable outline=shape(panel(),14);
        outline.setStroke(dp(1),muted());counter.setBackground(outline);
        ai.setTextColor(fg());
        addressRow.setBackground(shape(panel(),23));
        address.setTextColor(fg());address.setHintTextColor(muted());
        progress.setProgressTintList(ColorStateList.valueOf(darkChrome()?IRIS:0xFF216D8A));
        for(int i=0;i<rail.getChildCount();i++)rail.getChildAt(i).invalidate();

    }
    @Override public void refresh() {
        boolean p=browser.isPrivate();
        if (initializedColors && paintedPrivate != p) {
            // Do not reuse the previous mode's compositor or input connection.
            if (web.getSession()!=null) web.releaseSession();
            stage.removeView(web);
            createSurface();
        }
        if (!initializedColors || paintedPrivate!=p) {
            paint();
            if(p) privacyWindow(true);
            else shell.postOnAnimation(()->shell.postOnAnimation(()->{if(!browser.isPrivate())privacyWindow(false);}));
        }
        Browser.Tab tab=browser.current;
        boolean chat = tab.chat != null;
        if(chat && !WinterIntegration.embeddedChat(this)){browser.returnToPages();return;}
        addressRow.setVisibility(chat?View.GONE:View.VISIBLE);
        if(chat) {
            ai.setText("‹   К вкладке");ai.setTextSize(16);ai.setLayoutParams(new LinearLayout.LayoutParams(0,dp(48),1));
            clickable(ai,"Вернуться к сайту",()->{hideInput();browser.returnToPages();});
        } else {
            ai.setText("✦");ai.setTextSize(24);ai.setLayoutParams(new LinearLayout.LayoutParams(dp(48),dp(48)));
            clickable(ai,"ИИ",this::openChat);
        }
        counter.setText(Integer.toString(browser.tabs().size()));
        counter.setContentDescription("Вкладки");
        if(chat){
            if (landingLayer!=null){stage.removeView(landingLayer);landingLayer=null;homeTab=null;}
            progress.setVisibility(View.GONE);
            web.setVisibility(View.GONE);
            if(shownChat!=tab.chat){
                detachChat();
                chatPanel=new ChatPanel(this,tab.chat,darkChrome(),p);
                stage.addView(chatPanel,new FrameLayout.LayoutParams(-1,-1));
                shownChat=tab.chat;enter(chatPanel);
            }
            return;
        }
        detachChat();
        boolean page=tab.session!=null && !tab.failed;
        if(web.getSession()!=tab.session) {
            if(web.getSession()!=null)web.releaseSession();
            if(tab.session!=null&&tab.session.isOpen())web.setSession(tab.session);
        }
        if(tab.session!=null && tab.session.isOpen() && web.getVisibility()!=View.VISIBLE && foreground && page)tab.session.setActive(true);
        web.setVisibility(page?View.VISIBLE:View.GONE);
        if(!address.hasFocus() && !address.getText().toString().equals(tab.url))address.setText(tab.url);
        progress.setVisibility(tab.loading?View.VISIBLE:View.INVISIBLE);progress.setProgress(tab.progress);
        if(page){
            if(landingLayer!=null){stage.removeView(landingLayer);landingLayer=null;}
            homeTab=null;
        }else{
            int state=tab.failed?2:p?1:0;
            String recent=!p&&!browser.history.isEmpty()?browser.history.get(0).url:"";
            if(homeTab!=tab||homeState!=state||!recent.equals(homeRecent)){
                homeTab=tab;homeState=state;homeRecent=recent;showLanding(tab,state);
            }
        }
    }
    private void showLanding(Browser.Tab tab,int state) {
        if(landingLayer!=null)stage.removeView(landingLayer);
        ScrollView scroll=new ScrollView(this);enter(scroll);scroll.setFillViewport(true);scroll.setBackgroundColor(bg());landingLayer=scroll;
        stage.addView(scroll,new FrameLayout.LayoutParams(-1,-1));landing=column();
        landing.setGravity(Gravity.CENTER_VERTICAL);pad(landing,22,18);scroll.addView(landing);
        Symbol emblem=new Symbol(this,state==1?"private":state==2?"reload":"mountain");
        emblem.setBackground(shape(accent(),22));emblem.onAccent=true;landing.addView(emblem,dp(70),dp(64));
        TextView title=text(state==1?"Инкогнито":state==2?"Страница недоступна":"Winter Browser",32);
        title.setTypeface(Typeface.DEFAULT,Typeface.BOLD);title.setPadding(0,dp(16),0,dp(6));landing.addView(title);
        if(state==1 || state==2){
            TextView subtitle=text(state==1?"При выходе удалятся все вкладки, cookie и история этого сеанса.":"Проверь адрес или подключение к интернету.",16);
            subtitle.setTextColor(muted());landing.addView(subtitle);
        }
        if(state==2)tile(landing,"Повторить",browser::revisit);
        else {
            if(WinterIntegration.embeddedChat(this)) addHomeChat(tab);
            if(state==0 && browser.history.isEmpty()){
                tile(landing,"Википедия",()->browser.navigate("https://ru.wikipedia.org/"));
            }
            if(state==0 && !browser.history.isEmpty()){
                TextView heading=text("Недавние",14);heading.setTextColor(muted());heading.setPadding(0,dp(20),0,dp(5));landing.addView(heading);
                for(int i=0;i<Math.min(3,browser.history.size());i++) {
                    Browser.Visit v=browser.history.get(i);tile(landing,v.title,()->browser.navigate(v.url));
                }
            }
        }
    }
    private void enter(View view) {
        if(!android.animation.ValueAnimator.areAnimatorsEnabled())return;
        view.setTranslationY(dp(8));view.setAlpha(.75f);
        view.animate().translationY(0).alpha(1).setDuration(160)
                .setInterpolator(new android.view.animation.DecelerateInterpolator()).start();
    }
    private void addHomeChat(Browser.Tab tab) {
        TextView heading=text("LocalMind",16);
        heading.setTypeface(Typeface.DEFAULT,Typeface.BOLD);
        heading.setPadding(0,dp(16),0,dp(6));landing.addView(heading);
        LinearLayout box=row();pad(box,12,2);box.setBackground(shape(panel(),22));landing.addView(box,-1,-2);
        EditText input=new EditText(this);
        input.setSingleLine(true);input.setSaveEnabled(false);input.setBackgroundColor(0);
        input.setTextColor(fg());input.setTextSize(16);input.setHintTextColor(muted());
        input.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_FLAG_CAP_SENTENCES|InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        input.setImeOptions(EditorInfo.IME_ACTION_SEND|EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING|EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        input.setHint("Спросить LocalMind");input.setContentDescription("Спросить LocalMind");
        input.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(4000)});
        input.setText(tab.homeDraft);box.addView(input,new LinearLayout.LayoutParams(0,dp(52),1));
        TextView send=text("↑",24);send.setTextColor(BLACK);send.setGravity(Gravity.CENTER);send.setBackground(shape(accent(),24));
        Runnable submitPrompt=()->{
            String prompt=tab.homeDraft.trim();
            if(prompt.isEmpty() || browser.current!=tab)return;
            for(Browser.Tab other:browser.tabs())if(other.chat!=null && other.chat.busy()){
                android.widget.Toast.makeText(this,"Дождись ответа в открытом чате",android.widget.Toast.LENGTH_SHORT).show();return;
            }
            tab.homeDraft="";hideInput();browser.openChat();browser.current.chat.sendPrompt(this,prompt);
        };
        clickable(send,"Отправить в LocalMind",submitPrompt);box.addView(send,dp(48),dp(48));
        send.setEnabled(!tab.homeDraft.trim().isEmpty());send.setAlpha(send.isEnabled()?1f:.45f);
        input.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence value,int start,int count,int after){}
            public void afterTextChanged(android.text.Editable value){}
            public void onTextChanged(CharSequence value,int start,int before,int count){
                tab.homeDraft=value.toString();send.setEnabled(!tab.homeDraft.trim().isEmpty());send.setAlpha(send.isEnabled()?1f:.45f);
            }
        });
        input.setOnEditorActionListener((v,id,event)->{
            if(id!=EditorInfo.IME_ACTION_SEND && (event==null || event.getKeyCode()!=KeyEvent.KEYCODE_ENTER))return false;
            if(event==null || event.getAction()==KeyEvent.ACTION_DOWN)submitPrompt.run();
            return true;
        });
    }
    private TextView tile(LinearLayout box,String title,Runnable action) {
        TextView v=text(title,16);v.setSingleLine(true);v.setEllipsize(TextUtils.TruncateAt.END);
        pad(v,16,0);v.setGravity(Gravity.CENTER_VERTICAL);v.setBackground(shape(panel(),16));
        clickable(v,title,action);LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,dp(48));lp.topMargin=dp(7);
        box.addView(v,lp);return v;
    }
    private void tabsDialog() {
        if(tray!=null){closeTray();return;}
        hideInput();
        tray=column();tray.setBackgroundColor(bg());pad(tray,16,12);tray.setClickable(true);
        stage.addView(tray,new FrameLayout.LayoutParams(-1,-1));
        LinearLayout header=row();tray.addView(header,-1,dp(52));
        TextView title=text("Вкладки",26);title.setTypeface(Typeface.DEFAULT,Typeface.BOLD);
        header.addView(title,fill());control(header,"stop","Закрыть обзор",this::closeTray,false);
        LinearLayout modes=row();tray.addView(modes,-1,dp(48));
        for(boolean privateMode:new boolean[]{false,true}){
            String name=privateMode?"Инкогнито":"Обычный";
            TextView button=text(name,15);button.setGravity(Gravity.CENTER);
            boolean selected=privateMode==browser.isPrivate();
            button.setSelected(selected);button.setTextColor(selected?BLACK:fg());button.setBackground(shape(selected?accent():panel(),22));
            clickable(button,name,()->switchMode(privateMode));modes.addView(button,fill());
        }
        ScrollView scroll=new ScrollView(this);tray.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        LinearLayout list=column();scroll.addView(list);
        for(Browser.Tab tab:new ArrayList<>(browser.tabs())){
            LinearLayout line=row();line.setBackground(shape(panel(),16));
            LinearLayout.LayoutParams params=new LinearLayout.LayoutParams(-1,dp(60));params.topMargin=dp(8);list.addView(line,params);
            TextView titleView=text((tab==browser.current?"●  ":"")+tab.label(),16);pad(titleView,12,0);
            titleView.setSingleLine(true);titleView.setEllipsize(TextUtils.TruncateAt.END);
            clickable(titleView,"Открыть "+tab.label(),()->{closeTray();browser.select(tab);});
            line.addView(titleView,fill());
            control(line,"stop","Закрыть вкладку "+tab.label(),()->{closeTray();browser.close(tab);},false);
        }
        tile(tray,"＋   Новая вкладка",()->{closeTray();browser.newTab();}).setContentDescription("Новая вкладка");
        enter(tray);title.sendAccessibilityEvent(android.view.accessibility.AccessibilityEvent.TYPE_WINDOW_STATE_CHANGED);
    }
    private void closeTray(){
        if(tray!=null){tray.animate().cancel();stage.removeView(tray);tray=null;}
    }
    private void showDialog(AlertDialog d) {
        if(browser.isPrivate() && d.getWindow()!=null)d.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        d.show();
    }
    private void menu() {
        closeTray();
        String[] items={"Новая вкладка","Назад","Вперёд",browser.current.loading?"Остановить":"Обновить",
            browser.isPrivate()?"Завершить инкогнито":"История","Оформление и ИИ","О браузере"};
        showDialog(new AlertDialog.Builder(this).setItems(items,(dialog,i)->{
            GeckoSession session=browser.current.session;
            switch(i){
                case 0:hideInput();browser.newTab();break;
                case 1:onBackPressed();break;
                case 2:if(session!=null && browser.current.forward)session.goForward();break;
                case 3:if(session!=null && browser.current.loading)session.stop();else if(session!=null)browser.revisit();break;
                case 4:if(browser.isPrivate())switchMode(false);else history();break;
                case 5:WinterIntegration.menu(this,browser.isPrivate()?"":browser.current.title,
                        ()->{homeTab=null;detachChat();paint();refresh();},this::updateChatSetting,()->LocalMindConnection.configure(this));break;
                case 6:about();break;
            }
        }).create());

    }
    private void about() {
        AlertDialog d=new AlertDialog.Builder(this).setTitle("Winter Browser 1.5")
                .setMessage("Движок Mozilla GeckoView 161.0 предоставлен по лицензии MPL 2.0.")
                .setNegativeButton("Готово",null)
                .setPositiveButton("Исходники Gecko",(dialog,w)->{
                    browser.newTab();
                    browser.navigate("https://hg.mozilla.org/releases/mozilla-release/rev/b00bde68873aedb80bea5c3ff8eba8344b50d3b4");
                }).create();
        showDialog(d);
    }
    private void history() {
        if(browser.isPrivate())return;
        ArrayList<Browser.Visit> visits=new ArrayList<>(browser.history);
        String[] labels=new String[visits.size()];
        for(int i=0;i<visits.size();i++){Browser.Visit v=visits.get(i);labels[i]=v.title+"\n"+v.url;}
        AlertDialog.Builder d=new AlertDialog.Builder(this).setTitle("История").setNegativeButton("Готово",null);
        if(visits.isEmpty())d.setMessage("История пока пуста.");
        else {
            d.setItems(labels,(dlg,i)->browser.navigate(visits.get(i).url));
            d.setNeutralButton("Очистить",(dlg,w)->new AlertDialog.Builder(this)
                    .setMessage("Удалить все записи журнала посещений?")
                    .setNegativeButton("Отмена",null).setPositiveButton("Удалить",(confirm,which)->browser.clearHistory()).show());
        }
        d.show();
    }
    private final class Symbol extends View {
        String icon;boolean onAccent;
        final Paint pen=new Paint(Paint.ANTI_ALIAS_FLAG);
        Symbol(Context c,String name){super(c);icon=name;setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_AUTO);}
        private void line(Canvas c,float... xy){Path p=new Path();p.moveTo(xy[0],xy[1]);for(int i=2;i<xy.length;i+=2)p.lineTo(xy[i],xy[i+1]);c.drawPath(p,pen);}
        @Override protected void onDraw(Canvas c) {
            super.onDraw(c);c.save();float size=Math.min(getWidth(),getHeight())*(onAccent?.65f:.47f);
            c.translate((getWidth()-size)/2,(getHeight()-size)/2);c.scale(size/24,size/24);
            pen.setColor(onAccent?BLACK:fg());pen.setStyle(Paint.Style.STROKE);pen.setStrokeWidth(1.9f);
            pen.setStrokeCap(Paint.Cap.ROUND);pen.setStrokeJoin(Paint.Join.ROUND);
            switch(icon) {
                case "mountain":line(c,1,18,8,6,13,13,16,9,23,18,1,18);line(c,6,21,18,21);break;
                case "private":c.drawRoundRect(3,10,21,18,4,4,pen);line(c,7,10,9,5,15,5,17,10);line(c,7,14,9,14);line(c,15,14,17,14);break;
                case "search":c.drawCircle(10,10,6,pen);line(c,15,15,21,21);break;
                case "go":case "forward":line(c,9,5,16,12,9,19);break;
                case "back":line(c,15,5,8,12,15,19);break;
                case "reload":c.drawArc(4,4,20,20,4,292,false,pen);line(c,16,3,17,8,12,8);break;
                case "plus":line(c,4,12,20,12);line(c,12,4,12,20);break;
                case "stop":line(c,7,7,17,17);line(c,7,17,17,7);break;
                case "menu":pen.setStyle(Paint.Style.FILL);for(int y=5;y<=19;y+=7)c.drawCircle(12,y,1.65f,pen);break;
                default:break;
            }
            c.restore();
        }
    }
}
