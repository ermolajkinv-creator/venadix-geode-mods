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
    private LinearLayout shell, mast, modeBar, addressRow, rail;
    private TextView ordinary, incognito, ai, counter, brand;
    private ChatPanel chatPanel;
    private ChatSession shownChat;
    private EditText address;
    private FrameLayout stage;
    private GeckoView web;
    private LinearLayout landing;
    private View landingLayer;
    private ProgressBar progress;
    private Symbol back, forward, reload;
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
        if (browser.current.chat != null) { hideInput(); browser.returnToPages(); }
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
    private TextView segment(String label, boolean privateMode) {
        TextView t=text(label,14);t.setGravity(Gravity.CENTER);t.setTypeface(Typeface.create("sans-serif-medium",0));
        clickable(t,label,()->switchMode(privateMode));modeBar.addView(t,fill());return t;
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
        mast=row();pad(mast,12,0);shell.addView(mast,-1,dp(50));
        Symbol logo=new Symbol(this,"mountain");mast.addView(logo,dp(30),dp(32));
        brand=text("Winter",21);brand.setTypeface(Typeface.DEFAULT,Typeface.BOLD);pad(brand,8,0);
        mast.addView(brand,fill());
        counter=text("1",16);counter.setGravity(Gravity.CENTER);counter.setTypeface(Typeface.DEFAULT,Typeface.BOLD);
        clickable(counter,"Вкладки",this::tabsDialog);mast.addView(counter,dp(48),dp(40));
        control(mast,"menu","Меню",this::menu,false);
        modeBar=row();pad(modeBar,3,3);
        LinearLayout.LayoutParams m=new LinearLayout.LayoutParams(-1,dp(46));m.setMargins(dp(12),0,dp(12),dp(8));
        shell.addView(modeBar,m);ordinary=segment("Обычный",false);incognito=segment("Инкогнито",true);
        ai=text("ИИ",14);ai.setGravity(Gravity.CENTER);ai.setTypeface(Typeface.create("sans-serif-medium",0));
        clickable(ai,"ИИ",this::openChat);modeBar.addView(ai,fill());
        addressRow=row();pad(addressRow,4,0);
        LinearLayout.LayoutParams ap=new LinearLayout.LayoutParams(-1,dp(47));ap.setMargins(dp(12),0,dp(12),dp(6));
        shell.addView(addressRow,ap);
        control(addressRow,"search","Ввести адрес",this::focusAddress,false);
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
        control(addressRow,"go","Перейти",this::submit,false);
        progress=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
        progress.setMax(100);shell.addView(progress,-1,dp(2));
        stage=new FrameLayout(this);shell.addView(stage,new LinearLayout.LayoutParams(-1,0,1));
        createSurface();
        rail=row();shell.addView(rail,-1,dp(52));
        back=control(rail,"back","Назад",()->{if(browser.current.session!=null)browser.current.session.goBack();},true);
        forward=control(rail,"forward","Вперёд",()->{if(browser.current.session!=null)browser.current.session.goForward();},true);
        reload=control(rail,"reload","Обновить",()->{if(browser.current.loading && browser.current.session!=null)
            browser.current.session.stop();else browser.revisit();},true);
        control(rail,"plus","Новая вкладка",()->{finishInput();browser.newTab();focusAddress();},true);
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
        if(!WinterIntegration.embeddedChat(this)){
            for(Browser.Tab tab:new ArrayList<>(browser.normal))if(tab.chat!=null)tab.chat.clear();
            for(Browser.Tab tab:new ArrayList<>(browser.hidden))if(tab.chat!=null)tab.chat.clear();
            browser.returnToPages();
        }
        refresh();
    }
    private void switchMode(boolean wantPrivate) {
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
        brand.setTextColor(fg());counter.setTextColor(fg());counter.setBackground(shape(panel(),14));
        modeBar.setBackground(shape(panel(),18));
        for (TextView tab : new TextView[]{ordinary,incognito,ai}) tab.setBackground(null);
        addressRow.setBackground(shape(darkChrome()?0xFF242E42:0xFFFFFFFF,17));
        address.setTextColor(fg());address.setHintTextColor(muted());progress.setProgressTintList(ColorStateList.valueOf(darkChrome()?IRIS:0xFF216D8A));
        mast.invalidate();rail.invalidate();
        for (LinearLayout bar : new LinearLayout[]{mast,addressRow,rail})
            for(int i=0;i<bar.getChildCount();i++)bar.getChildAt(i).invalidate();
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
        TextView active = chat ? ai : p ? incognito : ordinary;
        for (TextView t : new TextView[]{ordinary,incognito,ai}) {
            if (t.getBackground()==null || t.isSelected()!=(t==active) || t.getCurrentTextColor()!=(t==active?BLACK:muted())) {
                t.setSelected(t==active);t.setTextColor(t==active?BLACK:muted());
                t.setBackground(shape(t==active?accent():0,15));
            }
        }
        addressRow.setVisibility(chat?View.GONE:View.VISIBLE);
        rail.setVisibility(chat?View.GONE:View.VISIBLE);
        counter.setText(Integer.toString(browser.tabs().size()));
        counter.setContentDescription("Вкладки: "+browser.tabs().size());
        if(chat){
            if (landingLayer!=null){stage.removeView(landingLayer);landingLayer=null;homeTab=null;}
            progress.setVisibility(View.GONE);
            web.setVisibility(View.GONE);
            if(shownChat!=tab.chat){
                detachChat();
                chatPanel=new ChatPanel(this,tab.chat,darkChrome(),p);
                stage.addView(chatPanel,new FrameLayout.LayoutParams(-1,-1));
                shownChat=tab.chat;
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
        back.setEnabled(tab.back);forward.setEnabled(tab.forward);reload.setEnabled(!tab.url.isEmpty());
        back.setAlpha(tab.back?1f:.3f);forward.setAlpha(tab.forward?1f:.3f);reload.setAlpha(tab.url.isEmpty()?.3f:1f);
        reload.icon=tab.loading?"stop":"reload";reload.invalidate();reload.setContentDescription(tab.loading?"Остановить":"Обновить");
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
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);scroll.setBackgroundColor(bg());landingLayer=scroll;
        stage.addView(scroll,new FrameLayout.LayoutParams(-1,-1));landing=column();
        landing.setGravity(Gravity.CENTER_VERTICAL);pad(landing,26,16);scroll.addView(landing);
        Symbol emblem=new Symbol(this,state==1?"private":state==2?"reload":"mountain");
        emblem.setBackground(shape(accent(),22));emblem.onAccent=true;landing.addView(emblem,dp(70),dp(64));
        TextView title=text(state==1?"Инкогнито":state==2?"Страница недоступна":"Новая вкладка",32);
        title.setTypeface(Typeface.DEFAULT,Typeface.BOLD);title.setPadding(0,dp(16),0,dp(6));landing.addView(title);
        if(state==1 || state==2){
            TextView subtitle=text(state==1?"При выходе удалятся все вкладки, cookie и история этого сеанса.":"Проверь адрес или подключение к интернету.",16);
            subtitle.setTextColor(muted());landing.addView(subtitle);
        }
        if(state==2)tile(landing,"Повторить",browser::revisit);
        else {
            tile(landing,"Ввести адрес или запрос",this::focusAddress);
            if(state==0 && !browser.history.isEmpty()){
                TextView heading=text("Недавние",14);heading.setTextColor(muted());heading.setPadding(0,dp(20),0,dp(5));landing.addView(heading);
                for(int i=0;i<Math.min(3,browser.history.size());i++) {
                    Browser.Visit v=browser.history.get(i);tile(landing,v.title,()->browser.navigate(v.url));
                }
            }
        }
    }
    private TextView tile(LinearLayout box,String title,Runnable action) {
        TextView v=text(title,16);v.setSingleLine(true);v.setEllipsize(TextUtils.TruncateAt.END);
        pad(v,16,0);v.setGravity(Gravity.CENTER_VERTICAL);v.setBackground(shape(panel(),16));
        clickable(v,title,action);LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,dp(48));lp.topMargin=dp(7);
        box.addView(v,lp);return v;
    }
    private void tabsDialog() {
        finishInput();boolean p=browser.isPrivate();
        List<Browser.Tab> items=new ArrayList<>(browser.tabs());
        ScrollView scroll=new ScrollView(this);LinearLayout list=column();pad(list,14,10);scroll.addView(list);
        AlertDialog d=new AlertDialog.Builder(this).setTitle(p?"Приватные вкладки":"Обычные вкладки")
                .setView(scroll).setNegativeButton("Готово",null)
                .setPositiveButton("Новая вкладка",(dialog,w)->{browser.newTab();focusAddress();}).create();
        for(Browser.Tab tab:items){
            LinearLayout line=row();list.addView(line,-1,dp(57));
            TextView label=text((tab==browser.current?"●  ":"")+tab.label(),15);
            label.setTextColor(WHITE);label.setSingleLine(true);label.setEllipsize(TextUtils.TruncateAt.END);
            clickable(label,tab.label(),()->{d.dismiss();browser.select(tab);});
            line.addView(label,fill());TextView close=text("×",25);close.setTextColor(WHITE);close.setGravity(Gravity.CENTER);
            clickable(close,"Закрыть вкладку "+tab.label(),()->{d.dismiss();browser.close(tab);});
            line.addView(close,dp(48),dp(48));
        }
        showDialog(d);
    }
    private void showDialog(AlertDialog d) {
        if(browser.isPrivate() && d.getWindow()!=null)d.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        d.show();
    }
    private void menu() {
        String[] items=browser.isPrivate()?new String[]{"Вкладки","Завершить инкогнито","О браузере","Оформление и ИИ"}:new String[]{"Вкладки","История","О браузере","Оформление и ИИ"};
        AlertDialog d=new AlertDialog.Builder(this).setItems(items,(dialog,i)->{
            if(i==0)tabsDialog();
            else if(i==3) WinterIntegration.menu(this,browser.isPrivate() ? "" : browser.current.title,
                    () -> { homeTab=null; detachChat(); paint(); refresh(); },this::updateChatSetting,()->LocalMindConnection.configure(this));
            else if(i==2)about();
            else if(browser.isPrivate())switchMode(false);
            else history();
        }).create();showDialog(d);
    }
    private void about() {
        AlertDialog d=new AlertDialog.Builder(this).setTitle("Winter Browser 1.4")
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
