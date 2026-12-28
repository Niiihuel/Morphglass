//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

package io.github.niiihuel.morphglass;

import android.app.UiModeManager;
import android.graphics.Rect;
import android.os.Build;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.accessibility.AccessibilityEvent;
import android.view.accessibility.AccessibilityManager;
import android.view.accessibility.AccessibilityNodeInfo;
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction;
import android.view.accessibility.AccessibilityNodeProvider;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

// The nodes a reader gets of a host view, which are those that the scene last told of
// (Platform/Android/Internal/AccessibilityBridge.h).
final class HostAccessibility extends AccessibilityNodeProvider {
    private static final int NONE = Integer.MIN_VALUE;
    // The actions of an application cannot have the numbers of the system's.
    private static final int CUSTOM_ACTION = 0x7E000000;
    private static final int CUSTOM_ACTION_MASK = 0xFF000000;

    private static final class Node {
        final JSONObject json;
        final int id;
        final int parent;
        final List<Integer> children = new ArrayList<>();
        final List<Node> actions = new ArrayList<>();

        Node(JSONObject json) {
            this.json = json;
            id = json.optInt("id");
            parent = json.optInt("parent", HOST_VIEW_ID);
        }

        boolean is(String name) {
            return json.optBoolean(name);
        }

        String text(String name) {
            return json.optString(name);
        }

        double number(String name, int index) {
            return json.optJSONArray(name).optDouble(index);
        }

        // What a reader says of it.
        String spoken() {
            return text("label").isEmpty() ? text("value") : text("label");
        }

        String state() {
            return text("label") + "\n" + text("value") + "\n" + is("checked") + is("selected") + is("disabled");
        }
    }

    private final MorphglassHostView view;
    private final AccessibilityManager manager;
    private final AccessibilityManager.AccessibilityStateChangeListener stateListener = enabled -> report();
    private final AccessibilityManager.TouchExplorationStateChangeListener readerListener = enabled -> report();
    // The native bridge, until it is gone.
    private long handle;
    private Map<Integer, Node> nodes = new LinkedHashMap<>();
    private final List<Integer> roots = new ArrayList<>();
    // The one the reader is at, and the one under the finger that explores.
    private int readerNode = NONE;
    private int hoveredNode = NONE;

    HostAccessibility(MorphglassHostView view, long handle) {
        this.view = view;
        this.handle = handle;
        manager = view.getContext().getSystemService(AccessibilityManager.class);
    }

    private static native void setEnabled(long handle, boolean enabled, boolean reader);
    private static native void click(long handle, int node);
    private static native void focus(long handle, int node);
    private static native void setValue(long handle, int node, double value);
    private static native void adjust(long handle, int node, double steps);
    private static native void select(long handle, int node, int start, int end);
    private static native void setText(long handle, int node, String text);
    private static native void scroll(long handle, int node, boolean forward);

    // The native bridge calls the ones below.
    void start() {
        manager.addAccessibilityStateChangeListener(stateListener);
        manager.addTouchExplorationStateChangeListener(readerListener);
        report();
    }

    void stop() {
        handle = 0;
        manager.removeAccessibilityStateChangeListener(stateListener);
        manager.removeTouchExplorationStateChangeListener(readerListener);
    }

    // Whether the person asked the device for more contrast than it comes with.
    boolean increasesContrast() {
        return Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE
            && view.getContext().getSystemService(UiModeManager.class).getContrast() > 0;
    }

    void updateLater(long milliseconds) {
        view.postDelayed(view::scheduleFrame, milliseconds);
    }

    void announce(String text) {
        view.announceForAccessibility(text);
    }

    void update(String json) throws JSONException {
        final Map<Integer, Node> before = nodes;
        nodes = new LinkedHashMap<>();
        roots.clear();
        final JSONArray array = new JSONArray(json);
        for (int index = 0; index < array.length(); ++index) {
            final Node node = new Node(array.getJSONObject(index));
            final Node parent = nodes.get(node.parent);
            nodes.put(node.id, node);
            if (node.is("action") && parent != null) {
                parent.actions.add(node);
            } else {
                (parent != null ? parent.children : roots).add(node.id);
            }
        }
        for (Node node : nodes.values()) {
            tellChanges(before.get(node.id), node);
        }
        final AccessibilityEvent event = event(HOST_VIEW_ID, AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED);
        event.setContentChangeTypes(AccessibilityEvent.CONTENT_CHANGE_TYPE_SUBTREE);
        send(event);
    }

    private void report() {
        if (handle != 0) {
            setEnabled(handle, manager.isEnabled(), manager.isTouchExplorationEnabled());
        }
    }

    private void tellChanges(Node before, Node node) {
        if (node.is("focused") && (before == null || !before.is("focused"))) {
            send(event(node.id, AccessibilityEvent.TYPE_VIEW_FOCUSED));
        }
        if (before == null) {
            if (node.is("dialog") && Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
                final AccessibilityEvent event = event(node.id, AccessibilityEvent.TYPE_WINDOW_STATE_CHANGED);
                event.setContentChangeTypes(AccessibilityEvent.CONTENT_CHANGE_TYPE_PANE_APPEARED);
                send(event);
            }
            return;
        }
        if (node.is("editable")) {
            tellTextChanges(before, node);
        } else if (node.is("adjustable") && !node.text("value").equals(before.text("value"))) {
            // As a SeekBar does, whose new value a reader says for this event only.
            send(event(node.id, AccessibilityEvent.TYPE_VIEW_SELECTED));
        } else if (node.id == readerNode && !node.state().equals(before.state())) {
            final AccessibilityEvent event = event(node.id, AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED);
            event.setContentChangeTypes(
                AccessibilityEvent.CONTENT_CHANGE_TYPE_TEXT |
                AccessibilityEvent.CONTENT_CHANGE_TYPE_CONTENT_DESCRIPTION |
                (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R
                    ? AccessibilityEvent.CONTENT_CHANGE_TYPE_STATE_DESCRIPTION : 0)
            );
            send(event);
        }
        if (node.json.has("scroll") && before.json.has("scroll") &&
            node.number("scroll", 0) != before.number("scroll", 0)) {
            final AccessibilityEvent event = event(node.id, AccessibilityEvent.TYPE_VIEW_SCROLLED);
            event.setScrollable(true);
            final int offset = pixels(node.number("scroll", 0));
            final int length = pixels(node.number("scroll", 1));
            if (node.is("vertical")) {
                event.setScrollY(offset);
                event.setMaxScrollY(length);
            } else {
                event.setScrollX(offset);
                event.setMaxScrollX(length);
            }
            send(event);
        }
    }

    // What a reader echoes as one types.
    private void tellTextChanges(Node before, Node node) {
        final String old = before.text("value");
        final String text = node.text("value");
        if (!old.equals(text)) {
            int start = 0;
            while (start < Math.min(old.length(), text.length()) && old.charAt(start) == text.charAt(start)) {
                ++start;
            }
            int end = 0;
            while (end < Math.min(old.length(), text.length()) - start &&
                old.charAt(old.length() - end - 1) == text.charAt(text.length() - end - 1)) {
                ++end;
            }
            final AccessibilityEvent event = event(node.id, AccessibilityEvent.TYPE_VIEW_TEXT_CHANGED);
            event.setBeforeText(old);
            event.setFromIndex(start);
            event.setRemovedCount(old.length() - start - end);
            event.setAddedCount(text.length() - start - end);
            send(event);
        }
        if (node.number("selection", 0) != before.number("selection", 0) ||
            node.number("selection", 1) != before.number("selection", 1)) {
            final AccessibilityEvent event = event(node.id, AccessibilityEvent.TYPE_VIEW_TEXT_SELECTION_CHANGED);
            event.setFromIndex((int) node.number("selection", 0));
            event.setToIndex((int) node.number("selection", 1));
            event.setItemCount(text.length());
            send(event);
        }
    }

    private AccessibilityEvent event(int id, int type) {
        final AccessibilityEvent event = AccessibilityEvent.obtain(type);
        event.setPackageName(view.getContext().getPackageName());
        event.setSource(view, id);
        final Node node = nodes.get(id);
        if (node != null) {
            event.setClassName(node.text("class"));
            event.setEnabled(!node.is("disabled"));
            event.setPassword(node.is("password"));
            event.getText().add(node.is("editable") ? node.text("value") : node.spoken());
        }
        return event;
    }

    private void send(AccessibilityEvent event) {
        if (manager.isEnabled() && view.getParent() != null) {
            view.getParent().requestSendAccessibilityEvent(view, event);
        }
    }

    private int pixels(double points) {
        return (int) Math.round(points * view.getResources().getDisplayMetrics().density);
    }

    // In the view.
    private Rect frame(Node node) {
        if (!node.json.has("frame")) {
            return new Rect();
        }
        final int left = pixels(node.number("frame", 0));
        final int top = pixels(node.number("frame", 1));
        return new Rect(
            left, top, left + pixels(node.number("frame", 2)), top + pixels(node.number("frame", 3))
        );
    }

    // A finger that explores the screen, which Android tells as a pointer that hovers.
    boolean hover(MotionEvent event) {
        if (!manager.isTouchExplorationEnabled()) {
            return false;
        }
        int found = NONE;
        if (event.getActionMasked() != MotionEvent.ACTION_HOVER_EXIT) {
            for (Node node : nodes.values()) {
                if (node.is("element") && !node.is("action") &&
                    frame(node).contains((int) event.getX(), (int) event.getY())) {
                    found = node.id;
                }
            }
        }
        if (found != hoveredNode) {
            final int before = hoveredNode;
            hoveredNode = found;
            if (nodes.containsKey(found)) {
                send(event(found, AccessibilityEvent.TYPE_VIEW_HOVER_ENTER));
            }
            if (nodes.containsKey(before)) {
                send(event(before, AccessibilityEvent.TYPE_VIEW_HOVER_EXIT));
            }
        }
        return true;
    }

    @Override
    public AccessibilityNodeInfo findFocus(int kind) {
        if (kind == AccessibilityNodeInfo.FOCUS_ACCESSIBILITY) {
            return nodes.containsKey(readerNode) ? createAccessibilityNodeInfo(readerNode) : null;
        }
        for (Node node : nodes.values()) {
            if (node.is("focused")) {
                return createAccessibilityNodeInfo(node.id);
            }
        }
        return null;
    }

    @Override
    public AccessibilityNodeInfo createAccessibilityNodeInfo(int id) {
        if (id == HOST_VIEW_ID) {
            final AccessibilityNodeInfo info = AccessibilityNodeInfo.obtain(view);
            view.onInitializeAccessibilityNodeInfo(info);
            // The view takes the keys for the scene, and a reader would stop at it.
            info.setFocusable(false);
            info.setFocused(false);
            info.removeAction(AccessibilityAction.ACTION_FOCUS);
            for (int child : roots) {
                info.addChild(view, child);
            }
            return info;
        }
        final Node node = nodes.get(id);
        if (node == null) {
            return null;
        }
        final AccessibilityNodeInfo info = AccessibilityNodeInfo.obtain(view, id);
        info.setPackageName(view.getContext().getPackageName());
        if (node.parent == HOST_VIEW_ID) {
            info.setParent(view);
        } else {
            info.setParent(view, node.parent);
        }
        for (int child : node.children) {
            info.addChild(view, child);
        }
        final Rect bounds = frame(node);
        info.setVisibleToUser(view.isShown() && bounds.intersects(0, 0, view.getWidth(), view.getHeight()));
        final int[] origin = new int[2];
        view.getLocationOnScreen(origin);
        bounds.offset(origin[0], origin[1]);
        info.setBoundsInScreen(bounds);
        describe(node, info);
        addActions(node, info);
        return info;
    }

    private static void describe(Node node, AccessibilityNodeInfo info) {
        final String label = node.text("label");
        final String value = node.text("value");
        info.setClassName(node.text("class"));
        if (node.is("editable")) {
            info.setText(value);
            info.setHintText(label);
            info.setEditable(node.is("writable") || node.is("disabled"));
            info.setPassword(node.is("password"));
            info.setMultiLine(node.is("multiline"));
            info.setTextSelection((int) node.number("selection", 0), (int) node.number("selection", 1));
        } else if (!node.is("element")) {
            // A reader would stop at a group that has a description.
            if (node.is("dialog") && Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
                info.setPaneTitle(label);
            } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE && !label.isEmpty()) {
                info.setContainerTitle(label);
            }
        } else {
            String name = node.spoken();
            if (!label.isEmpty() && !value.isEmpty()) {
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                    info.setStateDescription(value);
                } else {
                    name = label + ", " + value;
                }
            }
            if (node.is("text")) {
                info.setText(name);
            } else if (!name.isEmpty()) {
                info.setContentDescription(name);
            }
        }
        if (node.json.has("range")) {
            info.setRangeInfo(AccessibilityNodeInfo.RangeInfo.obtain(
                AccessibilityNodeInfo.RangeInfo.RANGE_TYPE_FLOAT,
                (float) node.number("range", 0),
                (float) node.number("range", 1),
                (float) node.number("range", 2)
            ));
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            info.setHeading(node.is("heading"));
            if (!node.text("hint").isEmpty()) {
                info.setTooltipText(node.text("hint"));
            }
        }
        info.setCheckable(node.is("checkable"));
        info.setChecked(node.is("checked"));
        info.setSelected(node.is("selected"));
        info.setEnabled(!node.is("disabled"));
        info.setFocusable(node.is("focusable"));
        info.setFocused(node.is("focused"));
        info.setImportantForAccessibility(true);
    }

    private void addActions(Node node, AccessibilityNodeInfo info) {
        final boolean isAtReader = node.id == readerNode;
        info.setAccessibilityFocused(isAtReader);
        info.addAction(
            isAtReader ? AccessibilityAction.ACTION_CLEAR_ACCESSIBILITY_FOCUS
                : AccessibilityAction.ACTION_ACCESSIBILITY_FOCUS
        );
        final boolean scrolls = node.json.has("scroll");
        if (scrolls) {
            info.setScrollable(true);
            if (node.number("scroll", 0) > 0) {
                info.addAction(AccessibilityAction.ACTION_SCROLL_BACKWARD);
            }
            if (node.number("scroll", 0) < node.number("scroll", 1)) {
                info.addAction(AccessibilityAction.ACTION_SCROLL_FORWARD);
            }
        }
        if (node.is("disabled")) {
            return;
        }
        if (node.is("clickable")) {
            info.setClickable(true);
            info.addAction(AccessibilityAction.ACTION_CLICK);
        }
        if (node.is("focusable")) {
            info.addAction(AccessibilityAction.ACTION_FOCUS);
        }
        if (node.is("adjustable")) {
            info.addAction(AccessibilityAction.ACTION_SCROLL_BACKWARD);
            info.addAction(AccessibilityAction.ACTION_SCROLL_FORWARD);
            info.addAction(AccessibilityAction.ACTION_SET_PROGRESS);
        }
        // A password has other characters than those told.
        if (node.is("editable") && !node.is("password")) {
            info.addAction(AccessibilityAction.ACTION_SET_SELECTION);
        }
        if (node.is("writable")) {
            info.addAction(AccessibilityAction.ACTION_SET_TEXT);
        }
        for (Node action : node.actions) {
            info.addAction(new AccessibilityAction(CUSTOM_ACTION | action.id, action.text("label")));
        }
    }

    @Override
    public boolean performAction(int id, int action, Bundle arguments) {
        if (id == HOST_VIEW_ID) {
            return view.performAccessibilityAction(action, arguments);
        }
        final Node node = nodes.get(id);
        if (node == null || handle == 0) {
            return false;
        }
        if (action == AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS) {
            if (readerNode == id) {
                return false;
            }
            readerNode = id;
            view.invalidate();
            send(event(id, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUSED));
            return true;
        }
        if (action == AccessibilityNodeInfo.ACTION_CLEAR_ACCESSIBILITY_FOCUS) {
            if (readerNode != id) {
                return false;
            }
            readerNode = NONE;
            view.invalidate();
            send(event(id, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUS_CLEARED));
            return true;
        }
        final boolean forward = action == AccessibilityNodeInfo.ACTION_SCROLL_FORWARD;
        if ((forward || action == AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD) && node.json.has("scroll")) {
            final double offset = node.number("scroll", 0);
            if (forward ? offset >= node.number("scroll", 1) : offset <= 0) {
                return false;
            }
            scroll(handle, id, forward);
            return true;
        }
        if (node.is("disabled")) {
            return false;
        }
        if (action == AccessibilityNodeInfo.ACTION_CLICK && node.is("clickable")) {
            click(handle, id);
            send(event(id, AccessibilityEvent.TYPE_VIEW_CLICKED));
            return true;
        }
        if (action == AccessibilityNodeInfo.ACTION_FOCUS && node.is("focusable")) {
            focus(handle, id);
            return true;
        }
        if (node.is("adjustable")) {
            if (forward || action == AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD) {
                adjust(handle, id, forward ? 1 : -1);
                return true;
            }
            if (action == AccessibilityAction.ACTION_SET_PROGRESS.getId() && arguments != null) {
                setValue(handle, id, arguments.getFloat(AccessibilityNodeInfo.ACTION_ARGUMENT_PROGRESS_VALUE));
                return true;
            }
        }
        if (action == AccessibilityNodeInfo.ACTION_SET_SELECTION && node.is("editable") && !node.is("password")) {
            final int end = node.text("value").length();
            select(
                handle,
                id,
                arguments == null ? end
                    : arguments.getInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_START_INT, end),
                arguments == null ? end
                    : arguments.getInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_END_INT, end)
            );
            return true;
        }
        if (action == AccessibilityNodeInfo.ACTION_SET_TEXT && node.is("writable")) {
            final CharSequence text = arguments == null ? null
                : arguments.getCharSequence(AccessibilityNodeInfo.ACTION_ARGUMENT_SET_TEXT_CHARSEQUENCE);
            setText(handle, id, text == null ? "" : text.toString());
            return true;
        }
        if ((action & CUSTOM_ACTION_MASK) == CUSTOM_ACTION) {
            click(handle, action & ~CUSTOM_ACTION_MASK);
            return true;
        }
        return false;
    }
}
