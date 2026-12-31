package definitive.android;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.Intent;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.lang.ref.WeakReference;
import java.util.ArrayDeque;
import java.util.HashMap;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;
import java.util.zip.ZipFile;

public final class ImportActivity extends Activity {
    private static final int FILE = 1;
    private static final int ZIP = 3;
    private static final int FOLDER = 2;
    private static final ExecutorService IMPORTS = Executors.newSingleThreadExecutor();
    private static WeakReference<ImportActivity> foreground = new WeakReference<>(null);
    private static volatile boolean importing;
    private Button fileButton;
    private Button zipButton;
    private Button folderButton;
    private Button play;
    private static volatile String progress;
    private static String lastResult;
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
        layout.addView(status);
        folderButton = button(layout, "Choose a folder", () -> pick(FOLDER));
        zipButton = button(layout, "Choose a ZIP", () -> pick(ZIP));
        fileButton = button(layout, "Choose a file", () -> pick(FILE));
        play = button(layout, "Play", this::launch);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(layout);
        scroll.setOnApplyWindowInsetsListener((view, insets) -> {
            scroll.setPadding(insets.getSystemWindowInsetLeft(), insets.getSystemWindowInsetTop(),
                              insets.getSystemWindowInsetRight(), insets.getSystemWindowInsetBottom());
            return insets;
        });
        setContentView(scroll);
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
        fileButton.setEnabled(!importing);
        folderButton.setEnabled(!importing);
        zipButton.setEnabled(!importing);
        File problem = problem();
        String prompt = problem != null && problem.isFile()
            ? "The game could not use its files. Choose them again. " + GameConfig.IMPORT_MESSAGE
            : GameConfig.IMPORT_MESSAGE;
        status.setText(importing ? progress == null ? "Importing game files…" : progress : detail != null ? detail :
                       lastResult != null ? lastResult : available ? "Game files are ready." : prompt);
    }

    private void pick(int kind) {
        Intent intent = new Intent(kind == FOLDER ? Intent.ACTION_OPEN_DOCUMENT_TREE : Intent.ACTION_OPEN_DOCUMENT);
        if (kind != FOLDER) {
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("*/*");
            if (kind == FILE && fileset()) intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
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

    private File legacy() {
        DataFiles.Spec spec = GameConfig.LEGACY_FILE;
        if (spec == null) return null;
        File path = new File(getFilesDir(), spec.name);
        return verified(path, spec) ? path : null;
    }

    private static boolean verified(File path, DataFiles.Spec spec) {
        if (!path.isFile() || !spec.hasSize(path.length())) return false;
        try (InputStream source = new FileInputStream(path)) {
            DataFiles.verify(spec, source, null, false);
            return true;
        } catch (IOException error) {
            return false;
        }
    }

    private File installed() {
        if (GameConfig.DECODER != null) {
            if (!slots().contains(GameConfig.SLOT_KEY)) return null;
            File active = slot(slots().getInt(GameConfig.SLOT_KEY, 0));
            return GameConfig.DECODER.complete(active) ? active : null;
        }
        File problem = problem();
        if (problem != null && problem.isFile()) return null;
        File path = target();
        if (path == null) return legacy();
        if (fileset()) {
            File backup = new File(path.getPath() + ".old");
            if (!path.exists() && backup.exists()) backup.renameTo(path);
            if (!path.isDirectory() && GameConfig.EXTERNAL_FALLBACK) {
                File external = getExternalFilesDir(null);
                if (external == null) return null;
                path = new File(external, GameConfig.DESTINATION);
            }
            if (GameConfig.TREE) return TreeImport.installed(path) ? path : null;
            String[] names = path.list();
            if (names == null) return null;
            Map<String, String> present = new HashMap<>();
            for (String name : names) present.put(DataFiles.key(name), name);
            for (DataFiles.Spec spec : GameConfig.FILES) {
                String name = present.get(DataFiles.key(spec.name));
                if (name == null || !new File(path, name).isFile()) return null;
            }
            return path;
        }
        if (path.isFile() && (GameConfig.TRUST_EXISTING || verified(path, GameConfig.FILES[0]))) return path;
        return legacy();
    }

    private boolean ready() {
        return !importing && installed() != null;
    }

    private void launch() {
        if (importing) return;
        File data = installed();
        if (data == null) return;
        Intent game = new Intent(this, GameActivity.class);
        game.putExtra("game_data", data.getAbsolutePath());
        game.putExtra("profile", getIntent().getBooleanExtra("profile", false));
        startActivity(game);
        if (GameConfig.AUTO_PLAY) finish();
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if ((request != FILE && request != FOLDER && request != ZIP) || result != RESULT_OK
                || data == null || (data.getData() == null && data.getClipData() == null) || importing) return;
        lastProgress = 0;
        progress = null;
        importing = true;
        lastResult = null;
        refresh(null);
        IMPORTS.execute(() -> {
            String detail = null;
            try {
                if (request == FOLDER) importTree(data.getData());
                else if (request == ZIP) importZip(data.getData());
                else importDocuments(data);
            } catch (IOException | SecurityException | IllegalArgumentException error) {
                detail = error.getMessage() == null ? "Cannot import the selected files." : error.getMessage();
            }
            String message = detail;
            runOnUiThread(() -> {
                importing = false;
                progress = null;
                lastResult = message;
                ImportActivity active = foreground.get();
                if (active == null) return;
                active.refresh(message);
                if (message == null && GameConfig.AUTO_PLAY && active.ready()) active.launch();
            });
        });
    }

    private DataFiles.Entry document(Uri uri) {
        String name = "Selected file";
        long size = -1;
        try (Cursor cursor = getContentResolver().query(uri, new String[]{OpenableColumns.DISPLAY_NAME,
                                                        OpenableColumns.SIZE}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                String reported = cursor.getString(0);
                if (reported != null && TreeImport.safePath(reported)) name = reported;
                if (!cursor.isNull(1)) size = cursor.getLong(1);
            }
        }
        return new DataFiles.Entry(name, size, () -> getContentResolver().openInputStream(uri));
    }

    private void importDocuments(Intent data) throws IOException {
        Map<String, DataFiles.Entry> entries = new LinkedHashMap<>();
        ClipData selection = data.getClipData();
        if (selection == null) entries.put("0", document(data.getData()));
        else {
            if (selection.getItemCount() > TreeImport.FILE_LIMIT) throw new IOException("Choose fewer files.");
            for (int i = 0; i < selection.getItemCount(); ++i) {
                Uri uri = selection.getItemAt(i).getUri();
                if (uri != null) entries.put(Integer.toString(i), document(uri));
            }
        }
        install(entries);
    }

    private void installSingle(TreeImport.Plan plan) throws IOException {
        DataFiles.Spec spec = GameConfig.FILES[0];
        if (GameConfig.DECODER == null) {
            File path = target();
            if (path == null) throw new IOException("Android could not open app storage.");
            plan.copy(spec, path);
            return;
        }
        int next = 1 - slots().getInt(GameConfig.SLOT_KEY, 0);
        File verified = File.createTempFile(".verified-", ".tmp", getCacheDir());
        try {
            plan.copy(spec, verified);
            try (InputStream input = new FileInputStream(verified)) {
                GameConfig.DECODER.unpack(input, slot(next));
            }
            if (!slots().edit().putInt(GameConfig.SLOT_KEY, next).commit())
                throw new IOException("Cannot save the imported data selection.");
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
                install(TreeImport.zipEntries(zip));
            }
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
        Map<String, DataFiles.Entry> entries = new LinkedHashMap<>();
        ArrayDeque<Folder> pending = new ArrayDeque<>();
        HashSet<String> visited = new HashSet<>();
        String root = DocumentsContract.getTreeDocumentId(tree);
        pending.add(new Folder(root, ""));
        visited.add(root);
        while (!pending.isEmpty()) {
            Folder folder = pending.remove();
            Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, folder.id);
            try (Cursor cursor = getContentResolver().query(children, new String[]{
                    DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                    DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                    DocumentsContract.Document.COLUMN_MIME_TYPE,
                    DocumentsContract.Document.COLUMN_SIZE}, null, null, null)) {
                while (cursor != null && cursor.moveToNext()) {
                    String name = cursor.getString(1);
                    String id = cursor.getString(0);
                    if (id == null || name == null || name.contains("/") || !TreeImport.safePath(name)) continue;
                    String path = folder.prefix + name;
                    if (DocumentsContract.Document.MIME_TYPE_DIR.equals(cursor.getString(2))) {
                        if (visited.add(id)) pending.add(new Folder(id, path + "/"));
                    } else if (!entries.containsKey(path)) {
                        Uri uri = DocumentsContract.buildDocumentUriUsingTree(tree, id);
                        long size = cursor.isNull(3) ? -1 : cursor.getLong(3);
                        entries.put(path, new DataFiles.Entry(path, size, () -> getContentResolver().openInputStream(uri)));
                    }
                    if (visited.size() > TreeImport.FOLDER_LIMIT || entries.size() > TreeImport.FILE_LIMIT)
                        throw new IOException("Choose a smaller folder containing the game files.");
                }
            }
        }
        install(entries);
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

    private void install(Map<String, DataFiles.Entry> files) throws IOException {
        TreeImport.Plan plan = TreeImport.plan(files, GameConfig.FILES, GameConfig.OTHER_EDITIONS);
        if (!fileset()) {
            installSingle(plan);
            return;
        }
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
            TreeImport.copy(files, plan, staged, this::copying);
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
    }

    private static void remove(File file) {
        File[] children = file.listFiles();
        if (children != null) for (File child : children) remove(child);
        file.delete();
    }
}
