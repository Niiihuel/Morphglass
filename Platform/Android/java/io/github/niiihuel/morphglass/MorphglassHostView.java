//
//  Created by ktiays on 2026/11/18.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

package io.github.niiihuel.morphglass;

import android.annotation.TargetApi;
import android.content.Context;
import android.content.res.Configuration;
import android.graphics.Insets;
import android.graphics.Rect;
import android.hardware.display.DisplayManager;
import android.os.Build;
import android.text.InputType;
import android.text.TextUtils;
import android.util.SparseArray;
import android.view.Choreographer;
import android.view.Display;
import android.view.HapticFeedbackConstants;
import android.view.InputDevice;
import android.view.KeyCharacterMap;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.PointerIcon;
import android.view.RoundedCorner;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewStructure;
import android.view.WindowInsets;
import android.view.WindowInsetsAnimation;
import android.view.accessibility.AccessibilityNodeProvider;
import android.view.autofill.AutofillManager;
import android.view.autofill.AutofillValue;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;
import java.util.List;

public class MorphglassHostView extends SurfaceView implements SurfaceHolder.Callback, Choreographer.FrameCallback {
    public interface HostDelegate {
        void onAttachSurface(long nativeHandle, Surface surface, int width, int height);
        void onResizeSurface(long nativeHandle, int width, int height);
        void onDetachSurface(long nativeHandle);
        // How many seconds later it needs the next one: 0 for the next frame, negative for none.
        double onTick(long nativeHandle, double frameTimeSeconds);
        void onUpdateEnvironment(
            long nativeHandle,
            double displayScale,
            boolean systemDarkMode,
            boolean rightToLeft,
            double safeTop,
            double safeLeft,
            double safeBottom,
            double safeRight,
            double displayCornerRadius
        );
        void onPointerEvent(
            long nativeHandle,
            int phase,
            int pointerId,
            int kind,
            double xPoints,
            double yPoints,
            double pressure,
            int buttonBits,
            int modifierBits,
            double eventTimeSeconds
        );
        void onHoverEvent(
            long nativeHandle,
            double xPoints,
            double yPoints,
            boolean exited,
            int modifierBits,
            double eventTimeSeconds
        );
        void onScrollWheelEvent(
            long nativeHandle,
            double xPoints,
            double yPoints,
            double deltaXPoints,
            double deltaYPoints,
            int modifierBits,
            double eventTimeSeconds
        );
        // key: Morphglass's Key. characters: what the key types with its modifiers, empty for none.
        void onKeyEvent(
            long nativeHandle, int key, boolean pressed, boolean repeats, int modifierBits, String characters
        );
        void onInsertText(long nativeHandle, String text);
        void onSetMarkedText(long nativeHandle, String text, int caret);
        void onUnmarkText(long nativeHandle);
        void onStatusBarStyleChanged(int statusBarStyle);
        void onHomeIndicatorAutoHiddenChanged(boolean autoHidden);
    }

    private final HostDelegate delegate;
    private long nativeHandle;
    private boolean frameCallbackPosted;
    // When the display shows the frame that is being made, how long it takes from one refresh to the next, and when the
    // system needs the frame for that, in nanoseconds of the clock of its own time. 0 when the system does not say. The
    // native host reads them.
    private long presentationTimeNanos;
    private long refreshIntervalNanos;
    private long frameDeadlineNanos;
    private final TimedFrame timedFrame =
        Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU ? new TimedFrame() : null;
    // Before Android 13, once there is a surface.
    private FrameTimes frameTimes;
    private final DisplayManager.DisplayListener displayListener = new DisplayManager.DisplayListener() {
        @Override
        public void onDisplayAdded(int displayId) {}

        @Override
        public void onDisplayRemoved(int displayId) {}

        @Override
        public void onDisplayChanged(int displayId) {
            updateFrameTimes();
        }
    };
    // The rate asked of the display, 0 for the system's choice, how many frames in a row moved something, and the last.
    private float requestedFrameRate;
    private int movingFrames;
    private long lastMovingFrameNanos;

    // Null until the native host connects.
    private HostAccessibility accessibility;

    // The native text input, until it is gone.
    private long textInput;
    // The one the system may fill now, by its number, and what it says.
    private int autofillField = -1;
    private String autofillText;
    private boolean textInputActive;
    private boolean textInputSecure;
    private int textInputBatches;
    // The accent a dead key typed, waiting for its letter.
    private int pendingAccent;

    private double safeTopPt;
    private double safeLeftPt;
    private double safeBottomPt;
    private double safeRightPt;
    private double displayCornerRadiusPt;

    public MorphglassHostView(Context context, HostDelegate delegate) {
        super(context);
        VideoPlayer.context = context.getApplicationContext();
        FilePicker.setContext(context);
        this.delegate = delegate;
        setFocusable(true);
        setImportantForAutofill(IMPORTANT_FOR_AUTOFILL_YES);
        setFocusableInTouchMode(true);
        // Android would darken the whole view after a key; the components show their own focus.
        setDefaultFocusHighlightEnabled(false);
        getHolder().addCallback(this);
        setOnApplyWindowInsetsListener((v, insets) -> {
            applyInsets(insets);
            return insets;
        });
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            // The page goes along with the keyboard. The end of its way comes first, to the listener above, and its
            // start here, before the next frame.
            setWindowInsetsAnimationCallback(
                new WindowInsetsAnimation.Callback(WindowInsetsAnimation.Callback.DISPATCH_MODE_CONTINUE_ON_SUBTREE) {
                    @Override
                    public WindowInsets onProgress(WindowInsets insets, List<WindowInsetsAnimation> running) {
                        applyInsets(insets);
                        return insets;
                    }

                    @Override
                    public void onEnd(WindowInsetsAnimation animation) {
                        requestApplyInsets();
                    }
                }
            );
        }
    }

    public void setNativeHandle(long handle) {
        this.nativeHandle = handle;
        if (handle != 0) {
            pushEnvironment();
            requestApplyInsets();
            scheduleFrame();
        }
    }

    public long getNativeHandle() {
        return nativeHandle;
    }

    public void scheduleFrame() {
        if (!frameCallbackPosted && nativeHandle != 0) {
            frameCallbackPosted = true;
            // One that waits for a timer would come later.
            Choreographer.getInstance().removeFrameCallback(this);
            if (timedFrame != null) {
                timedFrame.post();
            } else {
                Choreographer.getInstance().postFrameCallback(this);
            }
        }
    }

    public void performMorphglassHaptic(int kind, double intensity) {
        if (intensity <= 0.05) {
            return;
        }
        int feedbackConstant = HapticFeedbackConstants.CLOCK_TICK;
        switch (kind) {
            case 0: // Light
            case 3: // Soft
            case 5: // Selection
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
                    feedbackConstant = HapticFeedbackConstants.SEGMENT_TICK;
                } else {
                    feedbackConstant = HapticFeedbackConstants.CLOCK_TICK;
                }
                break;
            case 1: // Medium
                feedbackConstant = HapticFeedbackConstants.KEYBOARD_TAP;
                break;
            case 10: // PressUp
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O_MR1) {
                    feedbackConstant = HapticFeedbackConstants.VIRTUAL_KEY_RELEASE;
                } else {
                    feedbackConstant = HapticFeedbackConstants.CLOCK_TICK;
                }
                break;
            case 2: // Heavy
            case 4: // Rigid
            case 9: // PressDown, which is of what is held
                feedbackConstant = HapticFeedbackConstants.LONG_PRESS;
                break;
            case 6: // Success
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                    feedbackConstant = HapticFeedbackConstants.CONFIRM;
                } else {
                    feedbackConstant = HapticFeedbackConstants.KEYBOARD_TAP;
                }
                break;
            case 7: // Warning
            case 8: // Error
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                    feedbackConstant = HapticFeedbackConstants.REJECT;
                } else {
                    feedbackConstant = HapticFeedbackConstants.LONG_PRESS;
                }
                break;
            default:
                break;
        }
        performHapticFeedback(feedbackConstant);
    }

    // Called by the native host, which it keeps connected until the handle goes.
    HostAccessibility connectAccessibility(long handle) {
        accessibility = new HostAccessibility(this, handle);
        return accessibility;
    }

    @Override
    public AccessibilityNodeProvider getAccessibilityNodeProvider() {
        return accessibility != null ? accessibility : super.getAccessibilityNodeProvider();
    }

    public void setDrawsPointer(boolean draws) {
        setPointerIcon(draws ? PointerIcon.getSystemIcon(getContext(), PointerIcon.TYPE_NULL) : null);
    }

    // Where the selection starts and ends, the same of the composition (-1 without one), and TextInputTraits.
    // Null when nothing takes text.
    private static native int[] textState(long handle);
    private static native String textIn(long handle, int start, int end);
    private static native void deleteText(long handle, int start, int end);
    private static native void selectText(long handle, int start, int end);
    private static native void markText(long handle, int start, int end);
    private static native boolean performAction(long handle, String action);

    // The fields that say what they are: the number of each, its frame in points, and whether it is secret.
    private static native float[] fillableFields(long handle);
    private static native int focusedField(long handle);
    private static native String fieldHint(long handle, int field);
    private static native void fillField(long handle, int field, String text);

    // The page makes room for the keyboard, whose height comes in points.
    private static native void keyboardMoved(long handle, double height);

    // The native bridge calls the ones below.
    void connectTextInput(long handle) {
        textInput = handle;
    }

    private int[] textState() {
        return textInput != 0 ? textState(textInput) : null;
    }

    void reportSelection() {
        final int[] state = textInputBatches == 0 ? textState() : null;
        if (state != null) {
            getContext().getSystemService(InputMethodManager.class)
                .updateSelection(this, state[0], state[1], state[2], state[3]);
        }
        // What the system offers follows what is typed.
        final AutofillManager autofill = autofillField >= 0 ? autofill() : null;
        if (autofill != null) {
            final String text = textIn(textInput, 0, Integer.MAX_VALUE);
            if (!text.equals(autofillText)) {
                autofillText = text;
                autofill.notifyValueChanged(this, autofillField, AutofillValue.forText(text));
            }
        }
    }

    // MARK: What the system saved for the fields
    //
    // shortcut: it fills them, and does not offer to save what was typed, which needs to know when a form is
    // done; add it when an application asks for it.

    private AutofillManager autofill() {
        final AutofillManager manager = getContext().getSystemService(AutofillManager.class);
        return textInput != 0 && manager != null && manager.isEnabled() ? manager : null;
    }

    private void followAutofillField() {
        final AutofillManager manager = autofill();
        if (manager == null) {
            return;
        }
        final int field = textInputActive ? focusedField(textInput) : -1;
        if (field == autofillField) {
            return;
        }
        if (autofillField >= 0) {
            manager.notifyViewExited(this, autofillField);
        }
        autofillField = field;
        autofillText = null;
        final float[] fields = field >= 0 ? fillableFields(textInput) : new float[0];
        for (int i = 0; i < fields.length; i += 6) {
            if ((int) fields[i] == field) {
                final int[] origin = new int[2];
                getLocationOnScreen(origin);
                final Rect frame = frameOf(fields, i);
                frame.offset(origin[0], origin[1]);
                manager.notifyViewEntered(this, field, frame);
            }
        }
    }

    private Rect frameOf(float[] fields, int at) {
        final float d = getResources().getDisplayMetrics().density;
        return new Rect(
            Math.round(fields[at + 1] * d),
            Math.round(fields[at + 2] * d),
            Math.round((fields[at + 1] + fields[at + 3]) * d),
            Math.round((fields[at + 2] + fields[at + 4]) * d)
        );
    }

    @Override
    public void onProvideAutofillVirtualStructure(ViewStructure structure, int flags) {
        structure.setClassName(getClass().getName());
        final float[] fields = textInput != 0 ? fillableFields(textInput) : new float[0];
        final int first = structure.addChildCount(fields.length / 6);
        for (int i = 0; i < fields.length; i += 6) {
            final int number = (int) fields[i];
            final boolean secret = fields[i + 5] != 0;
            final Rect frame = frameOf(fields, i);
            final ViewStructure child = structure.newChild(first + i / 6);
            child.setAutofillId(structure.getAutofillId(), number);
            child.setAutofillType(AUTOFILL_TYPE_TEXT);
            child.setAutofillHints(new String[] {fieldHint(textInput, number)});
            child.setClassName("android.widget.EditText");
            child.setDimens(frame.left, frame.top, 0, 0, frame.width(), frame.height());
            child.setVisibility(VISIBLE);
            child.setFocusable(true);
            child.setFocused(number == autofillField);
            child.setDataIsSensitive(secret);
            child.setInputType(
                InputType.TYPE_CLASS_TEXT | (secret ? InputType.TYPE_TEXT_VARIATION_PASSWORD : 0)
            );
        }
    }

    @Override
    public void autofill(SparseArray<AutofillValue> values) {
        final AutofillManager manager = autofill();
        for (int i = 0; manager != null && i < values.size(); ++i) {
            final AutofillValue value = values.valueAt(i);
            if (value.isText()) {
                fillField(textInput, values.keyAt(i), value.getTextValue().toString());
                manager.notifyValueChanged(this, values.keyAt(i), value);
            }
        }
    }

    void showKeyboard() {
        getContext().getSystemService(InputMethodManager.class).showSoftInput(this, 0);
    }

    // A responder began to take text (active), or stopped, or needs the keyboard to start over.
    // The text may have a keyboard of the application's instead.
    void restartTextInput(boolean active, boolean secure, boolean showsKeyboard) {
        textInputActive = active;
        textInputSecure = secure;
        textInputBatches = 0;
        pendingAccent = 0;
        final InputMethodManager manager = getContext().getSystemService(InputMethodManager.class);
        if (manager == null) {
            return;
        }
        if (active) {
            requestFocus();
        }
        manager.restartInput(this);
        followAutofillField();
        if (showsKeyboard) {
            manager.showSoftInput(this, 0);
        } else {
            manager.hideSoftInputFromWindow(getWindowToken(), 0);
        }
    }

    @Override
    public boolean onCheckIsTextEditor() {
        return textInputActive;
    }

    @Override
    public InputConnection onCreateInputConnection(EditorInfo info) {
        final int[] state = textInputActive ? textState() : null;
        if (state == null) {
            return null;
        }
        info.inputType = inputTypeFor(state[4], state[6], state[7] != 0);
        info.imeOptions = actionFor(state[5]) | EditorInfo.IME_FLAG_NO_EXTRACT_UI |
            EditorInfo.IME_FLAG_NO_FULLSCREEN;
        info.initialSelStart = state[0];
        info.initialSelEnd = state[1];
        final Connection connection = new Connection();
        info.initialCapsMode = connection.getCursorCapsMode(info.inputType);
        return connection;
    }

    // For the numbers of KeyboardType and AutocapitalizationType.
    private int inputTypeFor(int keyboard, int capitalization, boolean corrects) {
        switch (keyboard) {
            case 4: // NumberPad
                return InputType.TYPE_CLASS_NUMBER |
                    (textInputSecure ? InputType.TYPE_NUMBER_VARIATION_PASSWORD : 0);
            case 5: // PhonePad
                return InputType.TYPE_CLASS_PHONE;
            case 7: // DecimalPad
                return InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL;
            default:
                break;
        }
        int type = InputType.TYPE_CLASS_TEXT;
        if (textInputSecure) {
            return type | InputType.TYPE_TEXT_VARIATION_PASSWORD;
        }
        if (keyboard == 3) { // URL
            return type | InputType.TYPE_TEXT_VARIATION_URI;
        }
        if (keyboard == 6) { // EmailAddress
            return type | InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS;
        }
        final int[] capitals = {
            0,
            InputType.TYPE_TEXT_FLAG_CAP_WORDS,
            InputType.TYPE_TEXT_FLAG_CAP_SENTENCES,
            InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS
        };
        return type | capitals[capitalization] |
            (corrects ? InputType.TYPE_TEXT_FLAG_AUTO_CORRECT : InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
    }

    // For the numbers of ReturnKeyType.
    private static int actionFor(int returnKey) {
        switch (returnKey) {
            case 0: // Default
                return EditorInfo.IME_ACTION_NONE;
            case 3: // Next
            case 8: // Continue
                return EditorInfo.IME_ACTION_NEXT;
            case 5: // Search
                return EditorInfo.IME_ACTION_SEARCH;
            case 6: // Send
                return EditorInfo.IME_ACTION_SEND;
            case 7: // Done
                return EditorInfo.IME_ACTION_DONE;
            default:
                return EditorInfo.IME_ACTION_GO;
        }
    }

    // What the keyboard sends. The text lives in Morphglass, not in this connection.
    private final class Connection extends BaseInputConnection {
        Connection() {
            super(MorphglassHostView.this, true);
        }

        @Override
        public boolean commitText(CharSequence text, int newCursorPosition) {
            if (nativeHandle == 0) {
                return false;
            }
            if ("\n".contentEquals(text)) {
                delegate.onUnmarkText(nativeHandle);
                sendKey(KEY_RETURN);
            } else {
                delegate.onInsertText(nativeHandle, text.toString());
            }
            return true;
        }

        @Override
        public boolean setComposingText(CharSequence text, int newCursorPosition) {
            if (nativeHandle == 0) {
                return false;
            }
            // Positive positions count from the text's end, the others from its start.
            final int caret = newCursorPosition > 0 ? text.length() + newCursorPosition - 1 : newCursorPosition;
            delegate.onSetMarkedText(
                nativeHandle, text.toString(), Math.max(0, Math.min(caret, text.length()))
            );
            return true;
        }

        @Override
        public boolean finishComposingText() {
            if (nativeHandle != 0) {
                delegate.onUnmarkText(nativeHandle);
            }
            return true;
        }

        @Override
        public boolean setComposingRegion(int start, int end) {
            if (textInput == 0) {
                return false;
            }
            markText(textInput, start, end);
            return true;
        }

        @Override
        public boolean setSelection(int start, int end) {
            if (textInput == 0) {
                return false;
            }
            selectText(textInput, start, end);
            return true;
        }

        @Override
        public CharSequence getTextBeforeCursor(int length, int flags) {
            final int[] state = textState();
            return state != null ? textIn(textInput, Math.max(0, state[0] - length), state[0]) : null;
        }

        @Override
        public CharSequence getTextAfterCursor(int length, int flags) {
            final int[] state = textState();
            // All of it may be asked for.
            return state != null
                ? textIn(textInput, state[1], (int) Math.min((long) state[1] + length, Integer.MAX_VALUE))
                : null;
        }

        @Override
        public CharSequence getSelectedText(int flags) {
            final int[] state = textState();
            return state != null && state[0] < state[1] ? textIn(textInput, state[0], state[1]) : null;
        }

        @Override
        public int getCursorCapsMode(int modes) {
            // The end of a word or of a sentence that decides it is right before the caret.
            final CharSequence before = getTextBeforeCursor(64, 0);
            return before != null ? TextUtils.getCapsMode(before, before.length(), modes) : 0;
        }

        // Around the selection and the composition, which stay.
        @Override
        public boolean deleteSurroundingText(int before, int after) {
            final int[] state = textState();
            if (state == null) {
                return false;
            }
            final int start = state[2] < 0 ? state[0] : Math.min(state[0], state[2]);
            final int end = Math.max(state[1], state[3]);
            if (after > 0) {
                deleteText(textInput, end, end + after);
            }
            if (before > 0) {
                deleteText(textInput, Math.max(0, start - before), start);
            }
            return true;
        }

        @Override
        public boolean deleteSurroundingTextInCodePoints(int before, int after) {
            final CharSequence head = getTextBeforeCursor(before * 2, 0);
            final CharSequence tail = getTextAfterCursor(after * 2, 0);
            if (head == null || tail == null) {
                return false;
            }
            final int points = Character.codePointCount(head, 0, head.length());
            final int start = Character.offsetByCodePoints(head, 0, Math.max(0, points - before));
            final int end = Character.offsetByCodePoints(
                tail, 0, Math.min(after, Character.codePointCount(tail, 0, tail.length()))
            );
            return deleteSurroundingText(head.length() - start, end);
        }

        @Override
        public boolean beginBatchEdit() {
            ++textInputBatches;
            return true;
        }

        @Override
        public boolean endBatchEdit() {
            textInputBatches = Math.max(0, textInputBatches - 1);
            reportSelection();
            return textInputBatches > 0;
        }

        // From the keyboard's own editing panel.
        @Override
        public boolean performContextMenuAction(int identifier) {
            final String action = identifier == android.R.id.selectAll ? "selectAll"
                : identifier == android.R.id.cut ? "cut"
                : identifier == android.R.id.copy ? "copy"
                : identifier == android.R.id.paste ? "paste"
                : identifier == android.R.id.undo ? "undo"
                : identifier == android.R.id.redo ? "redo" : null;
            return action != null && textInput != 0 && performAction(textInput, action);
        }

        @Override
        public boolean performEditorAction(int action) {
            sendKey(KEY_RETURN);
            return true;
        }
    }

    private static final int KEY_RETURN = 2;
    private static final int KEY_DELETE = 9;
    private static final int KEY_FORWARD_DELETE = 10;

    private void sendKey(int key) {
        delegate.onKeyEvent(nativeHandle, key, true, false, 0, "");
        delegate.onKeyEvent(nativeHandle, key, false, false, 0, "");
    }

    // Morphglass's Key for a key code; 0 for a key that has none.
    private static int keyForKeyCode(int keyCode) {
        switch (keyCode) {
            case KeyEvent.KEYCODE_ESCAPE:
                return 1;
            case KeyEvent.KEYCODE_DPAD_CENTER:
            case KeyEvent.KEYCODE_ENTER:
            case KeyEvent.KEYCODE_NUMPAD_ENTER:
                return KEY_RETURN;
            case KeyEvent.KEYCODE_SPACE:
                return 3;
            case KeyEvent.KEYCODE_TAB:
                return 4;
            case KeyEvent.KEYCODE_DPAD_LEFT:
                return 5;
            case KeyEvent.KEYCODE_DPAD_RIGHT:
                return 6;
            case KeyEvent.KEYCODE_DPAD_UP:
                return 7;
            case KeyEvent.KEYCODE_DPAD_DOWN:
                return 8;
            case KeyEvent.KEYCODE_DEL:
                return KEY_DELETE;
            case KeyEvent.KEYCODE_FORWARD_DEL:
                return KEY_FORWARD_DELETE;
            case KeyEvent.KEYCODE_MOVE_HOME:
                return 11;
            case KeyEvent.KEYCODE_MOVE_END:
                return 12;
            case KeyEvent.KEYCODE_MENU:
                return 13;
            case KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE:
                return 14;
            default:
                return 0;
        }
    }

    private boolean handleKey(KeyEvent event) {
        if (nativeHandle == 0) {
            return false;
        }
        final int key = keyForKeyCode(event.getKeyCode());
        final boolean shortcut = event.isCtrlPressed() || event.isMetaPressed();
        // A shortcut names its key without the modifiers that make it one.
        final int typed = event.getUnicodeChar(shortcut ? 0 : event.getMetaState());
        if (key == 0 && typed == 0) {
            return false;
        }
        final boolean pressed = event.getAction() == KeyEvent.ACTION_DOWN;
        final boolean accent = (typed & KeyCharacterMap.COMBINING_ACCENT) != 0;
        final boolean prints = !accent && !Character.isISOControl(typed);
        delegate.onKeyEvent(
            nativeHandle,
            key,
            pressed,
            event.getRepeatCount() > 0,
            extractModifiers(event.getMetaState()),
            prints ? new String(Character.toChars(typed)) : ""
        );
        if (!pressed || shortcut || !textInputActive) {
            return true;
        }
        if (accent) {
            pendingAccent = typed & KeyCharacterMap.COMBINING_ACCENT_MASK;
        } else if (prints) {
            final int composed = pendingAccent != 0 ? KeyCharacterMap.getDeadChar(pendingAccent, typed) : 0;
            pendingAccent = 0;
            delegate.onInsertText(nativeHandle, new String(Character.toChars(composed != 0 ? composed : typed)));
        }
        return true;
    }

    @Override
    public boolean onKeyDown(int keyCode, KeyEvent event) {
        return handleKey(event) || super.onKeyDown(keyCode, event);
    }

    @Override
    public boolean onKeyUp(int keyCode, KeyEvent event) {
        return handleKey(event) || super.onKeyUp(keyCode, event);
    }

    public void onStatusBarStyleFromNative(int style) {
        delegate.onStatusBarStyleChanged(style);
    }

    public void onHomeIndicatorAutoHiddenFromNative(boolean autoHidden) {
        delegate.onHomeIndicatorAutoHiddenChanged(autoHidden);
    }

    // The native host asks for it when it connects.
    public boolean isTelevision() {
        return (getResources().getConfiguration().uiMode & Configuration.UI_MODE_TYPE_MASK)
            == Configuration.UI_MODE_TYPE_TELEVISION;
    }

    private double currentDensity() {
        if (isTelevision()) {
            // Its scene is as tall on every screen.
            return getResources().getDisplayMetrics().heightPixels / 1080.0;
        }
        final float d = getResources().getDisplayMetrics().density;
        return d > 0f ? d : 1.0;
    }

    private void applyInsets(WindowInsets insets) {
        if (insets == null) {
            return;
        }
        final double density = currentDensity();
        final int keyboard;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            final Insets bars = insets.getInsets(
                WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout()
            );
            keyboard = insets.getInsets(WindowInsets.Type.ime()).bottom;
            safeTopPt = bars.top / density;
            safeLeftPt = bars.left / density;
            safeBottomPt = bars.bottom / density;
            safeRightPt = bars.right / density;
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                final RoundedCorner topLeft = insets.getRoundedCorner(RoundedCorner.POSITION_TOP_LEFT);
                displayCornerRadiusPt = topLeft != null ? (topLeft.getRadius() / density) : 0.0;
            }
        } else {
            safeTopPt = insets.getSystemWindowInsetTop() / density;
            safeLeftPt = insets.getSystemWindowInsetLeft() / density;
            final int bottom = insets.getSystemWindowInsetBottom();
            final int bar = Math.min(insets.getStableInsetBottom(), bottom);
            safeBottomPt = bar / density;
            keyboard = bottom > bar ? bottom : 0;
            safeRightPt = insets.getSystemWindowInsetRight() / density;
            displayCornerRadiusPt = 0.0;
        }
        pushEnvironment();
        if (textInput != 0) {
            keyboardMoved(textInput, keyboard / density);
        }
    }

    public void pushEnvironment() {
        if (nativeHandle == 0) {
            return;
        }
        final Configuration config = getResources().getConfiguration();
        final boolean darkMode = (config.uiMode & Configuration.UI_MODE_NIGHT_MASK)
            == Configuration.UI_MODE_NIGHT_YES;
        final boolean rtl = config.getLayoutDirection() == View.LAYOUT_DIRECTION_RTL;
        delegate.onUpdateEnvironment(
            nativeHandle,
            currentDensity(),
            darkMode,
            rtl,
            safeTopPt,
            safeLeftPt,
            safeBottomPt,
            safeRightPt,
            displayCornerRadiusPt
        );
    }

    @Override
    protected void onConfigurationChanged(Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
        pushEnvironment();
        requestApplyInsets();
    }

    @Override
    protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        super.onSizeChanged(w, h, oldw, oldh);
        if (nativeHandle != 0 && w > 0 && h > 0) {
            pushEnvironment();
            delegate.onResizeSurface(nativeHandle, w, h);
            scheduleFrame();
        }
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        if (nativeHandle == 0) {
            return;
        }
        pushEnvironment();
        if (timedFrame == null) {
            getContext().getSystemService(DisplayManager.class).registerDisplayListener(displayListener, null);
            updateFrameTimes();
        }
        final android.graphics.Rect frame = holder.getSurfaceFrame();
        final int w = frame != null ? frame.width() : getWidth();
        final int h = frame != null ? frame.height() : getHeight();
        delegate.onAttachSurface(nativeHandle, holder.getSurface(), w, h);
        scheduleFrame();
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        if (nativeHandle == 0) {
            return;
        }
        pushEnvironment();
        delegate.onResizeSurface(nativeHandle, width, height);
        scheduleFrame();
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        frameCallbackPosted = false;
        requestedFrameRate = 0;
        Choreographer.getInstance().removeFrameCallback(this);
        if (timedFrame != null) {
            timedFrame.cancel();
        } else {
            getContext().getSystemService(DisplayManager.class).unregisterDisplayListener(displayListener);
        }
        if (nativeHandle != 0) {
            delegate.onDetachSurface(nativeHandle);
        }
    }

    @Override
    public void doFrame(long frameTimeNanos) {
        frameCallbackPosted = false;
        if (nativeHandle == 0) {
            return;
        }
        if (frameTimes != null) {
            presentationTimeNanos = frameTimeNanos + frameTimes.presentation;
            refreshIntervalNanos = frameTimes.interval;
            frameDeadlineNanos = frameTimeNanos + frameTimes.deadline;
        }
        final double next = delegate.onTick(nativeHandle, frameTimeNanos * 1e-9);
        if (next == 0) {
            // A caret that blinks takes a frame or two, and no higher rate.
            if (++movingFrames > 2) {
                lastMovingFrameNanos = frameTimeNanos;
                if (requestedFrameRate == 0) {
                    requestFrameRate(highestFrameRate());
                }
            }
            scheduleFrame();
        } else {
            movingFrames = 0;
            // A display that varies its rate goes back to a low one under a page that is still.
            if (frameTimeNanos - lastMovingFrameNanos > 1_000_000_000L) {
                requestFrameRate(0);
            }
        }
        if (next > 0 && !frameCallbackPosted) {
            Choreographer.getInstance().postFrameCallbackDelayed(this, (long) Math.ceil(next * 1000));
        }
    }

    // A frame with the times that the system gives it.
    @TargetApi(Build.VERSION_CODES.TIRAMISU)
    private final class TimedFrame implements Choreographer.VsyncCallback {
        void post() {
            Choreographer.getInstance().postVsyncCallback(this);
        }

        void cancel() {
            Choreographer.getInstance().removeVsyncCallback(this);
        }

        @Override
        public void onVsync(Choreographer.FrameData data) {
            final Choreographer.FrameTimeline[] timelines = data.getFrameTimelines();
            final Choreographer.FrameTimeline timeline = data.getPreferredFrameTimeline();
            presentationTimeNanos = timeline.getExpectedPresentationTimeNanos();
            frameDeadlineNanos = timeline.getDeadlineNanos();
            refreshIntervalNanos = timelines.length < 2 ? 0 :
                timelines[1].getExpectedPresentationTimeNanos() - timelines[0].getExpectedPresentationTimeNanos();
            doFrame(data.getFrameTimeNanos());
            presentationTimeNanos = 0;
            refreshIntervalNanos = 0;
            frameDeadlineNanos = 0;
        }
    }

    // Again when the display changes its rate, and with it the rest.
    private void updateFrameTimes() {
        final Display display = getDisplay();
        if (display != null && display.getRefreshRate() > 0) {
            frameTimes = new FrameTimes(
                display.getRefreshRate(), display.getAppVsyncOffsetNanos(), display.getPresentationDeadlineNanos()
            );
        }
    }

    // Without a request the system may keep the display at 60 Hz for what moves with no finger on it.
    private void requestFrameRate(float rate) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R || rate == requestedFrameRate) {
            return;
        }
        final Surface surface = getHolder().getSurface();
        if (surface.isValid()) {
            surface.setFrameRate(rate, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
            requestedFrameRate = rate;
        }
    }

    // The highest of the modes that keep the resolution.
    private float highestFrameRate() {
        final Display display = getDisplay();
        if (display == null) {
            return 0;
        }
        final Display.Mode current = display.getMode();
        float highest = current.getRefreshRate();
        for (Display.Mode mode : display.getSupportedModes()) {
            if (mode.getPhysicalWidth() == current.getPhysicalWidth() &&
                    mode.getPhysicalHeight() == current.getPhysicalHeight()) {
                highest = Math.max(highest, mode.getRefreshRate());
            }
        }
        return highest;
    }

    private static int extractModifiers(int metaState) {
        int mods = 0;
        if ((metaState & KeyEvent.META_SHIFT_ON) != 0) {
            mods |= 1;
        }
        if ((metaState & KeyEvent.META_CTRL_ON) != 0) {
            mods |= 2;
        }
        if ((metaState & KeyEvent.META_ALT_ON) != 0) {
            mods |= 4;
        }
        if ((metaState & KeyEvent.META_META_ON) != 0) {
            mods |= 8;
        }
        if ((metaState & KeyEvent.META_CAPS_LOCK_ON) != 0) {
            mods |= 16;
        }
        return mods;
    }

    private static int extractButtons(int buttonState) {
        int mask = 0;
        if ((buttonState & MotionEvent.BUTTON_PRIMARY) != 0) {
            mask |= 1;
        }
        if ((buttonState & MotionEvent.BUTTON_SECONDARY) != 0 || (buttonState & MotionEvent.BUTTON_STYLUS_SECONDARY) != 0) {
            mask |= 2;
        }
        return mask;
    }

    private static int pointerKindForTool(int toolType) {
        if (toolType == MotionEvent.TOOL_TYPE_STYLUS || toolType == MotionEvent.TOOL_TYPE_ERASER) {
            return 2; // Pen
        }
        if (toolType == MotionEvent.TOOL_TYPE_MOUSE) {
            return 0; // Mouse
        }
        return 1; // Touch
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        if (nativeHandle == 0 || event == null) {
            return false;
        }
        final double density = currentDensity();
        final int action = event.getActionMasked();
        final int actionIndex = event.getActionIndex();
        final int modifiers = extractModifiers(event.getMetaState());
        final int buttons = extractButtons(event.getButtonState());
        final int count = event.getPointerCount();

        if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
            final int id = event.getPointerId(actionIndex);
            final int kind = pointerKindForTool(event.getToolType(actionIndex));
            delegate.onPointerEvent(
                nativeHandle,
                0, // Began
                id,
                kind,
                event.getX(actionIndex) / density,
                event.getY(actionIndex) / density,
                event.getPressure(actionIndex),
                buttons,
                modifiers,
                event.getEventTime() * 1e-3
            );
            return true;
        }

        if (action == MotionEvent.ACTION_MOVE) {
            final int historySize = event.getHistorySize();
            for (int h = 0; h < historySize; ++h) {
                final double histTime = event.getHistoricalEventTime(h) * 1e-3;
                for (int i = 0; i < count; ++i) {
                    delegate.onPointerEvent(
                        nativeHandle,
                        1, // Moved
                        event.getPointerId(i),
                        pointerKindForTool(event.getToolType(i)),
                        event.getHistoricalX(i, h) / density,
                        event.getHistoricalY(i, h) / density,
                        event.getHistoricalPressure(i, h),
                        buttons,
                        modifiers,
                        histTime
                    );
                }
            }
            final double eventTime = event.getEventTime() * 1e-3;
            for (int i = 0; i < count; ++i) {
                delegate.onPointerEvent(
                    nativeHandle,
                    1, // Moved
                    event.getPointerId(i),
                    pointerKindForTool(event.getToolType(i)),
                    event.getX(i) / density,
                    event.getY(i) / density,
                    event.getPressure(i),
                    buttons,
                    modifiers,
                    eventTime
                );
            }
            return true;
        }

        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP) {
            final int id = event.getPointerId(actionIndex);
            final int kind = pointerKindForTool(event.getToolType(actionIndex));
            delegate.onPointerEvent(
                nativeHandle,
                2, // Ended
                id,
                kind,
                event.getX(actionIndex) / density,
                event.getY(actionIndex) / density,
                event.getPressure(actionIndex),
                buttons,
                modifiers,
                event.getEventTime() * 1e-3
            );
            return true;
        }

        if (action == MotionEvent.ACTION_CANCEL) {
            final double eventTime = event.getEventTime() * 1e-3;
            for (int i = 0; i < count; ++i) {
                delegate.onPointerEvent(
                    nativeHandle,
                    3, // Cancelled
                    event.getPointerId(i),
                    pointerKindForTool(event.getToolType(i)),
                    event.getX(i) / density,
                    event.getY(i) / density,
                    event.getPressure(i),
                    buttons,
                    modifiers,
                    eventTime
                );
            }
            return true;
        }

        return super.onTouchEvent(event);
    }

    @Override
    public boolean onHoverEvent(MotionEvent event) {
        if (nativeHandle == 0 || event == null) {
            return false;
        }
        if (accessibility != null && accessibility.hover(event)) {
            return true;
        }
        final int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_HOVER_ENTER ||
            action == MotionEvent.ACTION_HOVER_MOVE ||
            action == MotionEvent.ACTION_HOVER_EXIT) {
            final double density = currentDensity();
            delegate.onHoverEvent(
                nativeHandle,
                event.getX() / density,
                event.getY() / density,
                action == MotionEvent.ACTION_HOVER_EXIT,
                extractModifiers(event.getMetaState()),
                event.getEventTime() * 1e-3
            );
            return true;
        }
        return super.onHoverEvent(event);
    }

    @Override
    public boolean onGenericMotionEvent(MotionEvent event) {
        if (nativeHandle != 0 &&
            event != null &&
            (event.getSource() & InputDevice.SOURCE_CLASS_POINTER) != 0 &&
            event.getActionMasked() == MotionEvent.ACTION_SCROLL) {
            final double density = currentDensity();
            final double vScroll = event.getAxisValue(MotionEvent.AXIS_VSCROLL) * 48.0;
            final double hScroll = event.getAxisValue(MotionEvent.AXIS_HSCROLL) * 48.0;
            delegate.onScrollWheelEvent(
                nativeHandle,
                event.getX() / density,
                event.getY() / density,
                hScroll,
                vScroll,
                extractModifiers(event.getMetaState()),
                event.getEventTime() * 1e-3
            );
            return true;
        }
        return super.onGenericMotionEvent(event);
    }
}
