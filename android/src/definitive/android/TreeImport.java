package definitive.android;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.regex.Pattern;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

final class TreeImport {
    private static final long OPTIONAL_LIMIT = 1L << 30;

    static boolean safePath(String path) {
        if (path.indexOf('\\') >= 0 || path.indexOf(':') >= 0 || path.indexOf('\0') >= 0)
            return false;
        for (String part : path.split("/", -1))
            if (part.isEmpty() || part.equals(".") || part.equals("..")) return false;
        return true;
    }

    static Map<String, DataFiles.Source> zipEntries(ZipFile zip) throws IOException {
        if (zip.size() > 20000) throw new IOException("The ZIP has more than 20,000 entries.");
        Map<String, DataFiles.Source> files = new LinkedHashMap<>();
        for (java.util.Enumeration<? extends ZipEntry> entries = zip.entries(); entries.hasMoreElements();) {
            ZipEntry entry = entries.nextElement();
            String path = entry.getName().replace('\\', '/');
            if (!entry.isDirectory() && safePath(path))
                files.putIfAbsent(path, () -> zip.getInputStream(entry));
        }
        return files;
    }

    static boolean installed(File folder) {
        for (DataFiles.Spec spec : GameConfig.FILES)
            if (!new File(folder, spec.name).isFile()) return false;
        return true;
    }

    static final class Plan {
        final String root;
        final List<String> missing;

        Plan(String root, List<String> missing) {
            this.root = root;
            this.missing = missing;
        }
    }

    static Plan plan(Map<String, DataFiles.Source> entries, DataFiles.Spec[] required) {
        Set<String> roots = new LinkedHashSet<>();
        roots.add("");
        for (String entry : entries.keySet()) {
            if (!safePath(entry)) continue;
            String key = DataFiles.key(entry);
            for (DataFiles.Spec spec : required) {
                String suffix = "/" + DataFiles.key(spec.name);
                if (key.endsWith(suffix)) roots.add(entry.substring(0, entry.length() - spec.name.length()));
            }
        }
        Map<String, DataFiles.Source> files = index(entries);
        Plan best = null;
        for (String root : roots) {
            List<String> missing = new ArrayList<>();
            for (DataFiles.Spec spec : required)
                if (!files.containsKey(DataFiles.key(root + spec.name))) missing.add(spec.name);
            if (missing.isEmpty()) return new Plan(root, missing);
            if (best == null || missing.size() < best.missing.size()) best = new Plan(root, missing);
        }
        return best;
    }

    private static Map<String, DataFiles.Source> index(Map<String, DataFiles.Source> entries) {
        Map<String, DataFiles.Source> result = new LinkedHashMap<>();
        for (Map.Entry<String, DataFiles.Source> entry : entries.entrySet())
            if (safePath(entry.getKey())) result.putIfAbsent(DataFiles.key(entry.getKey()), entry.getValue());
        return result;
    }

    static String missing(List<String> files) {
        return "Missing: " + String.join(", ", files) + ".";
    }

    interface Progress {
        void copying(String name, int current, int total);
    }

    static void copy(Map<String, DataFiles.Source> entries, File staged, Progress progress) throws IOException {
        Plan plan = plan(entries, GameConfig.FILES);
        if (!plan.missing.isEmpty()) throw new IOException(missing(plan.missing));
        Map<String, DataFiles.Source> index = index(entries);
        Set<String> copied = new LinkedHashSet<>();
        for (DataFiles.Spec spec : GameConfig.FILES) {
            progress.copying(spec.name, copied.size() + 1, GameConfig.FILES.length);
            DataFiles.copy(spec, spec.name, index.get(DataFiles.key(plan.root + spec.name)), new File(staged, spec.name));
            copied.add(DataFiles.key(spec.name));
        }
        long bytes = copyOptional(entries, plan.root, staged, GameConfig.OPTIONAL, copied, 0, progress);
        if (!plan.root.isEmpty()) {
            String parent = plan.root.substring(0, plan.root.lastIndexOf('/', plan.root.length() - 2) + 1);
            copyOptional(entries, parent, staged, GameConfig.OPTIONAL_PARENT, copied, bytes, progress);
        }
    }

    private static long copyOptional(Map<String, DataFiles.Source> entries, String root, File staged,
                                     String[] allow, Set<String> copied, long bytes, Progress progress) throws IOException {
        List<Pattern> patterns = new ArrayList<Pattern>();
        for (String glob : allow) {
            String regex = Pattern.quote(glob).replace("*", "\\E[^/]*\\Q");
            patterns.add(Pattern.compile(regex, Pattern.CASE_INSENSITIVE));
        }
        byte[] buffer = new byte[16384];
        for (Map.Entry<String, DataFiles.Source> entry : entries.entrySet()) {
            String path = entry.getKey();
            if (!path.startsWith(root) || !safePath(path)) continue;
            String name = path.substring(root.length());
            boolean allowed = false;
            for (Pattern pattern : patterns) allowed |= pattern.matcher(name).matches();
            if (!allowed ||
                !copied.add(DataFiles.key(name))) continue;
            progress.copying(name, 0, 0);
            File destination = new File(staged, name);
            File parent = destination.getParentFile();
            if (!parent.isDirectory() && !parent.mkdirs()) throw new IOException("Cannot create " + parent.getName());
            try (InputStream input = entry.getValue().open(); FileOutputStream out = new FileOutputStream(destination)) {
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
