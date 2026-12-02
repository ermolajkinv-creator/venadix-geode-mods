package cat.narezany.margyt;

import gmd.wintersnow.integration.WinterIntegration;
import android.app.Activity;
import android.app.AlertDialog;
import android.app.Dialog;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.content.res.Configuration;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.text.Editable;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.*;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.lang.ref.WeakReference;
import java.nio.charset.StandardCharsets;
import java.util.List;
import java.util.Locale;
import java.util.UUID;

final class WinterTools {
    private static final int EXPORT=31540, IMPORT=31541;
    static final String RELEASES="https://github.com/ermolajkinv-creator/venadix-geode-mods/releases?q=wintert";
    private static final Handler handler=new Handler(Looper.getMainLooper());
    private static WeakReference<Activity> foreground=new WeakReference<>(null);
    private static final Runnable alarm=WinterTools::checkTimer;
    private static final long MINUTE=60000L;
    private final Activity activity;
    private final WinterLibrary library;
    private final Dialog dialog;
    private int surface, card, ink, muted, accent, onAccent;
    private LinearLayout body;
    private String filter="";
    private boolean stars;
    private Runnable back;
    private WinterTools(Activity activity) {
        this.activity=activity;
        library=new WinterLibrary(activity);
        colors();
        dialog=new Dialog(activity);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        dialog.setOnKeyListener((d,key,event)->{
            if (key!=android.view.KeyEvent.KEYCODE_BACK || back==null) return false;
            if(event.getAction()==android.view.KeyEvent.ACTION_UP) back.run();
            return true;
        });
    }
    static void open(Activity activity) {
        if (activity.isFinishing() || activity.isDestroyed()) return;
        WinterTools panel=new WinterTools(activity);
        panel.home();
        panel.dialog.show();
        Window win=panel.dialog.getWindow();
        win.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        win.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE
                | WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);
        android.util.DisplayMetrics metrics=activity.getResources().getDisplayMetrics();
        // Window width follows split-screen and a foldable's current configuration.
        int width=activity.getResources().getConfiguration().screenWidthDp;
        win.setLayout(Math.min(panel.dp(530),width>0?panel.dp(Math.max(180,width-24)):metrics.widthPixels-panel.dp(24)),
                WindowManager.LayoutParams.WRAP_CONTENT);
    }
    private int dp(int n){return Math.round(n*activity.getResources().getDisplayMetrics().density);}
    private GradientDrawable shape(int color,int radius){
        return WinterIntegration.surface(activity,color,radius);
    }
    private LinearLayout column(){LinearLayout box=new LinearLayout(activity);box.setOrientation(LinearLayout.VERTICAL);return box;}
    private TextView label(String text,int size,int color){
        TextView v=new TextView(activity); v.setText(text); v.setTextSize(size); v.setTextColor(color); return v;
    }
    private void page(String title,Runnable parent) {
        back=parent;
        LinearLayout shell=column(); shell.setBackground(shape(surface,28)); shell.setPadding(dp(18),dp(14),dp(18),dp(18));
        shell.setFocusableInTouchMode(true);
        LinearLayout header=new LinearLayout(activity); header.setGravity(Gravity.CENTER_VERTICAL);
        TextView heading=label(title,23,ink); heading.setTypeface(Typeface.DEFAULT,Typeface.BOLD);
        header.addView(heading,new LinearLayout.LayoutParams(0,-2,1));
        Button nav=new Button(activity); nav.setText(parent==null?"×":"‹"); nav.setTextSize(25); nav.setAllCaps(false);
        nav.setContentDescription(parent==null?"Закрыть инструменты":"Назад"); nav.setTextColor(ink);
        nav.setPadding(0,0,0,0); nav.setMinWidth(0); nav.setMinimumWidth(0); nav.setBackground(shape(card,24));
        nav.setOnClickListener(v->{if(parent==null)dialog.dismiss();else parent.run();});
        header.addView(nav,new LinearLayout.LayoutParams(dp(48),dp(48))); shell.addView(header);
        ScrollView scroll=new ScrollView(activity); scroll.setFillViewport(false);
        body=column();body.setPadding(0,dp(8),0,0);scroll.addView(body);
        shell.addView(scroll,new LinearLayout.LayoutParams(-1,-2));dialog.setContentView(shell);
    }
    private Button button(LinearLayout box,String title,boolean main,Runnable action) {
        Button b=new Button(activity); b.setAllCaps(false); b.setText(title); b.setTextSize(16);
        b.setGravity(Gravity.START|Gravity.CENTER_VERTICAL); b.setTextColor(main?onAccent:ink);
        b.setPadding(dp(18),dp(9),dp(18),dp(9)); b.setBackground(shape(main?accent:card,17));
        b.setMinHeight(dp(48)); b.setOnClickListener(v->action.run());
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2); p.topMargin=dp(6);
        box.addView(b,p);return b;
    }
    private void hint(String value){TextView v=label(value,14,muted);v.setPadding(dp(4),dp(7),dp(4),dp(4));body.addView(v);}
    private EditText field(String title,String value,boolean multi,int type){
        EditText e=new EditText(activity); e.setHint(title); e.setText(value); e.setTextColor(ink);e.setHintTextColor(muted);
        e.setSingleLine(!multi); e.setInputType(type|(multi?android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE:0));
        if(multi){ e.setMinLines(2);e.setMaxLines(5); }
        e.setContentDescription(title); body.addView(e);return e;
    }
    private void colors(){
        boolean dark=WinterIntegration.dark(activity);
        surface=dark?0xff111c25:0xfff1f7fc; card=dark?0xff233746:0xffdfedf6;
        ink=dark?0xfff0f7ff:0xff102934; muted=dark?0xffbdd1df:0xff3d5663;
        accent=dark?0xff9edbff:0xff005c80; onAccent=dark?0xff07384f:Color.WHITE;
    }
    private void home(){
        colors();
        page("Инструменты WinterT",null);
        button(body,"Оформление и ИИ",false,()->WinterIntegration.menu(activity,"",this::home));
        button(body,"Коллекция роликов",true,()->startList(WinterLibrary.LINK));
        button(body,"Шаблоны текста",false,()->startList(WinterLibrary.TEMPLATE));
        button(body,"Очистить ссылку",false,this::cleanPage);
        button(body,"Напоминание о перерыве",false,this::timer);
        button(body,"Резервная копия",false,this::backup);
    }
    private void startList(String kind){filter="";stars=false;listing(kind);}
    private boolean links(String kind){return WinterLibrary.LINK.equals(kind);}
    private String name(JSONObject row){
        String title=row.optString("title");
        return title.isEmpty()?row.optString("value"):title;
    }
    private void listing(String kind){
        page(links(kind)?"Коллекция роликов":"Шаблоны текста",this::home);
        button(body,links(kind)?"Добавить ролик":"Создать шаблон",true,()->edit(kind,null));
        EditText search=field("Поиск",filter,false,1);
        Button toggle=button(body,stars?"★ Только избранные":"☆ Все записи",false,()->{stars=!stars;listing(kind);});
        toggle.setContentDescription(stars?"Показать все записи":"Показать избранные");
        LinearLayout list=column(); body.addView(list);
        Runnable draw=()->{
            list.removeAllViews();
            try{
                String query=filter.trim().toLowerCase(Locale.ROOT);
                String[] terms=query.split("\\s+");
                for(JSONObject row:library.read()){
                    if(!kind.equals(row.optString("kind")) || (stars&&!row.optBoolean("starred")))continue;
                    String words=row.optString("title")+" "+row.optString("note")+" "+row.optString("value");
                    String searchable=words.toLowerCase(Locale.ROOT);
                    boolean matches=true;
                    for(String term:terms)if(!searchable.contains(term)){matches=false;break;}
                    if(!matches)continue;
                    Button item=button(list,(row.optBoolean("starred")?"★  ":"")+name(row),false,()->detail(kind,row));
                    item.setMaxLines(2);item.setEllipsize(android.text.TextUtils.TruncateAt.END);
                }
                if(list.getChildCount()==0)list.addView(label(stars||!query.isEmpty()?"Совпадений нет":"Здесь пока пусто",15,muted));
            }catch(JSONException err){tell(err.getMessage());}
        };
        search.addTextChangedListener(new TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){filter=s.toString();draw.run();}
            public void afterTextChanged(Editable s){}
        });draw.run();
    }
    private void edit(String kind,JSONObject old){
        Runnable cancel=()->{if(old==null)listing(kind);else detail(kind,old);};
        page(old==null?(links(kind)?"Новый ролик":"Новый шаблон"):"Редактирование",cancel);
        EditText title=field("Название",old==null?"":old.optString("title"),false,1);
        EditText value=field(links(kind)?"Ссылка TikTok":"Текст шаблона",old==null?"":old.optString("value"),!links(kind),links(kind)?17:1);
        EditText note=field("Заметка",old==null?"":old.optString("note"),true,1);
        button(body,"Сохранить",true,()->{
            try{
                JSONObject entry=WinterLibrary.record(old==null?UUID.randomUUID().toString():old.getString("id"),
                        kind,title.getText().toString(),value.getText().toString(),note.getText().toString(),
                        old!=null && old.optBoolean("starred"));
                library.put(entry);
                android.view.inputmethod.InputMethodManager keyboard=(android.view.inputmethod.InputMethodManager)activity.getSystemService(Context.INPUT_METHOD_SERVICE);
                keyboard.hideSoftInputFromWindow(value.getWindowToken(),0);
                if(old==null){filter="";stars=false;} listing(kind);
            }catch(JSONException invalid){tell(invalid.getMessage());}
        });
    }
    private void detail(String kind,JSONObject row){
        page(name(row),()->listing(kind));
        TextView text=label(row.optString("value"),16,ink);text.setTextIsSelectable(true);body.addView(text);
        if(!row.optString("note").isEmpty())hint(row.optString("note"));
        String value=row.optString("value");
        if(links(kind))button(body,"Открыть ролик",true,()->{
            Intent video=new Intent(Intent.ACTION_VIEW,Uri.parse(value));
            try{activity.startActivity(new Intent(video).setPackage(activity.getPackageName()));}
            catch(ActivityNotFoundException e){launch(video);}
        });
        button(body,links(kind)?"Копировать ссылку":"Копировать текст",!links(kind),()->copy(value));
        button(body,"Поделиться",false,()->share(value));
        button(body,row.optBoolean("starred")?"Убрать из избранного":"В избранное",false,()->{
            try{JSONObject changed=new JSONObject(row.toString()).put("starred",!row.optBoolean("starred"));
                library.put(changed);detail(kind,changed);}catch(JSONException e){tell(e.getMessage());}
        });
        button(body,"Изменить",false,()->edit(kind,row));
        button(body,"Удалить",false,()->new AlertDialog.Builder(activity).setMessage("Удалить запись «"+name(row)+"»?")
                .setNegativeButton("Отмена",null).setPositiveButton("Удалить",(d,w)->{
                    try{library.remove(row.getString("id"));listing(kind);}catch(JSONException e){tell(e.getMessage());}
                }).show());
    }
    private void copy(String value){
        ClipboardManager cb=(ClipboardManager)activity.getSystemService(Context.CLIPBOARD_SERVICE);
        cb.setPrimaryClip(ClipData.newPlainText("WinterT",value));tell("Скопировано");
    }
    private void launch(Intent intent){
        try{activity.startActivity(intent);}catch(ActivityNotFoundException e){tell("Подходящее приложение не найдено");}
    }
    private void share(String value){
        Intent i=new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT,value);
        launch(Intent.createChooser(i,"Поделиться"));
    }
    private void cleanPage(){
        page("Очистить ссылку",this::home);
        EditText entry=field("Ссылка TikTok","",false,17);
        hint("Убирает метки пересылки и рекламы. Короткая ссылка останется короткой.");
        button(body,"Очистить",true,()->{
            String clean=WinterLibrary.clean(entry.getText().toString());
            if(clean==null){entry.setError("Вставь HTTPS-ссылку на TikTok");return;}
            page("Чистая ссылка",this::cleanPage); TextView v=label(clean,16,ink);v.setTextIsSelectable(true);body.addView(v);
            button(body,"Копировать ссылку",true,()->copy(clean));button(body,"Поделиться",false,()->share(clean));
        });
    }
    private void tell(String text){Toast.makeText(activity,text,Toast.LENGTH_SHORT).show();}
    static void resumed(Activity activity){
        foreground=new WeakReference<>(activity);checkTimer();
    }
    static void paused(Activity activity){
        if(foreground.get()==activity){foreground.clear();handler.removeCallbacks(alarm);}
    }
    private static void checkTimer(){
        handler.removeCallbacks(alarm);
        Activity a=foreground.get();
        if(a==null||a.isFinishing()||a.isDestroyed())return;
        android.content.SharedPreferences prefs=new WinterLibrary(a).prefs;
        long deadline=prefs.getLong("breakAt",0);
        if(deadline<=0)return;
        long remaining=deadline-System.currentTimeMillis();
        if(remaining>0){handler.postDelayed(alarm,Math.min(remaining,60*MINUTE));return;}
        prefs.edit().remove("breakAt").apply();
        new AlertDialog.Builder(a).setTitle("Пора сделать перерыв").setMessage("Таймер WinterT закончился.")
                .setPositiveButton("Готово",null).show();
    }
    private void timer(){
        page("Напоминание о перерыве",this::home);
        long deadline=library.prefs.getLong("breakAt",0);
        if(deadline>System.currentTimeMillis()){
            String time=android.text.format.DateFormat.getTimeFormat(activity).format(new java.util.Date(deadline));
            hint("Напоминание установлено на "+time);
            button(body,"Отменить напоминание",true,()->{library.prefs.edit().remove("breakAt").apply();checkTimer();timer();});
        }else hint("Выбери время. Если WinterT свёрнут, напоминание появится при возвращении.");
        EditText value=field("Минуты (1–240)","20",false,android.text.InputType.TYPE_CLASS_NUMBER);
        button(body,"Запустить таймер",true,()->{
            int mins;
            try{mins=Integer.parseInt(value.getText().toString());}catch(NumberFormatException e){mins=0;}
            if(mins<1||mins>240){value.setError("От 1 до 240 минут");return;}
            library.prefs.edit().putLong("breakAt",System.currentTimeMillis()+mins*MINUTE).apply();resumed(activity);timer();
        });
    }
    private void backup(){
        page("Резервная копия",this::home);
        hint("Ролики, избранное, заметки и шаблоны сохраняются в JSON. При импорте добавляются новые записи.");
        button(body,"Экспорт в файл",true,()->picker(true));button(body,"Импорт из файла",false,()->picker(false));
    }
    private void picker(boolean write){
        Intent i=new Intent(write?Intent.ACTION_CREATE_DOCUMENT:Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType(write?"application/json":"*/*");
        if(write)i.putExtra(Intent.EXTRA_TITLE,"WinterT-collection.json");
        try{activity.startActivityForResult(i,write?EXPORT:IMPORT);}
        catch(ActivityNotFoundException e){tell("Файловый менеджер недоступен");}
    }
    static boolean result(Activity a,int request,int result,Intent data){
        if(request!=EXPORT && request!=IMPORT)return false;
        if(result!=Activity.RESULT_OK || data==null || data.getData()==null)return true;
        Uri uri=data.getData(); WinterLibrary store=new WinterLibrary(a);
        boolean writing=request==EXPORT;
        final String snapshot;
        try{snapshot=writing?store.exportJson():null;}
        catch(JSONException invalid){Toast.makeText(a,"Не удалось прочитать коллекцию",Toast.LENGTH_LONG).show();return true;}
        Context context=a.getApplicationContext();
        new Thread(()->{
            try{
                if(writing){
                    try(OutputStream output=context.getContentResolver().openOutputStream(uri,"wt")){
                        if(output==null)throw new java.io.IOException();
                        output.write(snapshot.getBytes(StandardCharsets.UTF_8));
                    }
                    message(context,"Копия сохранена");
                }else{
                    ByteArrayOutputStream bytes=new ByteArrayOutputStream();
                    try(InputStream in=context.getContentResolver().openInputStream(uri)){
                        if(in==null)throw new java.io.IOException();
                        byte[] buffer=new byte[8192];int count;
                        while((count=in.read(buffer))!=-1){
                            if(bytes.size()+count>32*1024*1024)throw new java.io.IOException();
                            bytes.write(buffer,0,count);
                        }
                    }
                    String content=bytes.toString("UTF-8");
                    handler.post(()->{try{message(context,"Добавлено записей: "+store.merge(content));}
                        catch(JSONException e){message(context,"Копия не принята: "+e.getMessage());}});
                }
            }catch(Exception e){message(context,"Не удалось "+(writing?"записать":"прочитать")+" файл");}
        },"WinterT-library").start();
        return true;
    }
    private static void message(Context context,String msg){
        handler.post(()->Toast.makeText(context,msg,Toast.LENGTH_LONG).show());
    }
}
