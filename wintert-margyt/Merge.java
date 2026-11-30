import java.io.*;
import java.util.*;
import org.jf.dexlib2.*;
import org.jf.dexlib2.iface.ClassDef;
import org.jf.dexlib2.writer.pool.DexPool;
import org.jf.dexlib2.writer.io.FileDataStore;

public final class Merge {
    static boolean replaced(String type) {
        for (String name : new String[]{"Plugins", "SettingsActivity", "SettingsRow"}) {
            String prefix = "Lcat/narezany/margyt/" + name;
            if (type.equals(prefix + ";") || type.startsWith(prefix + "$")) return true;
        }
        return false;
    }
    public static void main(String[] args) throws Exception {
        Opcodes api = Opcodes.forApi(23);
        DexPool pool = new DexPool(api);
        Set<String> kept = new HashSet<>();
        for (ClassDef c : DexFileFactory.loadDexFile(args[0], api).getClasses()) {
            if (!replaced(c.getType())) {
                kept.add(c.getType());
                pool.internClass(c);
            }
        }
        Set<String> outer = new HashSet<>();
        for (ClassDef c : DexFileFactory.loadDexFile(args[1], api).getClasses()) {
            if (kept.contains(c.getType())) continue;
            if (replaced(c.getType()) && !c.getType().contains("$")) outer.add(c.getType());
            pool.internClass(c);
        }
        if (outer.size() != 3) throw new IOException("Missing replacement classes");
        FileDataStore file = new FileDataStore(new File(args[2]));
        try {pool.writeTo(file);} finally {file.close();}
    }
}
