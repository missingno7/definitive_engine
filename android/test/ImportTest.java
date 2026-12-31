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
        boolean other = GameConfig.OTHER_EDITIONS;
        DataFiles.copy(spec, new DataFiles.Entry(spec.name, bytes.length, () -> Files.newInputStream(source)),
                       destination, other);
        rejects(() -> DataFiles.copy(spec, memory(spec.name, new byte[0]), destination, other), "Wrong size");
        long maximum = 0;
        for (long size : spec.sizes) maximum = Math.max(maximum, size);
        byte[] oversized = Arrays.copyOf(bytes, (int) maximum + 1);
        if (GameConfig.OTHER_EDITIONS) {
            DataFiles.copy(spec, memory(spec.name, oversized), destination, true);
            if (!Arrays.equals(oversized, Files.readAllBytes(destination.toPath())))
                throw new AssertionError("Another edition of " + spec.name + " was changed");
            DataFiles.copy(spec, memory(spec.name, bytes), destination, true);
            return;
        }
        rejects(() -> DataFiles.copy(spec, memory(spec.name, oversized), destination, false), "Wrong size");
        rejects(() -> DataFiles.copy(spec, memory(spec.name, Arrays.copyOf(bytes, bytes.length - 1)),
                                     destination, false), "Wrong size");
        byte[] damaged = bytes.clone();
        damaged[damaged.length / 2] ^= 1;
        rejects(() -> DataFiles.copy(spec, memory(spec.name, damaged), destination, false), "Wrong checksum");
        if (!Arrays.equals(bytes, Files.readAllBytes(destination.toPath()))) {
            throw new AssertionError("Failed import replaced " + spec.name);
        }
        DataFiles.copy(spec, memory("different-name", bytes), destination, false);
    }

    private static DataFiles.Entry memory(String path, byte[] bytes) {
        return new DataFiles.Entry(path, bytes.length, () -> new ByteArrayInputStream(bytes));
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
            Map<String, DataFiles.Entry> entries = TreeImport.zipEntries(zip);
            DataFiles.Spec[] required = {new DataFiles.Spec("DATA/LEVEL.DAT", new long[]{1},
                new String[]{"684888c0ebb17f374298b65ee2807526c066094c701bcc7ebbe1c1095f494fc1"})};
            if (entries.size() != 2 || !TreeImport.plan(entries, required, false).root.equals("Game/"))
                throw new AssertionError("ZIP did not select the safe game tree.");
            try (var stream = entries.get("Game/Data/level.dat").source.open()) {
                if (stream.read() != 42) throw new AssertionError("ZIP file contents changed.");
            }
        }
    }

    private static void checkTree(Path source, Path output) throws IOException {
        Map<String, DataFiles.Entry> entries = new LinkedHashMap<>();
        for (DataFiles.Spec spec : GameConfig.FILES) {
            Path original = original(source, spec);
            String path = "Install/Game/" + spec.name.toLowerCase(java.util.Locale.ROOT);
            entries.put(path, new DataFiles.Entry(path, Files.size(original), () -> Files.newInputStream(original)));
        }
        String unsafe = "Install/Game/../../../escape";
        entries.put(unsafe, new DataFiles.Entry(unsafe, -1, () -> { throw new AssertionError("Unsafe path opened"); }));
        for (String pattern : GameConfig.OPTIONAL_PARENT) {
            String name = pattern.replace("*", "optional");
            entries.put("Install/" + name, memory("Install/" + name, new byte[]{42}));
        }
        int[] filesReported = {0};
        TreeImport.Progress progress = (name, current, total) -> {
            if (current != 0 && (current != ++filesReported[0] || total != GameConfig.FILES.length))
                throw new AssertionError("Wrong progress for " + name);
        };
        TreeImport.Plan plan = TreeImport.plan(entries, GameConfig.FILES, GameConfig.OTHER_EDITIONS);
        TreeImport.copy(entries, plan, output.toFile(), progress);
        if (filesReported[0] != GameConfig.FILES.length) throw new AssertionError("Missing import progress.");
        if (!TreeImport.installed(output.toFile())) throw new AssertionError("Directory tree did not install.");
        for (DataFiles.Spec spec : GameConfig.FILES)
            if (Files.mismatch(original(source, spec), output.resolve(spec.name)) != -1)
                throw new AssertionError("Tree changed " + spec.name);
        for (String pattern : GameConfig.OPTIONAL_PARENT)
            if (Files.readAllBytes(output.resolve(pattern.replace("*", "optional")))[0] != 42)
                throw new AssertionError("Optional companion was lost.");
    }

    private static Path original(Path input, DataFiles.Spec spec) {
        return Files.isDirectory(input) ? input.resolve(spec.name) : input;
    }

    private static void checkContentSearch(Path source, Path output) throws IOException {
        DataFiles.Spec spec = GameConfig.FILES[0];
        byte[] bytes = Files.readAllBytes(original(source, spec));
        if (GameConfig.OTHER_EDITIONS) return; // Local Pre2 fixtures may be intentionally unpinned.
        DataFiles.Spec[] required = {spec};
        String renamed = "folder/subfolder/game.data";
        byte[] different = new byte[bytes.length];
        DataFiles.Entry wrong = memory(spec.name, different);
        DataFiles.Entry extra = memory("folder/info.txt", new byte[]{43});
        Map<String, DataFiles.Entry> entries = new LinkedHashMap<>();
        entries.put(wrong.path, wrong);
        entries.put(extra.path, extra);
        rejects(() -> TreeImport.plan(entries, required, false), "Found " + wrong.description());
        entries.put(renamed, memory(renamed, bytes));
        TreeImport.plan(entries, required, false).copy(spec, output.resolve("renamed").toFile());
        Path archive = output.resolve("player.zip");
        try (ZipOutputStream zip = new ZipOutputStream(Files.newOutputStream(archive))) {
            zip.putNextEntry(new ZipEntry(renamed));
            zip.write(bytes);
            zip.closeEntry();
            zip.putNextEntry(new ZipEntry(extra.path));
            zip.write(43);
            zip.closeEntry();
        }
        try (ZipFile zip = new ZipFile(archive.toFile())) {
            TreeImport.plan(TreeImport.zipEntries(zip), required, false).copy(spec, output.resolve("zipped").toFile());
        }
        for (String file : new String[]{"renamed", "zipped"})
            if (!Arrays.equals(bytes, Files.readAllBytes(output.resolve(file))))
                throw new AssertionError("Search changed the selected bytes");
    }

    public static void main(String[] args) throws IOException {
        Path source = Path.of(args[0]);
        Path output = Path.of(args[1]);
        for (DataFiles.Spec spec : GameConfig.FILES) {
            check(spec, Files.isDirectory(source) ? source.resolve(spec.name) : source, output);
        }
        checkTree(source, output.resolve("tree"));
        checkZip(output);
        checkContentSearch(source, output);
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
