package definitive.android;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.lang.ref.WeakReference;
import java.util.ArrayDeque;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;
import java.util.zip.ZipFile;

public final class ImportActivity extends Activity {
    private static final int DOCUMENT = 1;
    private static final int FOLDER = 2;
    private static final ExecutorService IMPORTS = Executors.newSingleThreadExecutor();
    private static WeakReference<ImportActivity> foreground = new WeakReference<>(null);
    private static volatile boolean importing;
    private Button documentButton;
    private Button folderButton;
    private Button play;
    private static volatile String progress;
    private static long lastProgress;
    private TextView status;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        if (state == null && GameConfig.AUTO_PLAY && ready()) {
            launch();
            return;
        }
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        int padding = Math.round(24 * getResources().getDisplayMetrics().density);
        layout.setPadding(padding, padding, padding, padding);
        status = new TextView(this);
        if (GameConfig.TREE) {
            status.setMaxLines(8);
            status.setVerticalScrollBarEnabled(true);
            status.setMovementMethod(new android.text.method.ScrollingMovementMethod());
        }
        layout.addView(status);
        documentButton = button(layout, fileset() ? "Choose a ZIP file" : "Choose " + GameConfig.FILES[0].name,
                                () -> pick(DOCUMENT));
        if (fileset()) folderButton = button(layout, "Choose a folder", () -> pick(FOLDER));
        play = button(layout, "Play", this::launch);
        setContentView(layout);
        refresh(null);
    }

    @Override protected void onResume() {
        super.onResume();
        foreground = new WeakReference<>(this);
        if (status != null) {
            refresh(null);
            if (GameConfig.AUTO_PLAY && ready()) launch();
        }
    }

    @Override protected void onPause() {
        if (foreground.get() == this) foreground.clear();
        super.onPause();
    }

    private Button button(LinearLayout layout, String label, Runnable callback) {
        Button button = new Button(this);
        button.setText(label);
        button.setOnClickListener(v -> callback.run());
        layout.addView(button);
        return button;
    }

    private static boolean fileset() {
        return GameConfig.TREE || GameConfig.FILES.length > 1;
    }

    private void refresh(String detail) {
        boolean available = ready();
        play.setEnabled(available && !importing);
        documentButton.setEnabled(!importing);
        if (folderButton != null) folderButton.setEnabled(!importing);
        File problem = problem();
        String prompt = problem != null && problem.isFile()
            ? "The game could not use its files. Choose them again. " + GameConfig.IMPORT_MESSAGE
            : GameConfig.IMPORT_MESSAGE;
        status.setText(importing ? progress == null ? "Importing game files…" : progress : detail != null ? detail :
                       available ? "Game files are ready." : prompt);
    }

    private void pick(int kind) {
        Intent intent = new Intent(kind == FOLDER ? Intent.ACTION_OPEN_DOCUMENT_TREE : Intent.ACTION_OPEN_DOCUMENT);
        if (kind == DOCUMENT) {
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("*/*");
        }
        try {
            startActivityForResult(intent, kind);
        } catch (ActivityNotFoundException error) {
            refresh("No system file picker is available.");
        }
    }

    private SharedPreferences slots() {
        return getSharedPreferences(GameConfig.SLOT_PREFERENCES, MODE_PRIVATE);
    }

    private File slot(int index) {
        return new File(getFilesDir(), GameConfig.DESTINATION + index);
    }

    private File target() {
        File root = GameConfig.EXTERNAL ? getExternalFilesDir(null) : getFilesDir();
        return root == null ? null : new File(root, GameConfig.DESTINATION);
    }

    private File problem() {
        return GameConfig.PROBLEM_FILE.isEmpty() ? null : new File(getFilesDir(), GameConfig.PROBLEM_FILE);
    }

    private boolean ready() {
        if (importing) return false;
        if (GameConfig.DECODER != null) {
            return slots().contains(GameConfig.SLOT_KEY)
                && GameConfig.DECODER.complete(slot(slots().getInt(GameConfig.SLOT_KEY, 0)));
        }
        File path = target();
        if (path == null) return false;
        File problem = problem();
        if (problem != null && problem.isFile()) return false;
        if (fileset()) {
            File backup = new File(path.getPath() + ".old");
            if (!path.exists() && backup.exists()) backup.renameTo(path);
            if (!path.isDirectory() && GameConfig.EXTERNAL_FALLBACK) {
                File external = getExternalFilesDir(null);
                if (external == null) return false;
                path = new File(external, GameConfig.DESTINATION);
            }
            if (GameConfig.TREE) return TreeImport.installed(path);
            String[] names = path.list();
            if (names == null) return false;
            Map<String, String> present = new HashMap<>();
            for (String name : names) present.put(DataFiles.key(name), name);
            for (DataFiles.Spec spec : GameConfig.FILES) {
                String name = present.get(DataFiles.key(spec.name));
                if (name == null || !new File(path, name).isFile()) return false;
            }
            return true;
        }
        if (!path.isFile()) return false;
        if (GameConfig.TRUST_EXISTING) return true;
        try (InputStream source = new FileInputStream(path)) {
            DataFiles.verify(GameConfig.FILES[0], source, null);
            return true;
        } catch (IOException error) {
            return false;
        }
    }

    private void launch() {
        Intent game = new Intent(this, GameActivity.class);
        if (GameConfig.DECODER != null) {
            game.putExtra("game_data", slot(slots().getInt(GameConfig.SLOT_KEY, 0)).getAbsolutePath());
        }
        game.putExtra("profile", getIntent().getBooleanExtra("profile", false));
        startActivity(game);
        if (GameConfig.AUTO_PLAY) finish();
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if ((request != DOCUMENT && request != FOLDER) || result != RESULT_OK
                || data == null || data.getData() == null || importing) return;
        Uri uri = data.getData();
        lastProgress = 0;
        progress = null;
        importing = true;
        refresh(null);
        IMPORTS.execute(() -> {
            String detail = null;
            try {
                if (request == FOLDER) importTree(uri);
                else if (fileset()) importZip(uri);
                else importDocument(uri);
            } catch (IOException | SecurityException error) {
                detail = error.getMessage() == null ? "Cannot import the selected files." : error.getMessage();
            }
            String message = detail;
            runOnUiThread(() -> {
                importing = false;
                progress = null;
                ImportActivity active = foreground.get();
                if (active == null) return;
                active.refresh(message);
                if (message == null && GameConfig.AUTO_PLAY && active.ready()) active.launch();
            });
        });
    }

    private String displayName(Uri uri) throws IOException {
        try (Cursor cursor = getContentResolver().query(uri, new String[]{OpenableColumns.DISPLAY_NAME},
                                                        null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) return cursor.getString(0);
        }
        throw new IOException("Cannot read the document name.");
    }

    private void importDocument(Uri uri) throws IOException {
        String name = displayName(uri);
        DataFiles.Spec spec = GameConfig.FILES[0];
        DataFiles.Source source = () -> getContentResolver().openInputStream(uri);
        if (GameConfig.DECODER == null) {
            File path = target();
            if (path == null) throw new IOException("Android could not open app storage.");
            DataFiles.copy(spec, name, source, path);
            return;
        }
        int next = 1 - slots().getInt(GameConfig.SLOT_KEY, 0);
        File verified = File.createTempFile(".verified-", ".tmp", getCacheDir());
        try {
            DataFiles.copy(spec, name, source, verified);
            try (InputStream input = new FileInputStream(verified)) {
                GameConfig.DECODER.unpack(input, slot(next));
            }
            if (!slots().edit().putInt(GameConfig.SLOT_KEY, next).commit()) {
                throw new IOException("Cannot save the imported data selection.");
            }
        } finally {
            verified.delete();
        }
    }

    private void importZip(Uri uri) throws IOException {
        File temporary = File.createTempFile(".import-", ".zip", getCacheDir());
        try {
            try (InputStream input = getContentResolver().openInputStream(uri);
                 FileOutputStream out = new FileOutputStream(temporary)) {
                if (input == null) throw new IOException("Cannot open the selected ZIP.");
                byte[] buffer = new byte[16384];
                long length = 0;
                for (int count; (count = input.read(buffer)) != -1;) {
                    length += count;
                    if (length > (1L << 30)) throw new IOException("The ZIP exceeds 1 GiB.");
                    out.write(buffer, 0, count);
                }
            }
            try (ZipFile zip = new ZipFile(temporary)) {
                if (GameConfig.TREE) {
                    install(TreeImport.zipEntries(zip));
                    return;
                }
                Map<String, Map<String, DataFiles.Source>> folders = new LinkedHashMap<>();
                java.util.Set<String> expected = new java.util.HashSet<>();
                for (DataFiles.Spec spec : GameConfig.FILES) expected.add(DataFiles.key(spec.name));
                for (java.util.Enumeration<? extends java.util.zip.ZipEntry> entries = zip.entries();
                        entries.hasMoreElements();) {
                    java.util.zip.ZipEntry entry = entries.nextElement();
                    if (entry.isDirectory()) continue;
                    String path = entry.getName().replace('\\', '/');
                    int split = path.lastIndexOf('/') + 1;
                    String name = DataFiles.key(path.substring(split));
                    if (!expected.contains(name)) continue;
                    String parent = path.substring(0, split);
                    Map<String, DataFiles.Source> files = folders.get(parent);
                    if (files == null) {
                        files = new HashMap<>();
                        folders.put(parent, files);
                    }
                    files.put(name, () -> zip.getInputStream(entry));
                }
                for (Map<String, DataFiles.Source> files : folders.values()) {
                    if (install(files)) return;
                }
            }
            throw new IOException("The ZIP has no folder containing all the required game files.");
        } finally {
            temporary.delete();
        }
    }

    private static final class Folder {
        final String id, prefix;
        Folder(String id, String prefix) {
            this.id = id;
            this.prefix = prefix;
        }
    }

    private void importTree(Uri tree) throws IOException {
        if (GameConfig.TREE) {
            Map<String, DataFiles.Source> entries = new LinkedHashMap<>();
            ArrayDeque<Folder> pending = new ArrayDeque<>();
            pending.add(new Folder(DocumentsContract.getTreeDocumentId(tree), ""));
            java.util.Set<String> visited = new java.util.HashSet<>();
            while (!pending.isEmpty()) {
                Folder folder = pending.remove();
                if (!visited.add(folder.id)) continue;
                if (visited.size() > 3000 || entries.size() > 20000)
                    throw new IOException("Choose a smaller folder containing the game files.");
                Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, folder.id);
                try (Cursor cursor = getContentResolver().query(children, new String[]{
                        DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                        DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                        DocumentsContract.Document.COLUMN_MIME_TYPE}, null, null, null)) {
                    while (cursor != null && cursor.moveToNext()) {
                        String name = cursor.getString(1);
                        if (name == null || name.contains("/") || !TreeImport.safePath(name)) continue;
                        String path = folder.prefix + name;
                        if (DocumentsContract.Document.MIME_TYPE_DIR.equals(cursor.getString(2)))
                            pending.add(new Folder(cursor.getString(0), path + "/"));
                        else {
                            Uri uri = DocumentsContract.buildDocumentUriUsingTree(tree, cursor.getString(0));
                            entries.putIfAbsent(path, () -> getContentResolver().openInputStream(uri));
                        }
                    }
                }
            }
            install(entries);
            return;
        }
        ArrayDeque<String> folders = new ArrayDeque<>();
        folders.add(DocumentsContract.getTreeDocumentId(tree));
        String id = DocumentsContract.Document.COLUMN_DOCUMENT_ID;
        String name = DocumentsContract.Document.COLUMN_DISPLAY_NAME;
        String mime = DocumentsContract.Document.COLUMN_MIME_TYPE;
        for (int visited = 0; !folders.isEmpty() && visited < 3000; ++visited) {
            Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, folders.remove());
            Map<String, DataFiles.Source> files = new HashMap<>();
            try (Cursor cursor = getContentResolver().query(children, new String[]{id, name, mime},
                                                            null, null, null)) {
                while (cursor != null && cursor.moveToNext()) {
                    if (DocumentsContract.Document.MIME_TYPE_DIR.equals(cursor.getString(2))) {
                        folders.add(cursor.getString(0));
                    } else {
                        Uri uri = DocumentsContract.buildDocumentUriUsingTree(tree, cursor.getString(0));
                        files.put(DataFiles.key(cursor.getString(1)), () -> getContentResolver().openInputStream(uri));
                    }
                }
            }
            if (install(files)) return;
        }
        throw new IOException("No folder contains all the required game files.");
    }

    private void copying(String name, int current, int total) {
        long now = android.os.SystemClock.elapsedRealtime();
        if (total != 0 && current != 1 && now - lastProgress < 100) return;
        lastProgress = now;
        progress = total == 0 ? "Importing optional file " + name :
            "Importing " + current + " of " + total + ": " + name;
        runOnUiThread(() -> {
            ImportActivity active = foreground.get();
            if (importing && active != null) active.refresh(null);
        });
    }

    private boolean install(Map<String, DataFiles.Source> files) throws IOException {
        if (!GameConfig.TREE)
            for (DataFiles.Spec spec : GameConfig.FILES) if (!files.containsKey(DataFiles.key(spec.name))) return false;
        File target = target();
        if (target == null) throw new IOException("Android could not open app storage.");
        File staged = new File(target.getPath() + ".new");
        File backup = new File(target.getPath() + ".old");
        remove(staged);
        if (!target.exists() && backup.exists() && !backup.renameTo(target)) {
            throw new IOException("Cannot restore the previous import.");
        }
        remove(backup);
        try {
            if (GameConfig.TREE) TreeImport.copy(files, staged, this::copying);
            else for (int i = 0; i < GameConfig.FILES.length; ++i) {
                DataFiles.Spec spec = GameConfig.FILES[i];
                copying(spec.name, i + 1, GameConfig.FILES.length);
                DataFiles.copy(spec, spec.name, files.get(DataFiles.key(spec.name)), new File(staged, spec.name));
            }
            if (target.exists() && !target.renameTo(backup)) throw new IOException("Cannot save the previous import.");
            if (!staged.renameTo(target)) {
                backup.renameTo(target);
                throw new IOException("Cannot install the new game files.");
            }
            File problem = problem();
            if (problem != null) problem.delete();
            remove(backup);
        } finally {
            remove(staged);
        }
        return true;
    }

    private static void remove(File file) {
        File[] children = file.listFiles();
        if (children != null) for (File child : children) remove(child);
        file.delete();
    }
}
