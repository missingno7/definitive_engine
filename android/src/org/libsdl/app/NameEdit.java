package org.libsdl.app;

import android.content.Context;
import android.text.InputType;
import android.view.KeyEvent;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputConnectionWrapper;

/** Keep SDL's IME connection and specialize the editor action for a name. */
public final class NameEdit extends SDLDummyEdit {
    public NameEdit(Context context) {
        super(context);
    }

    @Override public InputConnection onCreateInputConnection(EditorInfo info) {
        InputConnection connection = super.onCreateInputConnection(info);
        if (!SDLActivity.nativeGetHintBoolean("DEF_NAME_INPUT", false)) return connection;
        info.inputType &= ~(InputType.TYPE_TEXT_FLAG_MULTI_LINE | InputType.TYPE_TEXT_FLAG_AUTO_CORRECT
                | InputType.TYPE_MASK_VARIATION);
        // Samsung's keyboard offers words in spite of NO_SUGGESTIONS, except for a visible password.
        info.inputType |= InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD;
        info.imeOptions = (info.imeOptions & ~EditorInfo.IME_MASK_ACTION) | EditorInfo.IME_ACTION_DONE
                | EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING | EditorInfo.IME_FLAG_NO_EXTRACT_UI
                | EditorInfo.IME_FLAG_NO_FULLSCREEN;
        return new InputConnectionWrapper(connection, false) {
            @Override public boolean performEditorAction(int action) {
                if (action != EditorInfo.IME_ACTION_DONE) return super.performEditorAction(action);
                SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_ENTER);
                SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_ENTER);
                return true;
            }
        };
    }
}
