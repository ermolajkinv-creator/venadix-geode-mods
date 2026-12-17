// SPDX-License-Identifier: GPL-3.0-or-later
package dev.iwinter.panel;

import android.os.Binder;
import android.os.IBinder;
import android.os.Parcel;
import android.os.RemoteException;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;

/**
 * Bound only through Shizuku. A single fixed action on the caller's Android profile.
 * The binder never accepts commands, file names, package names or a target profile.
 * The same pipeline can run directly from an authorized adb shell.
 */
public final class WinterBridge extends Binder {
    static final String DESCRIPTOR="dev.iwinter.panel.CopyPhone";
    static final int COPY=IBinder.FIRST_CALL_TRANSACTION;
    static String command(int user) {
        return "u="+user+"; p=$(pm path --user $u dev.iwinter.panel | sed -n '1s/^package://p'); "
            + "test -n \"$p\" || exit 1; h=\"${p%/*}/lib/arm64/libwintercopy.so\"; "
            + "test -x \"$h\" || { echo 'Missing iWinter arm64 helper'; exit 1; }; "
            + "run-as dev.idroid.panel --user $u sh -c 'test -f files/root/sbin/launchd' || "
            + "{ echo 'iDroid iPhone not found or run-as unavailable'; exit 1; }; "
            + "run-as dev.iwinter.panel --user $u sh -c 'test -d files && test ! -e files/root' || exit 1; "
            + "am force-stop --user $u dev.idroid.panel || exit 1; "
            + "run-as dev.idroid.panel --user $u \"$h\" send | run-as dev.iwinter.panel --user $u \"$h\" receive";
    }

    @Override protected boolean onTransact(int code,Parcel input,Parcel reply,int flags) throws RemoteException {
        if(code==16777115) { System.exit(0); return true; } // Shizuku user service destruction
        if(code!=COPY) return super.onTransact(code,input,reply,flags);
        input.enforceInterface(DESCRIPTOR);
        int user=Binder.getCallingUid()/100000;
        String error="";
        try {
            Process p=new ProcessBuilder("/system/bin/sh","-c",command(user)).redirectErrorStream(true).start();
            ByteArrayOutputStream out=new ByteArrayOutputStream();
            try(InputStream in=p.getInputStream()){
                byte[] b=new byte[512];int n;
                while((n=in.read(b))!=-1) if(out.size()<2048) out.write(b,0,n);
            }
            int rc=p.waitFor();
            if(rc!=0) error="("+rc+") "+new String(out.toByteArray(),StandardCharsets.UTF_8).trim();
        }catch(Exception e){error=e.toString();}
        reply.writeNoException();
        reply.writeString(error);
        return true;
    }

    static String copy(IBinder service) throws RemoteException {
        Parcel in=Parcel.obtain(),out=Parcel.obtain();
        try {
            in.writeInterfaceToken(DESCRIPTOR);
            if(!service.transact(COPY,in,out,0)) throw new RemoteException("no transfer service");
            out.readException();return out.readString();
        } finally {in.recycle();out.recycle();}
    }
}
