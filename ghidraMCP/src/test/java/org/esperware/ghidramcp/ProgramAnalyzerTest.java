package org.esperware.ghidramcp;

import static org.junit.jupiter.api.Assertions.*;

import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

class ProgramAnalyzerTest {
    @Test
    void externalAssetsFingerprintIsDeterministicOrderIndependentAndContentSensitive(@TempDir Path tmp) throws Exception {
        Path gdtA = Files.writeString(tmp.resolve("a.gdt"), "gdt-a-v1", StandardCharsets.UTF_8);
        Path gdtB = Files.writeString(tmp.resolve("b.gdt"), "gdt-b-v1", StandardCharsets.UTF_8);
        Path fidb = Files.writeString(tmp.resolve("libc.fidb"), "fidb-v1", StandardCharsets.UTF_8);
        Path lib1 = Files.createDirectories(tmp.resolve("lib1"));
        Path lib2 = Files.createDirectories(tmp.resolve("lib2"));

        String emptyFp = ProgramAnalyzer.ExternalAssets.empty().fingerprint();
        assertEquals(64, emptyFp.length());
        assertEquals(emptyFp, new ProgramAnalyzer.ExternalAssets(List.of(), List.of(), List.of()).fingerprint());

        var one = new ProgramAnalyzer.ExternalAssets(List.of(gdtA, gdtB), List.of(fidb), List.of(lib1, lib2));
        var reordered = new ProgramAnalyzer.ExternalAssets(List.of(gdtB, gdtA), List.of(fidb), List.of(lib2, lib1));
        String initialFp = one.fingerprint();
        assertEquals(initialFp, reordered.fingerprint());
        assertNotEquals(emptyFp, initialFp);

        Files.writeString(gdtA, "gdt-a-v2", StandardCharsets.UTF_8);
        assertNotEquals(initialFp, reordered.fingerprint());
        String afterGdtEdit = reordered.fingerprint();

        Files.writeString(fidb, "fidb-v2", StandardCharsets.UTF_8);
        assertNotEquals(afterGdtEdit, reordered.fingerprint());

        var extraLib = new ProgramAnalyzer.ExternalAssets(
                List.of(gdtA, gdtB), List.of(fidb), List.of(lib1, lib2, Files.createDirectories(tmp.resolve("lib3"))));
        assertNotEquals(reordered.fingerprint(), extraLib.fingerprint());
    }

    @Test
    void launcherConfigParsesExternalAssetFlagsAndRejectsMissingPaths(@TempDir Path tmp) throws Exception {
        Path work = tmp.resolve("work");
        Path gdt = Files.writeString(tmp.resolve("types.gdt"), "gdt", StandardCharsets.UTF_8);
        Path fidb = Files.writeString(tmp.resolve("glibc.fidb"), "fidb", StandardCharsets.UTF_8);
        Path libDir = Files.createDirectories(tmp.resolve("sysroot-lib"));

        Object cfg = parseConfig(new String[] {
            "--work-dir", work.toString(),
            "--gdt", gdt.toString(),
            "--fidb", fidb.toString(),
            "--library-path", libDir.toString()
        });
        Method assetsMethod = cfg.getClass().getDeclaredMethod("assets");
        ProgramAnalyzer.ExternalAssets assets = (ProgramAnalyzer.ExternalAssets) assetsMethod.invoke(cfg);
        assertEquals(List.of(gdt.toAbsolutePath().normalize()), assets.gdtFiles());
        assertEquals(List.of(fidb.toAbsolutePath().normalize()), assets.fidbFiles());
        assertEquals(List.of(libDir.toAbsolutePath().normalize()), assets.libraryPaths());

        IllegalArgumentException missingGdt = assertThrows(IllegalArgumentException.class, () -> parseConfig(new String[] {
            "--work-dir", work.toString(),
            "--gdt", tmp.resolve("missing.gdt").toString()
        }));
        assertTrue(missingGdt.getMessage().contains("GDT archive"), missingGdt.getMessage());

        IllegalArgumentException missingFidb = assertThrows(IllegalArgumentException.class, () -> parseConfig(new String[] {
            "--work-dir", work.toString(),
            "--fidb", tmp.resolve("missing.fidb").toString()
        }));
        assertTrue(missingFidb.getMessage().contains("FIDB database"), missingFidb.getMessage());

        IllegalArgumentException missingLib = assertThrows(IllegalArgumentException.class, () -> parseConfig(new String[] {
            "--work-dir", work.toString(),
            "--library-path", gdt.toString()
        }));
        assertTrue(missingLib.getMessage().contains("Library search directory"), missingLib.getMessage());
    }

    private static Object parseConfig(String[] args) throws Exception {
        // Reflect so test compilation does not pull GhidraLaunchable onto testCompileClasspath.
        Class<?> cfgClass = Class.forName("org.esperware.ghidramcp.GhidraMcpLauncher$Config");
        Method parse = cfgClass.getDeclaredMethod("parse", String[].class);
        try {
            return parse.invoke(null, (Object) args);
        } catch (InvocationTargetException ex) {
            if (ex.getCause() instanceof RuntimeException re) throw re;
            if (ex.getCause() instanceof Error err) throw err;
            throw ex;
        }
    }
}
