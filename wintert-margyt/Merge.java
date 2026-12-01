import java.io.*;
import java.util.*;
import org.jf.dexlib2.*;
import org.jf.dexlib2.iface.ClassDef;

import org.jf.dexlib2.iface.instruction.*;
import org.jf.dexlib2.iface.reference.StringReference;
import org.jf.dexlib2.immutable.instruction.*;
import org.jf.dexlib2.immutable.reference.ImmutableStringReference;
import org.jf.dexlib2.rewriter.*;
import java.nio.charset.StandardCharsets;
import org.jf.dexlib2.writer.pool.DexPool;
import org.jf.dexlib2.writer.io.FileDataStore;

public final class Merge {
    static boolean replaced(String type) {
        for (String name : new String[]{"Plugins", "SettingsActivity", "SettingsRow", "Updater", "WinterTools", "WinterLibrary"}) {
            String prefix = "Lcat/narezany/margyt/" + name;
            if (type.equals(prefix + ";") || type.startsWith(prefix + "$")) return true;
        }
        return false;
    }
    // Change only display literals on this reviewed list. DEX type names,
    // settings keys, linked projects and attribution have independent identities.
    static DexRewriter displayLabels(Map<String,String> labels) {
        return new DexRewriter(new RewriterModule() {
            @Override public Rewriter<Instruction> getInstructionRewriter(Rewriters rewriters) {
                return new InstructionRewriter(rewriters) {
                    @Override public Instruction rewrite(Instruction insn) {
                        Opcode op = insn.getOpcode();
                        if (op == Opcode.CONST_STRING || op == Opcode.CONST_STRING_JUMBO) {
                            String before = ((StringReference)((ReferenceInstruction)insn).getReference()).getString();
                            String after = labels.get(before);
                            if (after != null) {
                                int register = ((OneRegisterInstruction)insn).getRegisterA();
                                ImmutableStringReference ref = new ImmutableStringReference(after);
                                return op == Opcode.CONST_STRING ? new ImmutableInstruction21c(op,register,ref)
                                        : new ImmutableInstruction31c(op,register,ref);
                            }
                        }
                        return super.rewrite(insn);
                    }
                };
            }
        });
    }
    static String readString(DataInputStream in) throws IOException {
        return new String(in.readNBytes(in.readInt()),StandardCharsets.UTF_8);
    }
    private static boolean uiUsesBareName(String type) {
        String outer = type.substring(type.lastIndexOf('/') + 1).split("[$;]", 2)[0];
        return Set.of("SettingsRow", "SettingsActivity", "SettingsArt", "SheetDialog",
                "Popup", "AppLock", "DateInfo", "ProfileMd3").contains(outer);
    }
    public static void main(String[] args) throws Exception {
        Opcodes api = Opcodes.forApi(23);
        Map<String,String> labels = new HashMap<>();
        try (DataInputStream in = new DataInputStream(new FileInputStream(args[3]))) {
            while (in.available() != 0) labels.put(readString(in),readString(in));
        }
        Rewriter<ClassDef> brandUI = displayLabels(labels).getClassDefRewriter();
        Map<String,String> phrases = new HashMap<>(labels);
        phrases.remove("MargyT"); // Also a gallery folder, an HTTP identifier and an author's banner.
        Rewriter<ClassDef> brandPhrases = displayLabels(phrases).getClassDefRewriter();
        DexPool pool = new DexPool(api);
        Set<String> kept = new HashSet<>();
        for (ClassDef c : DexFileFactory.loadDexFile(args[0], api).getClasses()) {
            if (!replaced(c.getType())) {
                kept.add(c.getType());
                pool.internClass((uiUsesBareName(c.getType()) ? brandUI : brandPhrases).rewrite(c));
            }
        }
        Set<String> outer = new HashSet<>();
        for (ClassDef c : DexFileFactory.loadDexFile(args[1], api).getClasses()) {
            if (kept.contains(c.getType())) continue;
            if (replaced(c.getType()) && !c.getType().contains("$")) outer.add(c.getType());
            pool.internClass((uiUsesBareName(c.getType()) ? brandUI : brandPhrases).rewrite(c));
        }
        if (outer.size() != 6) throw new IOException("Missing replacement classes");
        FileDataStore file = new FileDataStore(new File(args[2]));
        try {pool.writeTo(file);} finally {file.close();}
    }
}
