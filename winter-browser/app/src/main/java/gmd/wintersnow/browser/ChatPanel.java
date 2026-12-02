package gmd.wintersnow.browser;

import android.app.AlertDialog;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.os.Build;
import android.text.Editable;
import android.text.InputFilter;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** Native Material You chat surface. Gecko has no access to the transcript or input. */
final class ChatPanel extends LinearLayout {
    private final BrowserActivity host;
    private final ChatSession session;
    private final LinearLayout messages, intro;
    private final ScrollView scroll;
    private final EditText draft;
    private final TextView send, reset, retry, status, provider;
    private final int ink, muted, surface, container, onContainer, primary, onPrimary;
    private int rendered;
    private TextView lastReply;

    ChatPanel(BrowserActivity host, ChatSession session, boolean dark, boolean incognito) {
        super(host);
        this.host = host;
        this.session = session;
        int background = tone(dark,android.R.color.system_neutral1_900,android.R.color.system_neutral1_50,0xff12151c,0xfff8f9ff);
        surface = tone(dark,android.R.color.system_neutral1_800,android.R.color.system_neutral2_100,0xff262a32,0xffeaeef6);
        ink = tone(dark,android.R.color.system_neutral1_50,android.R.color.system_neutral1_900,0xfff1f3fb,0xff171b25);
        muted = tone(dark,android.R.color.system_neutral2_200,android.R.color.system_neutral2_700,0xffbfc6d3,0xff4a5362);
        container = tone(dark,android.R.color.system_accent1_800,android.R.color.system_accent1_100,0xff29435f,0xffd6e6ff);
        onContainer = tone(dark,android.R.color.system_accent1_100,android.R.color.system_accent1_900,0xffd6e6ff,0xff122b45);
        primary = tone(dark,android.R.color.system_accent1_200,android.R.color.system_accent1_600,0xffa4c9ff,0xff315f95);
        onPrimary = tone(dark,android.R.color.system_accent1_900,android.R.color.system_accent1_0,0xff122b45,0xffffffff);
        setBackgroundColor(background);
        setOrientation(VERTICAL);
        setSaveFromParentEnabled(false);
        setPadding(dp(16),dp(4),dp(16),dp(10));

        LinearLayout header = row();
        addView(header);
        LinearLayout heading = column();
        header.addView(heading,new LayoutParams(0,-2,1));
        heading.addView(label("Чат",26,ink,true));
        heading.addView(label((incognito ? "Инкогнито" : "На устройстве")+" · LocalMind",13,muted,false));
        reset = action("Новый чат",surface,ink,()->{
            AlertDialog dialog = new AlertDialog.Builder(host,dark ? android.R.style.Theme_Material_Dialog_Alert : android.R.style.Theme_Material_Light_Dialog_Alert)
                .setTitle("Начать новый чат?").setMessage("Сообщения этой беседы будут удалены.")
                .setNegativeButton("Отмена",null).setPositiveButton("Новый чат",(d,w)->session.clear()).create();
            if (incognito && dialog.getWindow()!=null)
                dialog.getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_SECURE);
            dialog.show();
        });
        header.addView(reset);
        scroll = new ScrollView(host);
        scroll.setFillViewport(true);
        addView(scroll,new LayoutParams(-1,0,1));
        messages = column();
        messages.setPadding(0,dp(8),0,dp(8));
        scroll.addView(messages);
        intro = column();
        intro.setGravity(Gravity.CENTER_VERTICAL);
        intro.setPadding(dp(6),0,dp(6),0);
        TextView emblem = label("✦",32,onContainer,true);
        emblem.setGravity(Gravity.CENTER);
        emblem.setBackground(round(container,19));
        intro.addView(emblem,dp(54),dp(54));
        TextView welcome = label("Чем помочь?",30,ink,true);
        welcome.setPadding(0,dp(12),0,dp(8));
        intro.addView(welcome);
        for (String prompt : new String[]{"Почему снег скрипит под ногами?", "Предложи идею для игры"}) {
            TextView suggestion = action(prompt,surface,ink,()->ask(prompt));
            LayoutParams params = new LayoutParams(-2,-2);
            params.topMargin = dp(6);
            intro.addView(suggestion,params);
        }
        messages.addView(intro,new LayoutParams(-1,-1));

        provider = action("Настроить LocalMind",surface,ink,()->LocalMindConnection.configure(host));
        addView(provider,new LayoutParams(-2,-2));
        refreshProvider();
        status = label("",13,muted,false);
        status.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        addView(status);
        retry = action("Повторить",container,onContainer,()->session.retry(host));
        addView(retry,new LayoutParams(-2,-2));
        LinearLayout composer = row();
        composer.setPadding(dp(14),dp(3),dp(4),dp(3));
        composer.setBackground(round(surface,28));
        LayoutParams composerParams = new LayoutParams(-1,-2);
        composerParams.topMargin = dp(6);
        addView(composer,composerParams);
        draft = new EditText(host);
        draft.setSaveEnabled(false);
        draft.setTextColor(ink);
        draft.setHintTextColor(muted);
        draft.setHint("Сообщение");
        draft.setContentDescription("Сообщение");
        draft.setBackgroundColor(0);
        draft.setTextSize(16);
        draft.setMinHeight(dp(48));
        draft.setMaxLines(4);
        draft.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_SENTENCES | InputType.TYPE_TEXT_FLAG_MULTI_LINE
            | (incognito ? InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS : 0));
        draft.setImeOptions(EditorInfo.IME_ACTION_SEND | EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        draft.setFilters(new InputFilter[]{new InputFilter.LengthFilter(4000)});
        composer.addView(draft,new LayoutParams(0,-2,1));
        send = action("↑",primary,onPrimary,()->{if(session.busy()) session.stop(); else session.send(host);});
        send.setTextSize(22);
        composer.addView(send,new LayoutParams(dp(48),dp(48)));
        draft.setOnEditorActionListener((v,id,event)->{
            boolean enter = event!=null && event.getKeyCode()==KeyEvent.KEYCODE_ENTER && !event.isShiftPressed();
            if (!enter && id!=EditorInfo.IME_ACTION_SEND) return false;
            if (event==null || event.getAction()==KeyEvent.ACTION_DOWN) session.send(host);
            return true;
        });
        draft.setText(session.draft);
        draft.setSelection(draft.length());
        draft.addTextChangedListener(new TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){session.draft=s.toString();updateSend();}
            public void afterTextChanged(Editable e){}
        });
        session.changed=this::render;
        render();
    }

    private int tone(boolean dark,int night,int day,int fallbackNight,int fallbackDay){
        return Build.VERSION.SDK_INT>=31 ? host.getColor(dark?night:day) : dark?fallbackNight:fallbackDay;
    }
    private int dp(int value){return Math.round(value*getResources().getDisplayMetrics().density);}
    private LinearLayout row(){LinearLayout r=new LinearLayout(host);r.setGravity(Gravity.CENTER_VERTICAL);return r;}
    private LinearLayout column(){LinearLayout c=new LinearLayout(host);c.setOrientation(VERTICAL);return c;}
    private GradientDrawable round(int color,int radius){
        GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(dp(radius));return d;
    }
    private TextView label(String value,int size,int color,boolean bold){
        TextView text=new TextView(host);text.setText(value);text.setTextSize(size);text.setTextColor(color);
        if(bold)text.setTypeface(Typeface.create("sans-serif-medium",Typeface.NORMAL));
        return text;
    }
    private TextView action(String value,int color,int foreground,Runnable click){
        TextView v=label(value,14,foreground,true);v.setGravity(Gravity.CENTER);v.setMinHeight(dp(48));
        v.setPadding(dp(13),0,dp(13),0);v.setFocusable(true);
        v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x33777777),round(color,24),null));
        v.setOnClickListener(ignored->click.run());return v;
    }
    private void ask(String prompt){draft.setText(prompt);session.send(host);}
    private TextView bubble(String value,boolean user){
        TextView text=label(value,16,user?onContainer:ink,false);
        text.setTextIsSelectable(true);
        text.setPadding(dp(14),dp(10),dp(14),dp(10));
        text.setBackground(round(user?container:surface,19));
        LayoutParams params=new LayoutParams(-2,-2);
        params.gravity=user?Gravity.END:Gravity.START;
        params.setMarginStart(user?dp(30):0);params.setMarginEnd(user?0:dp(24));params.topMargin=dp(8);
        messages.addView(text,params);return text;
    }
    private void updateSend(){
        boolean enabled=session.busy()||!session.draft.trim().isEmpty();
        send.setEnabled(enabled);send.setAlpha(enabled?1f:.45f);
        send.setText(session.busy()?"■":"↑");
        send.setContentDescription(session.busy()?"Остановить ответ":"Отправить");
    }
    private void render(){
        boolean follow=!scroll.canScrollVertically(1) || rendered<session.turns.size();
        if(rendered>session.turns.size()){
            messages.removeViews(1,messages.getChildCount()-1);
            rendered=0;lastReply=null;
        }
        intro.setVisibility(session.turns.isEmpty()?VISIBLE:GONE);
        while(rendered<session.turns.size()){
            ChatSession.Turn turn=session.turns.get(rendered++);
            bubble(turn.question,true);
            lastReply=bubble(turn.answer,false);
            lastReply.setVisibility(turn.answer.isEmpty()?GONE:VISIBLE);
        }
        if(lastReply!=null){
            String answer=session.turns.get(rendered-1).answer;
            if(!answer.contentEquals(lastReply.getText()))lastReply.setText(answer);
            lastReply.setVisibility(answer.isEmpty()?GONE:VISIBLE);
        }
        if(!session.draft.contentEquals(draft.getText()))draft.setText(session.draft);
        reset.setVisibility(session.turns.isEmpty()?GONE:VISIBLE);
        status.setVisibility(session.status.isEmpty()?GONE:VISIBLE);
        if(!session.status.contentEquals(status.getText()))status.setText(session.status);
        retry.setVisibility(session.canRetry()?VISIBLE:GONE);
        updateSend();
        if(follow&&!session.turns.isEmpty())scroll.post(()->scroll.scrollTo(0,messages.getHeight()));
    }
    void refreshProvider(){
        provider.setText(LocalMindConnection.provider(host)==null?"Установить LocalMind 1.6":"Настроить LocalMind");
    }
    void disconnect(){session.changed=null;}
}
