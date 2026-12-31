package definitive.android;

import android.content.Context;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.media.AudioManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.os.SystemClock;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.window.OnBackInvokedCallback;
import android.window.OnBackInvokedDispatcher;
import java.io.File;
import java.util.ArrayList;
import java.util.List;
import org.libsdl.app.SDLActivity;

public final class GameActivity extends SDLActivity {
    private final Handler input = new Handler(Looper.getMainLooper());
    private Runnable unregisterBack;

    @android.annotation.TargetApi(33)
    private static final class PredictiveBack {
        static Runnable register(GameActivity activity) {
            OnBackInvokedDispatcher dispatcher = activity.getOnBackInvokedDispatcher();
            OnBackInvokedCallback callback = activity::forwardBack;
            dispatcher.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, callback);
            return () -> dispatcher.unregisterOnBackInvokedCallback(callback);
        }
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (GameConfig.FORWARD_BACK && Build.VERSION.SDK_INT >= 33) unregisterBack = PredictiveBack.register(this);
        if (GameConfig.IMMERSIVE) hideBars();
    }

    @Override protected String[] getLibraries() {
        return GameConfig.LIBRARIES;
    }

    @Override protected String[] getArguments() {
        if (GameConfig.NATIVE_AUDIO_RATE) {
            AudioManager audio = (AudioManager) getSystemService(Context.AUDIO_SERVICE);
            if (audio != null) {
                String rate = audio.getProperty(AudioManager.PROPERTY_OUTPUT_SAMPLE_RATE);
                if (rate != null) nativeSetenv("SDL_AUDIO_FREQUENCY", rate);
            }
        }
        List<String> arguments = new ArrayList<>();
        if (GameConfig.DEBUG && !GameConfig.DEBUG_TRIGGER.isEmpty()
                && new File(getFilesDir(), GameConfig.DEBUG_TRIGGER).isFile()) {
            for (String[] row : GameConfig.DEBUG_ARGUMENTS) {
                if (row[0].isEmpty() || new File(getFilesDir(), row[0]).isFile()) {
                    for (int i = 1; i < row.length; ++i) arguments.add(resolveFiles(row[i]));
                }
            }
            return arguments.toArray(new String[0]);
        }
        if (!GameConfig.PROFILE_FLAG.isEmpty() && getIntent().getBooleanExtra("profile", false)) {
            arguments.add(GameConfig.PROFILE_FLAG);
        }
        for (String value : GameConfig.ARGUMENTS) {
            if (value.equals("{data}")) value = getIntent().getStringExtra("game_data");
            if (value != null) arguments.add(resolveFiles(value));
        }
        return arguments.toArray(new String[0]);
    }

    private String resolveFiles(String argument) {
        return argument.replace("{files}", getFilesDir().getAbsolutePath());
    }

    @Override public void setRequestedOrientation(int orientation) {
        super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused && GameConfig.IMMERSIVE) hideBars();
    }

    @Override @SuppressWarnings("deprecation") public void onBackPressed() {
        if (GameConfig.FORWARD_BACK) forwardBack();
        else super.onBackPressed();
    }

    private void forwardBack() {
        key(KeyEvent.ACTION_DOWN);
        input.postDelayed(() -> key(KeyEvent.ACTION_UP), 120);
    }

    private void key(int action) {
        KeyEvent event = new KeyEvent(SystemClock.uptimeMillis(), SystemClock.uptimeMillis(),
                                      action, KeyEvent.KEYCODE_BACK, 0);
        if (mSurface != null) mSurface.onKey(mSurface, KeyEvent.KEYCODE_BACK, event);
        else super.dispatchKeyEvent(event);
    }

    // Before Android 11 the window's frame keeps the space it gave the status bar
    // in its first layout, and the game's surface starts below it.
    private void fillWindow() {
        getWindow().setBackgroundDrawableResource(android.R.color.black);
        View frame = ((ViewGroup) getWindow().getDecorView()).getChildAt(0);
        if (frame == null) return;
        frame.setFitsSystemWindows(false);
        frame.setPadding(0, 0, 0, 0);
    }

    @SuppressWarnings("deprecation")
    private void hideBars() {
        if (Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                controller.hide(WindowInsets.Type.systemBars());
                controller.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            fillWindow();
            getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }

    @Override protected void onDestroy() {
        input.removeCallbacksAndMessages(null);
        if (unregisterBack != null) unregisterBack.run();
        super.onDestroy();
        if (isFinishing()) Process.killProcess(Process.myPid());
    }

    @Override public void finish() {
        if (!GameConfig.PROBLEM_FILE.isEmpty() && new File(getFilesDir(), GameConfig.PROBLEM_FILE).isFile()) {
            startActivity(new Intent(this, ImportActivity.class));
        }
        super.finish();
    }
}
