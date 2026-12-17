// SPDX-License-Identifier: GPL-3.0-or-later
package dev.iwinter.panel;

import android.app.Activity;
import android.content.*;
import android.net.Uri;
import android.widget.LinearLayout;
import android.widget.Toast;
import java.util.ArrayList;
import java.util.Locale;
import java.util.Map;

/** Personal IPA library. Keep only the document grants chosen by the user, never a second IPA. */
final class WinterShelf {
    private static final int ADD=0x5749;
    private static final int READ=Intent.FLAG_GRANT_READ_URI_PERMISSION;
    private static SharedPreferences prefs(Context c){ return c.getSharedPreferences("winter-ipa",0); }

    static void show(Activity a, Ui ui, LinearLayout body, Runnable refresh) {
        LinearLayout group=ui.card(body,a.getString(R.string.winter_shelf));
        ui.row(group,a.getString(R.string.winter_add),a.getString(R.string.winter_library_hint),v->{
            Intent pick=new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*")
                    .addCategory(Intent.CATEGORY_OPENABLE).putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true)
                    .addFlags(READ|Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
            try{a.startActivityForResult(pick,ADD);}
            catch(ActivityNotFoundException e){Toast.makeText(a,R.string.ipa_no_picker,Toast.LENGTH_LONG).show();}
        });
        ArrayList<Map.Entry<String,?>> all=new ArrayList<>(prefs(a).getAll().entrySet());
        all.sort((l,r)->l.getValue().toString().compareToIgnoreCase(r.getValue().toString()));
        for(Map.Entry<String,?> entry:all){
            Uri uri=Uri.parse(entry.getKey());
            String name=entry.getValue().toString();
            ui.row(group,name,null,v->Dialogs.builder(a).setTitle(name)
                    .setMessage(R.string.winter_install_hint)
                    .setNegativeButton(android.R.string.cancel,null)
                    .setNeutralButton(R.string.winter_forget,(d,i)->{
                        prefs(a).edit().remove(entry.getKey()).apply();
                        try{a.getContentResolver().releasePersistableUriPermission(uri,READ);}
                        catch(SecurityException ignored){}
                        refresh.run();
                    })
                    .setPositiveButton(R.string.winter_install,(d,i)->InstallActivity.openSaved(a,uri)).show());
        }
    }

    static void picked(Activity a,int request,int result,Intent data,Runnable refresh){
        if(request!=ADD||result!=Activity.RESULT_OK||data==null)return;
        ArrayList<Uri> uris=new ArrayList<>();
        ClipData clip=data.getClipData();
        if(clip!=null)for(int i=0;i<clip.getItemCount();i++)uris.add(clip.getItemAt(i).getUri());
        else uris.add(data.getData());
        Context c=a.getApplicationContext();
        new Thread(()->{
            int skipped=0;
            for(Uri uri:uris)try{
                if(uri==null||!"content".equals(uri.getScheme())){skipped++;continue;}
                String name=Installer.displayName(c,uri);
                if(name==null || !(name.toLowerCase(Locale.ROOT).endsWith(".ipa")
                        || name.toLowerCase(Locale.ROOT).endsWith(".tipa"))){skipped++;continue;}
                c.getContentResolver().takePersistableUriPermission(uri,READ);
                prefs(c).edit().putString(uri.toString(),name).apply();
            }catch(RuntimeException e){skipped++;}
            boolean failed=skipped>0;
            a.runOnUiThread(()->{
                if(a.isDestroyed()||a.isFinishing())return;
                if(failed)Toast.makeText(a,R.string.winter_skipped,Toast.LENGTH_LONG).show();
                refresh.run();
            });
        },"winter-library").start();
    }
}
