// Exportiert pro Funktion: Adresse, Größe, referenzierte Strings, Aufrufe und den Decompiler-Output.
// Aufruf: analyzeHeadless <projdir> <name> -import <bin> -postScript ExportFunctions.java <out.txt>
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.Reference;
import java.io.PrintWriter;
import java.util.*;

public class ExportFunctions extends GhidraScript {
    @Override
    public void run() throws Exception {
        String out = getScriptArgs()[0];
        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        Listing listing = currentProgram.getListing();
        try (PrintWriter w = new PrintWriter(out, "UTF-8")) {
            for (Function f : listing.getFunctions(true)) {
                if (monitor.isCancelled()) break;
                Set<String> strings = new TreeSet<>();
                Set<String> calls = new TreeSet<>();
                for (Instruction ins : listing.getInstructions(f.getBody(), true)) {
                    for (Reference r : ins.getReferencesFrom()) {
                        Address to = r.getToAddress();
                        if (r.getReferenceType().isCall()) {
                            Function c = getFunctionAt(to);
                            calls.add(c != null ? c.getName() : to.toString());
                            continue;
                        }
                        Data d = listing.getDataAt(to);
                        if (d != null && d.hasStringValue()) {
                            String s = StringDataInstance.getStringDataInstance(d).getStringValue();
                            if (s != null) strings.add(s.replace("\n", "\n").replace("\r", "\r"));
                        }
                    }
                }
                w.println("=== FUNC " + f.getEntryPoint() + " " + f.getName() + " size=" + f.getBody().getNumAddresses());
                for (String s : strings) w.println("STR " + s);
                for (String c : calls) w.println("CALL " + c);
                DecompileResults res = dec.decompileFunction(f, 60, monitor);
                if (res != null && res.decompileCompleted()) {
                    w.println("--- C");
                    w.println(res.getDecompiledFunction().getC());
                }
            }
        }
        dec.dispose();
    }
}
