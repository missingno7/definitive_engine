package definitive.android;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Locale;

final class DataFiles {
    static final long OTHER_LIMIT = 64L << 20;

    static final long[] NO_PROGRESS = {};

    interface Source {
        InputStream open() throws IOException;
    }

    static final class Entry {
        final String path;
        final long size;
        final Source source;

        Entry(String path, long size, Source source) {
            this.path = path;
            this.size = size;
            this.source = source;
        }

        String description() {
            return path + (size < 0 ? "" : " (" + size + " bytes)");
        }
    }

    static final class Spec {
        final String name;
        final long[] sizes;
        final String[] hashes;
        // Offset and length of every place where the original keeps the player's progress.
        final long[] saved;

        Spec(String name, long[] sizes, String[] hashes) {
            this(name, sizes, hashes, NO_PROGRESS);
        }

        Spec(String name, long[] sizes, String[] hashes, long[] saved) {
            this.name = name;
            this.sizes = sizes;
            this.hashes = hashes;
            this.saved = saved;
        }

        boolean hasSize(long size) {
            for (long expected : sizes) if (expected == size) return true;
            return false;
        }

        boolean matches(Fingerprint data) {
            for (int i = 0; i < sizes.length; ++i)
                if (data.size == sizes[i] && (hashes[i].equals(data.sha) || hashes[i].equals(data.fnv)))
                    return true;
            return false;
        }

        String description() {
            StringBuilder result = new StringBuilder(name).append(" (");
            for (int i = 0; i < sizes.length; ++i) {
                if (i != 0) result.append(" or ");
                result.append(sizes[i]);
            }
            return result.append(" bytes)").toString();
        }
    }

    static final class Fingerprint {
        final long size;
        final String sha, fnv;

        Fingerprint(long size, String sha, String fnv) {
            this.size = size;
            this.sha = sha;
            this.fnv = fnv;
        }
    }

    private DataFiles() {}

    static void copy(Spec spec, Entry entry, File destination, boolean allowOther) throws IOException {
        File folder = destination.getParentFile();
        if (!folder.isDirectory() && !folder.mkdirs() && !folder.isDirectory())
            throw new IOException("Cannot create the import folder.");
        File temporary = File.createTempFile(".import-", ".tmp", folder);
        try {
            try (InputStream input = entry.source.open(); FileOutputStream output = new FileOutputStream(temporary)) {
                verify(spec, input, output, allowOther);
                output.getFD().sync();
            } catch (IOException error) {
                throw new IOException("Expected " + spec.description() + ". Found " +
                                      entry.description() + ". " + error.getMessage(), error);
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

    static void verify(Spec spec, InputStream input, FileOutputStream output, boolean allowOther) throws IOException {
        long maximum = allowOther ? OTHER_LIMIT : 0;
        for (long size : spec.sizes) maximum = Math.max(maximum, size);
        boolean legacy = false;
        for (String hash : spec.hashes) legacy |= hash.startsWith("fnv64:");
        Fingerprint data = fingerprint(input, output, maximum, legacy, spec.saved);
        if (!spec.matches(data) && !(allowOther && data.size > 0))
            throw new IOException(spec.hasSize(data.size) ? "Wrong checksum." : "Wrong size.");
    }

    // Progress counts as zeros, so a file somebody has played with is still the original.
    private static void clearSaved(byte[] data, int count, long start, long[] saved) {
        for (int i = 0; i < saved.length; i += 2) {
            int from = (int) Math.max(0, Math.min(count, saved[i] - start));
            int to = (int) Math.max(from, Math.min(count, saved[i] + saved[i + 1] - start));
            java.util.Arrays.fill(data, from, to, (byte) 0);
        }
    }

    static Fingerprint fingerprint(InputStream input, FileOutputStream output, long maximum, boolean legacy,
                                   long[] saved) throws IOException {
        if (input == null) throw new IOException("Cannot open the selected file.");
        MessageDigest sha;
        try {
            sha = MessageDigest.getInstance("SHA-256");
        } catch (NoSuchAlgorithmException unreachable) {
            throw new IllegalStateException(unreachable);
        }
        byte[] buffer = new byte[16384];
        long length = 0;
        long fnv = 0xcbf29ce484222325L;
        for (int count; (count = input.read(buffer)) != -1;) {
            if (count > maximum - length) throw new IOException("Wrong size.");
            if (output != null) output.write(buffer, 0, count);
            clearSaved(buffer, count, length, saved);
            length += count;
            sha.update(buffer, 0, count);
            if (legacy)
                for (int i = 0; i < count; ++i) fnv = (fnv ^ (buffer[i] & 255)) * 0x100000001b3L;
        }
        StringBuilder hash = new StringBuilder(64);
        for (byte value : sha.digest()) {
            hash.append(Character.forDigit((value & 255) >>> 4, 16));
            hash.append(Character.forDigit(value & 15, 16));
        }
        return new Fingerprint(length, hash.toString(), legacy ? String.format(Locale.ROOT, "fnv64:%016x", fnv) : "");
    }

    static String key(String name) {
        return name.toUpperCase(Locale.ROOT);
    }
}
