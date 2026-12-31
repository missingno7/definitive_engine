package definitive.android;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Locale;

final class DataFiles {
    interface Source {
        InputStream open() throws IOException;
    }

    interface Decoder {
        void unpack(InputStream source, File destination) throws IOException;
        boolean complete(File destination);
    }

    static final class Spec {
        final String name;
        final long[] sizes;
        final String[] hashes;

        Spec(String name, long[] sizes, String[] hashes) {
            this.name = name;
            this.sizes = sizes;
            this.hashes = hashes;
        }

        boolean matches(String filename) {
            return name.equalsIgnoreCase(filename);
        }
    }

    private DataFiles() {}

    static void copy(Spec spec, String filename, Source source, File destination) throws IOException {
        if (!spec.matches(filename)) throw new IOException("Expected " + spec.name + ".");
        File folder = destination.getParentFile();
        if (!folder.isDirectory() && !folder.mkdirs()) throw new IOException("Cannot create the import folder.");
        File temporary = File.createTempFile(".import-", ".tmp", folder);
        try {
            try (InputStream input = source.open(); FileOutputStream output = new FileOutputStream(temporary)) {
                if (input == null) throw new IOException("Cannot open the selected file.");
                verify(spec, input, output);
                output.getFD().sync();
            }
            if (File.separatorChar == '\\') {
                WindowsReplacement.move(temporary, destination);
            } else if (!temporary.renameTo(destination)) {
                throw new IOException("Cannot store " + spec.name + ".");
            }
        } finally {
            temporary.delete();
        }
    }

    private static final class WindowsReplacement {
        static void move(File from, File to) throws IOException {
            java.nio.file.Files.move(from.toPath(), to.toPath(),
                java.nio.file.StandardCopyOption.ATOMIC_MOVE, java.nio.file.StandardCopyOption.REPLACE_EXISTING);
        }
    }

    static void verify(Spec spec, InputStream input, FileOutputStream output) throws IOException {
        // Other editions pass where the game itself judges what it was given.
        long maximum = GameConfig.OTHER_EDITIONS ? 64L << 20 : 0;
        for (long size : spec.sizes) maximum = Math.max(maximum, size);
        MessageDigest sha;
        try {
            sha = MessageDigest.getInstance("SHA-256");
        } catch (NoSuchAlgorithmException unreachable) {
            throw new IllegalStateException(unreachable);
        }
        byte[] buffer = new byte[16384];
        long length = 0;
        long legacy = 0xcbf29ce484222325L;
        boolean checkLegacy = false;
        for (String hash : spec.hashes) checkLegacy |= hash.startsWith("fnv64:");
        for (int count; (count = input.read(buffer)) != -1;) {
            length += count;
            if (length > maximum) throw new IOException(spec.name + " has the wrong size.");
            sha.update(buffer, 0, count);
            if (checkLegacy) {
                for (int i = 0; i < count; ++i) legacy = (legacy ^ (buffer[i] & 255)) * 0x100000001b3L;
            }
            if (output != null) output.write(buffer, 0, count);
        }
        StringBuilder hash = new StringBuilder(64);
        for (byte value : sha.digest()) {
            hash.append(Character.forDigit((value & 255) >>> 4, 16));
            hash.append(Character.forDigit(value & 15, 16));
        }
        boolean sizeMatches = false;
        for (int i = 0; i < spec.sizes.length; ++i) {
            if (length == spec.sizes[i]) {
                sizeMatches = true;
                if (spec.hashes[i].contentEquals(hash) ||
                    (checkLegacy && spec.hashes[i].equals(String.format(Locale.ROOT, "fnv64:%016x", legacy)))) return;
            }
        }
        if (GameConfig.OTHER_EDITIONS && length > 0) return;
        throw new IOException(spec.name + (sizeMatches ? " has the wrong checksum." : " has the wrong size."));
    }

    static String key(String name) {
        return name.toUpperCase(Locale.ROOT);
    }
}
