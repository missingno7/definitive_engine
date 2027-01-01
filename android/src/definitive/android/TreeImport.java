package definitive.android;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.IdentityHashMap;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.regex.Pattern;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

final class TreeImport {
    static final int FILE_LIMIT = 20000;
    static final int FOLDER_LIMIT = 3000;
    private static final long OPTIONAL_LIMIT = 1L << 30;

    static boolean safePath(String path) {
        if (path.indexOf('\\') >= 0 || path.indexOf(':') >= 0 || path.indexOf('\0') >= 0)
            return false;
        for (String part : path.split("/", -1))
            if (part.isEmpty() || part.equals(".") || part.equals("..")) return false;
        return true;
    }

    static Map<String, DataFiles.Entry> zipEntries(ZipFile zip) throws IOException {
        if (zip.size() > FILE_LIMIT) throw new IOException("The ZIP has more than 20,000 entries.");
        Map<String, DataFiles.Entry> files = new LinkedHashMap<>();
        for (java.util.Enumeration<? extends ZipEntry> entries = zip.entries(); entries.hasMoreElements();) {
            ZipEntry entry = entries.nextElement();
            String path = entry.getName().replace('\\', '/');
            if (!entry.isDirectory() && safePath(path) && !files.containsKey(path))
                files.put(path, new DataFiles.Entry(path, entry.getSize(), () -> zip.getInputStream(entry)));
        }
        return files;
    }

    static boolean installed(File folder) {
        for (DataFiles.Spec spec : GameConfig.FILES)
            if (!new File(folder, spec.name).isFile()) return false;
        return true;
    }

    private static final class Match {
        final DataFiles.Entry file;
        final boolean exact;

        Match(DataFiles.Entry file, boolean exact) {
            this.file = file;
            this.exact = exact;
        }
    }

    private static final class Root {
        final String path;
        final Map<DataFiles.Spec, Match> named = new HashMap<>();

        Root(String path) { this.path = path; }

        int score() {
            int score = 0;
            for (Match match : named.values()) score += match.exact ? 2 : 1;
            return score;
        }
    }

    static final class Plan {
        final String root;
        private final Map<DataFiles.Spec, Match> files;

        Plan(String root, Map<DataFiles.Spec, Match> files) {
            this.root = root;
            this.files = files;
        }

        void copy(DataFiles.Spec spec, File destination) throws IOException {
            Match match = files.get(spec);
            DataFiles.copy(spec, match.file, destination, !match.exact);
        }
    }

    static Plan plan(Map<String, DataFiles.Entry> entries, DataFiles.Spec[] required, boolean otherEditions)
            throws IOException {
        Set<Long> sizes = new HashSet<>();
        Map<String, DataFiles.Spec> names = new HashMap<>();
        Map<String, Root> roots = new LinkedHashMap<>();
        Map<DataFiles.Spec, Match> exact = new LinkedHashMap<>();
        List<String> samples = new ArrayList<>();
        List<String> candidates = new ArrayList<>();
        long maximum = 0;
        boolean legacy = false;
        for (DataFiles.Spec spec : required) {
            names.put(DataFiles.key(spec.name), spec);
            for (long size : spec.sizes) {
                sizes.add(size);
                maximum = Math.max(maximum, size);
            }
            for (String hash : spec.hashes) legacy |= hash.startsWith("fnv64:");
        }
        for (DataFiles.Entry entry : entries.values()) {
            if (!safePath(entry.path)) continue;
            if (samples.size() < 5) samples.add(entry.description());
            Map<DataFiles.Spec, String> named = new LinkedHashMap<>();
            for (int start = 0; start < entry.path.length();) {
                DataFiles.Spec spec = names.get(DataFiles.key(entry.path.substring(start)));
                if (spec != null) named.put(spec, entry.path.substring(0, start));
                int slash = entry.path.indexOf('/', start);
                if (slash < 0) break;
                start = slash + 1;
            }
            boolean mayMatch = entry.size < 0 || sizes.contains(entry.size);
            boolean allowOther = otherEditions && !named.isEmpty();
            if ((mayMatch || !named.isEmpty()) && candidates.size() < 5) candidates.add(entry.description());
            if (!mayMatch && !allowOther) continue;
            // Files without places of saved progress share one reading.
            Map<long[], DataFiles.Fingerprint> read = new IdentityHashMap<>();
            for (DataFiles.Spec spec : required) {
                if (spec.saved.length != 0 && entry.size >= 0 && !spec.hasSize(entry.size) && !named.containsKey(spec))
                    continue;
                DataFiles.Fingerprint fingerprint = read.get(spec.saved);
                if (fingerprint == null) {
                    try (InputStream input = entry.source.open()) {
                        fingerprint = DataFiles.fingerprint(input, null,
                            allowOther ? Math.max(maximum, DataFiles.OTHER_LIMIT) : maximum, legacy, spec.saved);
                    } catch (IOException | SecurityException error) {
                        break;
                    }
                    read.put(spec.saved, fingerprint);
                }
                boolean matches = spec.matches(fingerprint);
                if (matches && !exact.containsKey(spec)) exact.put(spec, new Match(entry, true));
                String path = named.get(spec);
                if (path == null || (!matches && (!allowOther || fingerprint.size == 0))) continue;
                String rootKey = DataFiles.key(path);
                Root root = roots.get(rootKey);
                if (root == null) {
                    root = new Root(path);
                    roots.put(rootKey, root);
                }
                Match prior = root.named.get(spec);
                if (prior == null || (!prior.exact && matches)) root.named.put(spec, new Match(entry, matches));
            }
        }

        Root best = new Root("");
        for (Root root : roots.values()) {
            int available = exact.size();
            int bestAvailable = exact.size();
            for (DataFiles.Spec spec : root.named.keySet()) if (!exact.containsKey(spec)) ++available;
            for (DataFiles.Spec spec : best.named.keySet()) if (!exact.containsKey(spec)) ++bestAvailable;
            if (available > bestAvailable || (available == bestAvailable && root.score() > best.score())) best = root;
        }
        List<String> missing = new ArrayList<>();
        Map<DataFiles.Spec, Match> chosen = new LinkedHashMap<>();
        for (DataFiles.Spec spec : required) {
            Match local = best.named.get(spec);
            Match match = local != null && local.exact ? local : exact.get(spec);
            if (match == null) match = local;
            if (match == null) missing.add(spec.description());
            else chosen.put(spec, match);
        }
        if (!missing.isEmpty()) {
            List<String> found = candidates.isEmpty() ? samples : candidates;
            throw new IOException("Looking for " + join(missing) + " with matching checksums. Found " +
                                  (found.isEmpty() ? "no files" : join(found)) + ".");
        }
        if (best.named.isEmpty() && !chosen.isEmpty()) {
            String path = chosen.values().iterator().next().file.path;
            return new Plan(path.substring(0, path.lastIndexOf('/') + 1), chosen);
        }
        return new Plan(best.path, chosen);
    }

    private static String join(List<String> strings) {
        StringBuilder result = new StringBuilder();
        for (String string : strings) {
            if (result.length() != 0) result.append(", ");
            result.append(string);
        }
        return result.toString();
    }

    interface Progress {
        void copying(String name, int current, int total);
    }

    static void copy(Map<String, DataFiles.Entry> entries, Plan plan, File staged, Progress progress) throws IOException {
        Set<String> copied = new LinkedHashSet<>();
        for (DataFiles.Spec spec : GameConfig.FILES) {
            progress.copying(spec.name, copied.size() + 1, GameConfig.FILES.length);
            plan.copy(spec, new File(staged, spec.name));
            copied.add(DataFiles.key(spec.name));
        }
        long bytes = copyOptional(entries, plan.root, staged, GameConfig.OPTIONAL, copied, 0, progress);
        if (!plan.root.isEmpty()) {
            String parent = plan.root.substring(0, plan.root.lastIndexOf('/', plan.root.length() - 2) + 1);
            copyOptional(entries, parent, staged, GameConfig.OPTIONAL_PARENT, copied, bytes, progress);
        }
    }

    private static long copyOptional(Map<String, DataFiles.Entry> entries, String root, File staged,
                                     String[] allow, Set<String> copied, long bytes, Progress progress) throws IOException {
        List<Pattern> patterns = new ArrayList<Pattern>();
        for (String glob : allow) {
            String regex = Pattern.quote(glob).replace("*", "\\E[^/]*\\Q");
            patterns.add(Pattern.compile(regex, Pattern.CASE_INSENSITIVE));
        }
        byte[] buffer = new byte[16384];
        for (DataFiles.Entry entry : entries.values()) {
            String path = entry.path;
            if (!path.regionMatches(true, 0, root, 0, root.length()) || !safePath(path)) continue;
            String name = path.substring(root.length());
            boolean allowed = false;
            for (Pattern pattern : patterns) allowed |= pattern.matcher(name).matches();
            if (!allowed ||
                !copied.add(DataFiles.key(name))) continue;
            progress.copying(name, 0, 0);
            File destination = new File(staged, name);
            File parent = destination.getParentFile();
            if (!parent.isDirectory() && !parent.mkdirs()) throw new IOException("Cannot create " + parent.getName());
            try (InputStream input = entry.source.open(); FileOutputStream out = new FileOutputStream(destination)) {
                if (input == null) throw new IOException("Cannot open " + name + ".");
                for (int count; (count = input.read(buffer)) != -1;) {
                    bytes += count;
                    if (bytes > OPTIONAL_LIMIT) throw new IOException("Optional game files exceed 1 GiB.");
                    out.write(buffer, 0, count);
                }
                out.getFD().sync();
            }
        }
        return bytes;
    }

    private TreeImport() {}
}
