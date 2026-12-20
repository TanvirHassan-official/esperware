package org.esperware.ghidramcp;

import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.listing.Program;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.util.task.TaskMonitor;
import java.util.LinkedHashSet;
import java.util.Set;

/** Call edges as compiled code has them: a jump to another function's entry (a tail call) is a call too. */
final class CallEdges {
    private CallEdges() {}

    /** The function that a jump from {@code from} tail-calls, or null if the reference is not a tail call. */
    static Function tailCallee(Program p, Function from, Reference r) {
        if (!r.getReferenceType().isJump()) return null;
        Address to = r.getToAddress();
        Function callee = p.getFunctionManager().getFunctionAt(to);
        if (callee == null || from.getBody().contains(to)) return null;
        // An import thunk's jump is the import itself, not a call that it makes.
        return from.isThunk() && callee.isExternal() ? null : callee;
    }

    static Set<Function> callees(Program p, Function fn) {
        Set<Function> out = new LinkedHashSet<>(fn.getCalledFunctions(TaskMonitor.DUMMY));
        InstructionIterator it = p.getListing().getInstructions(fn.getBody(), true);
        while (it.hasNext()) {
            for (Reference r : p.getReferenceManager().getReferencesFrom(it.next().getAddress())) {
                Function callee = tailCallee(p, fn, r);
                if (callee != null) out.add(callee);
            }
        }
        return out;
    }

    static Set<Function> callers(Program p, Function fn) {
        Set<Function> out = new LinkedHashSet<>(fn.getCallingFunctions(TaskMonitor.DUMMY));
        ReferenceIterator refs = p.getReferenceManager().getReferencesTo(fn.getEntryPoint());
        while (refs.hasNext()) {
            Reference r = refs.next();
            Function from = p.getFunctionManager().getFunctionContaining(r.getFromAddress());
            if (from != null && fn.equals(tailCallee(p, from, r))) out.add(from);
        }
        return out;
    }
}
