import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import java.io.*;
import java.nio.file.*;

public class DumpC2 extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        long lo = Long.decode(args[0]), hi = Long.decode(args[1]);
        String out = args[2], startsFile = args[3];
        for (String s : Files.readAllLines(Paths.get(startsFile))) {
            if (s.isBlank()) continue;
            Address a = toAddr(Long.decode(s.trim()));
            if (currentProgram.getFunctionManager().getFunctionAt(a) == null) {
                new DisassembleCommand(a, null, true).applyTo(currentProgram, monitor);
                createFunction(a, null);
            }
        }
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        PrintWriter pw = new PrintWriter(new FileWriter(out));
        FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
        int n = 0;
        while (it.hasNext()) {
            Function f = it.next();
            long a = f.getEntryPoint().getOffset();
            if (a < lo || a >= hi) continue;
            DecompileResults r = di.decompileFunction(f, 60, monitor);
            pw.println("// ===== " + f.getName() + " @ " + f.getEntryPoint() + " size " + f.getBody().getNumAddresses());
            if (r.decompileCompleted()) pw.println(r.getDecompiledFunction().getC());
            else pw.println("// decompile failed: " + r.getErrorMessage());
            n++;
        }
        pw.close();
        println("dumped " + n);
    }
}
