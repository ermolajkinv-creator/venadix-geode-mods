// SPDX-License-Identifier: GPL-3.0-or-later
package dev.iwinter.panel;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.graphics.Typeface;
import android.os.Bundle;
import android.text.InputType;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.widget.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.util.*;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** A read-only guest file browser and a small file console, never an Android shell. */
public final class WinterFiles extends Activity {
    private static final int EXPORT=103, PAGE=48;
    private final ExecutorService worker=Executors.newSingleThreadExecutor();
    private File root, cwd, selection;
    private String pending;
    private Ui ui;
    private TextView path,output;
    private LinearLayout items;
    private ScrollView scroll;
    private EditText prompt;
    private Button export;
    private int ticket;
    @Override protected void attachBaseContext(Context base){
        super.attachBaseContext(AppLanguage.wrap(ThemePrefs.wrap(base)));
    }
    @Override protected void onCreate(Bundle b){
        super.onCreate(b);
        root=cwd=new File(Device.PHONE.home(this),"root");
        if(!Device.PHONE.installed(this)||Device.current(this)!=Device.PHONE){finish();return;}
        if(b!=null)pending=b.getString("pending");
        ui=new Ui(this);
        LinearLayout outer=new LinearLayout(this);
        outer.setOrientation(LinearLayout.VERTICAL);outer.setBackgroundColor(ui.bg);
        int p=ui.dp(16);outer.setPadding(p,p,p,p);
        LinearLayout bar=new LinearLayout(this);outer.addView(bar);
        ui.flat(ui.button(bar,getString(R.string.back),v->finish()));
        ui.button(bar,getString(R.string.winter_home),v->execute("cd /"));
        path=ui.label(outer,"/",17,ui.accent);path.setTypeface(Typeface.MONOSPACE);
        path.setSingleLine(true);path.setEllipsize(android.text.TextUtils.TruncateAt.START);
        scroll=new ScrollView(this);
        outer.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        LinearLayout body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(body);ui.column(body);
        output=ui.text(body,"",14,ui.textPrimary,ui.dp(12));
        output.setTypeface(Typeface.MONOSPACE);output.setTextIsSelectable(true);
        export=ui.button(body,getString(R.string.winter_export),v->{
            if(selection==null)return;
            pending=relative(selection);
            startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT).setType("application/octet-stream")
                    .addCategory(Intent.CATEGORY_OPENABLE).putExtra(Intent.EXTRA_TITLE,selection.getName()),EXPORT);
        });
        export.setVisibility(View.GONE);
        items=new LinearLayout(this);items.setOrientation(LinearLayout.VERTICAL);body.addView(items);
        ui.button(body,getString(R.string.winter_packages),v->execute("packages"));
        ui.paragraph(body,getText(R.string.winter_shellhelp));
        LinearLayout line=new LinearLayout(this);outer.addView(line);
        prompt=new EditText(this);prompt.setHint(R.string.winter_shell);prompt.setSingleLine();
        prompt.setTextColor(ui.textPrimary);prompt.setHintTextColor(ui.textSecondary);
        prompt.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        prompt.setImeOptions(EditorInfo.IME_ACTION_GO);
        line.addView(prompt,new LinearLayout.LayoutParams(0,-2,1));
        ui.button(line,getString(R.string.winter_run),v->runInput());
        prompt.setOnEditorActionListener((v,a,e)->{if(a==EditorInfo.IME_ACTION_GO){runInput();return true;}return false;});
        setContentView(outer);ImmersiveMode.attach(this,outer);execute("cd /");
    }
    private void runInput(){String cmd=prompt.getText().toString();prompt.setText("");execute(cmd);}
    private String relative(File f){
        return f.equals(root)?"/":f.getAbsolutePath().substring(root.getAbsolutePath().length());
    }
    private File resolve(File here,String arg) throws IOException {
        String rel=arg.startsWith("/")?arg.substring(1):relative(here).substring(1)+"/"+arg;
        while(rel.startsWith("/"))rel=rel.substring(1);
        File f=IosFileTree.inside(root,rel,arg).getCanonicalFile();
        if(!f.exists() || !root.getAbsoluteFile().equals(root.getCanonicalFile()))throw new IOException("Unavailable: "+arg);
        return f;
    }
    private InputStream open(File f) throws IOException {
        if(!Files.isRegularFile(f.toPath(),LinkOption.NOFOLLOW_LINKS))throw new IOException("Not a regular file");
        IosFileTree.inside(root,relative(f).substring(1),f.getName());
        return Files.newInputStream(f.toPath(),LinkOption.NOFOLLOW_LINKS);
    }
    private String preview(File f) throws IOException {
        byte[] b=new byte[32768];int used=0;
        try(InputStream in=open(f)) {
            int n;
            while(used<b.length && (n=in.read(b,used,b.length-used))>0)used+=n;
        }
        for(int i=0;i<used;i++)if(b[i]==0)return getString(R.string.winter_binary,Setup.bytes(f.length()));
        return new String(b,0,used,StandardCharsets.UTF_8)+(used<f.length()?"\n…":"");
    }
    private String packages() throws IOException {
        File database=resolve(root,"/private/var/jb/Library/dpkg/status");
        StringBuilder text=new StringBuilder();String name="",version="";boolean installed=false;
        try(BufferedReader in=new BufferedReader(new InputStreamReader(open(database),StandardCharsets.UTF_8))){
            for(String line;(line=in.readLine())!=null;){
                if(line.startsWith("Package: "))name=line.substring(9);
                if(line.startsWith("Version: "))version=line.substring(9);
                if(line.startsWith("Status: "))installed=line.endsWith(" ok installed");
                if(line.isEmpty()){
                    if(installed)text.append(name).append("  ").append(version).append('\n');
                    name=version="";installed=false;
                    if(text.length()>48000){text.append("…");break;}
                }
            }
        }
        if(installed)text.append(name).append("  ").append(version);
        return text.length()==0?"—":text.toString();
    }
    private void execute(String command){
        final File here=cwd;
        final int request=++ticket;
        String[] parts=command.trim().split("\\s+",2);
        String cmd=parts[0],arg=parts.length>1?parts[1]:"";
        worker.execute(()->{
            File folder=here,file=null;List<File> files=null;String text;
            try {
                switch(cmd){
                    case "clear":text="";break;
                    case "pwd":text=relative(here);break;
                    case "df":text=Setup.bytes(root.getUsableSpace())+" / "+Setup.bytes(root.getTotalSpace());break;
                    case "packages":text=packages();break;
                    case "ls":case "cd":{
                        folder=resolve(here,cmd.equals("cd")&&arg.isEmpty()?"/":arg);
                        if(!folder.isDirectory())throw new IOException("Not a directory");
                        files=IosFileTree.listChildren(root,relative(folder).substring(1),arg);
                        files.sort(Comparator.comparing(File::getName,String.CASE_INSENSITIVE_ORDER));
                        text=files.isEmpty()?getString(R.string.winter_empty):"";
                        break;
                    }
                    case "cat":case "stat":{
                        File f=resolve(here,arg);
                        if(f.isFile())file=f;
                        text=relative(f)+"\n"+Setup.bytes(f.length())+" · "+new Date(f.lastModified());
                        if(cmd.equals("cat"))text+="\n\n"+preview(f);
                        break;
                    }
                    default:text=getString(R.string.winter_shellhelp);
                }
            }catch(Exception e){text=e.getMessage();folder=here;file=null;files=null;}
            final File next=folder,chosen=file;final List<File> entries=files;final String result=text;
            runOnUiThread(()->{
                if(request!=ticket||isDestroyed()||isFinishing())return;
                cwd=next;selection=chosen;path.setText(relative(cwd));
                output.setText(result);export.setVisibility(chosen==null?View.GONE:View.VISIBLE);
                items.removeAllViews();
                LinearLayout list=ui.card(items,null);
                if(entries==null)ui.row(list,"↩  "+relative(cwd),null,v->execute("ls"));
                else {
                    if(!cwd.equals(root))ui.row(list,"↑  ..",null,v->execute("cd .."));
                    page(list,entries,0);
                }
                scroll.scrollTo(0,0);
            });
        });
    }
    private void page(LinearLayout list,List<File> entries,int start){
        int end=Math.min(start+PAGE,entries.size());
        for(int i=start;i<end;i++){
            File f=entries.get(i);boolean dir=f.isDirectory();
            ui.row(list,f.getName()+(dir?"/":""),dir?null:Setup.bytes(f.length()),
                    v->execute((dir?"cd ":"cat ")+relative(f)));
        }
        if(end<entries.size()){
            Button more=ui.button(items,getString(R.string.winter_more),null);
            more.setOnClickListener(v->{items.removeView(more);page(list,entries,end);});
        }
    }
    @Override protected void onSaveInstanceState(Bundle b){super.onSaveInstanceState(b);b.putString("pending",pending);}
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        if(request!=EXPORT||result!=RESULT_OK||data==null||data.getData()==null||pending==null)return;
        String source=pending;pending=null;
        worker.execute(()->{
            try(InputStream in=open(resolve(root,source));OutputStream out=getContentResolver().openOutputStream(data.getData(),"w")){
                byte[] b=new byte[65536];int n;while((n=in.read(b))!=-1)out.write(b,0,n);
            }catch(Exception e){runOnUiThread(()->Toast.makeText(this,e.toString(),Toast.LENGTH_LONG).show());return;}
            runOnUiThread(()->Toast.makeText(this,R.string.winter_saved,Toast.LENGTH_SHORT).show());
        });
    }
    @Override protected void onDestroy(){worker.shutdown();super.onDestroy();}
}
