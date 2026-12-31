package definitive.android;

import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;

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
        DataFiles.copy(spec, source.getFileName().toString(), () -> new FileInputStream(source.toFile()), destination);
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

    public static void main(String[] args) throws IOException {
        Path source = Path.of(args[0]);
        Path output = Path.of(args[1]);
        for (DataFiles.Spec spec : GameConfig.FILES) {
            check(spec, Files.isDirectory(source) ? source.resolve(spec.name) : source, output);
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
