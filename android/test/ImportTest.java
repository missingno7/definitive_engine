package definitive.android;

import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;
import java.util.zip.ZipOutputStream;

public final class ImportTest {
    private interface Attempt {
        void run() throws IOException;
    }

    private static void rejects(Attempt attempt, String message) throws IOException {
        try {
            attempt.run();
        } catch (IOException expected) {
            if (expected.getMessage().contains(message)) return;
            throw expected;
        }
        throw new AssertionError("The invalid import was accepted: " + message);
    }

    private static void check(DataFiles.Spec spec, Path source, Path output) throws IOException {
        byte[] bytes = Files.readAllBytes(source);
        File destination = output.resolve(spec.name).toFile();
        DataFiles.copy(spec, GameConfig.TREE ? spec.name : source.getFileName().toString(), () -> new FileInputStream(source.toFile()), destination);
        rejects(() -> DataFiles.copy(spec, "different-name", () -> new ByteArrayInputStream(bytes), destination),
                "Expected ");
        rejects(() -> DataFiles.copy(spec, spec.name, () -> new ByteArrayInputStream(new byte[0]), destination),
                "wrong size");
        long maximum = 0;
        for (long size : spec.sizes) maximum = Math.max(maximum, size);
        byte[] oversized = Arrays.copyOf(bytes, (int) maximum + 1);
        if (GameConfig.OTHER_EDITIONS) {
            DataFiles.copy(spec, spec.name, () -> new ByteArrayInputStream(oversized), destination);
            if (!Arrays.equals(oversized, Files.readAllBytes(destination.toPath())))
                throw new AssertionError("Another edition of " + spec.name + " was changed");
            DataFiles.copy(spec, spec.name, () -> new ByteArrayInputStream(bytes), destination);
            return;
        }
        rejects(() -> DataFiles.copy(spec, spec.name, () -> new ByteArrayInputStream(oversized), destination),
                "wrong size");
        byte[] damaged = bytes.clone();
        damaged[damaged.length / 2] ^= 1;
        rejects(() -> DataFiles.copy(spec, spec.name, () -> new ByteArrayInputStream(damaged), destination),
                "wrong checksum");
        if (!Arrays.equals(bytes, Files.readAllBytes(destination.toPath()))) {
            throw new AssertionError("Failed import replaced " + spec.name);
        }
        DataFiles.copy(spec, spec.name, () -> new ByteArrayInputStream(bytes), destination);
    }

    private static void checkZip(Path output) throws IOException {
        Path archive = output.resolve("synthetic-import.zip");
        try (ZipOutputStream zip = new ZipOutputStream(Files.newOutputStream(archive))) {
            for (String name : new String[]{"Game/Data/level.dat", "Game/RAY.LNG", "../escape", "/absolute"}) {
                zip.putNextEntry(new ZipEntry(name));
                zip.write(42);
                zip.closeEntry();
            }
        }
        try (ZipFile zip = new ZipFile(archive.toFile())) {
            Map<String, DataFiles.Source> entries = TreeImport.zipEntries(zip);
            DataFiles.Spec[] required = {new DataFiles.Spec("DATA/LEVEL.DAT", new long[]{1}, new String[]{"test"})};
            if (entries.size() != 2 || !TreeImport.plan(entries, required).root.equals("Game/"))
                throw new AssertionError("ZIP did not select the safe game tree.");
            try (var stream = entries.get("Game/Data/level.dat").open()) {
                if (stream.read() != 42) throw new AssertionError("ZIP file contents changed.");
            }
        }
    }

    private static void checkTree(Path source, Path output) throws IOException {
        Map<String, DataFiles.Source> entries = new LinkedHashMap<>();
        for (DataFiles.Spec spec : GameConfig.FILES) {
            Path original = source.resolve(spec.name);
            entries.put("Install/Game/" + spec.name.toLowerCase(java.util.Locale.ROOT),
                        () -> Files.newInputStream(original));
        }
        entries.put("Install/Game/../../../escape", () -> { throw new AssertionError("Unsafe path opened"); });
        for (String pattern : GameConfig.OPTIONAL_PARENT) {
            String name = pattern.replace("*", "optional");
            entries.put("Install/" + name, () -> new ByteArrayInputStream(new byte[]{42}));
        }
        int[] filesReported = {0};
        TreeImport.Progress progress = (name, current, total) -> {
            if (current != 0 && (current != ++filesReported[0] || total != GameConfig.FILES.length))
                throw new AssertionError("Wrong progress for " + name);
        };
        TreeImport.copy(entries, output.toFile(), progress);
        if (filesReported[0] != GameConfig.FILES.length) throw new AssertionError("Missing import progress.");
        if (!TreeImport.installed(output.toFile())) throw new AssertionError("Directory tree did not install.");
        for (DataFiles.Spec spec : GameConfig.FILES)
            if (Files.mismatch(source.resolve(spec.name), output.resolve(spec.name)) != -1)
                throw new AssertionError("Tree changed " + spec.name);
        for (String pattern : GameConfig.OPTIONAL_PARENT)
            if (Files.readAllBytes(output.resolve(pattern.replace("*", "optional")))[0] != 42)
                throw new AssertionError("Optional companion was lost.");
        DataFiles.Spec first = GameConfig.FILES[0];
        String key = "Install/Game/" + first.name.toLowerCase(java.util.Locale.ROOT);
        entries.remove(key);
        rejects(() -> TreeImport.copy(entries, output.toFile(), (name, current, total) -> {}), "Missing: " + first.name);
        entries.put(key, () -> new ByteArrayInputStream(new byte[]{0}));
        rejects(() -> TreeImport.copy(entries, output.toFile(), (name, current, total) -> {}), first.name + " has the wrong size.");
    }

    public static void main(String[] args) throws IOException {
        Path source = Path.of(args[0]);
        Path output = Path.of(args[1]);
        for (DataFiles.Spec spec : GameConfig.FILES) {
            check(spec, Files.isDirectory(source) ? source.resolve(spec.name) : source, output);
        }
        if (GameConfig.TREE) {
            checkTree(source, output.resolve("tree"));
            checkZip(output);
        }
        if (GameConfig.DECODER != null) {
            File converted = output.resolve("converted").toFile();
            try (FileInputStream input = new FileInputStream(output.resolve(GameConfig.FILES[0].name).toFile())) {
                GameConfig.DECODER.unpack(input, converted);
            }
            if (!GameConfig.DECODER.complete(converted)) throw new AssertionError("Conversion is incomplete.");
            rejects(() -> GameConfig.DECODER.unpack(new ByteArrayInputStream(new byte[]{0x4d, 0x5a}), converted),
                    "truncated");
            if (args.length > 2) {
                Path expected = Path.of(args[2]);
                try (var files = Files.walk(converted.toPath())) {
                    for (Path file : (Iterable<Path>) files.filter(Files::isRegularFile)::iterator) {
                        Path relative = converted.toPath().relativize(file);
                        Path reference = expected.resolve(relative);
                        if (!Files.isRegularFile(reference) || Files.mismatch(file, reference) != -1) {
                            throw new AssertionError("Decoded output differs: " + relative);
                        }
                    }
                }
            }
        }
        System.out.println("Passed import checks for " + GameConfig.FILES.length + " files.");
    }
}
