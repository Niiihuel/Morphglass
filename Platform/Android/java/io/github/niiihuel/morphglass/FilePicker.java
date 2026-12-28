//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

package io.github.niiihuel.morphglass;

import android.app.Activity;
import android.app.Fragment;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.Context;
import android.content.ContextWrapper;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.MediaStore;
import android.provider.OpenableColumns;
import android.webkit.MimeTypeMap;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.lang.ref.WeakReference;
import java.util.ArrayList;
import java.util.List;

/**
 * Asks the system for files. The answer comes to an activity or to a fragment, and this one spares the
 * application from handing it over. It must be public, as the system makes it again when the activity turns.
 */
@SuppressWarnings("deprecation") // Its replacement is a library, and Morphglass needs none.
public final class FilePicker extends Fragment {
    private static final String REQUEST = "request";
    private static final String INTENT = "intent";
    private static WeakReference<Activity> activity = new WeakReference<>(null);

    // They answer on the main thread. The files are names, each with its address after it.
    static native void picked(int request, String[] files);
    static native void loaded(int request, byte[] contents);
    static native void stored(int request, boolean done);

    static void setContext(Context context) {
        while (context instanceof ContextWrapper && !(context instanceof Activity)) {
            context = ((ContextWrapper) context).getBaseContext();
        }
        if (context instanceof Activity) {
            activity = new WeakReference<>((Activity) context);
        }
    }

    // `extensions` are separated by semicolons, and empty for every file.
    static boolean open(String extensions, int request, boolean images, boolean multiple) {
        final Intent intent;
        if (images && Build.VERSION.SDK_INT >= 33) {
            intent = new Intent(MediaStore.ACTION_PICK_IMAGES).setType("image/*");
            if (multiple) {
                intent.putExtra(MediaStore.EXTRA_PICK_IMAGES_MAX, MediaStore.getPickImagesMaxLimit());
            }
        } else {
            final String[] types = images ? new String[] {"image/*"} : typesOf(extensions);
            intent = new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE)
                .setType(types.length == 1 ? types[0] : "*/*")
                .putExtra(Intent.EXTRA_MIME_TYPES, types)
                .putExtra(Intent.EXTRA_ALLOW_MULTIPLE, multiple);
        }
        return ask(intent, request);
    }

    static boolean create(String name, int request) {
        final int dot = name.lastIndexOf('.');
        final String[] types = typesOf(dot < 0 ? "" : name.substring(dot + 1));
        return ask(
            new Intent(Intent.ACTION_CREATE_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE)
                .setType(types[0].equals("*/*") ? "application/octet-stream" : types[0])
                .putExtra(Intent.EXTRA_TITLE, name),
            request
        );
    }

    // Reading and writing may go to the network, so they have a thread of their own.
    static boolean load(String address, int request) {
        final Context context = VideoPlayer.context;
        new Thread(() -> {
            byte[] contents = null;
            try (InputStream input = context.getContentResolver().openInputStream(Uri.parse(address))) {
                final ByteArrayOutputStream output = new ByteArrayOutputStream();
                final byte[] part = new byte[64 * 1024];
                for (int count = input.read(part); count >= 0; count = input.read(part)) {
                    output.write(part, 0, count);
                }
                contents = output.toByteArray();
            } catch (IOException | RuntimeException | OutOfMemoryError ignored) {
                // It answers that it cannot be read.
            }
            final byte[] result = contents;
            new Handler(Looper.getMainLooper()).post(() -> loaded(request, result));
        }, "Morphglass file").start();
        return true;
    }

    static boolean store(String address, int request, byte[] contents) {
        final Context context = VideoPlayer.context;
        new Thread(() -> {
            boolean done = false;
            try (OutputStream output = context.getContentResolver().openOutputStream(Uri.parse(address), "wt")) {
                output.write(contents);
                done = true;
            } catch (IOException | RuntimeException ignored) {
                // It answers that it was not kept.
            }
            final boolean result = done;
            new Handler(Looper.getMainLooper()).post(() -> stored(request, result));
        }, "Morphglass file").start();
        return true;
    }

    private static String[] typesOf(String extensions) {
        final List<String> types = new ArrayList<>();
        for (String extension : extensions.split(";")) {
            final String type = MimeTypeMap.getSingleton().getMimeTypeFromExtension(extension);
            if (type == null) {
                // The system tells files apart by their types, and it has none for this one.
                return new String[] {"*/*"};
            }
            types.add(type);
        }
        return types.toArray(new String[0]);
    }

    private static boolean ask(Intent intent, int request) {
        final Activity owner = activity.get();
        if (owner == null || owner.isFinishing() || owner.isDestroyed()) {
            return false;
        }
        final Bundle arguments = new Bundle();
        arguments.putInt(REQUEST, request);
        arguments.putParcelable(INTENT, intent);
        final FilePicker picker = new FilePicker();
        picker.setArguments(arguments);
        owner.getFragmentManager().beginTransaction().add(picker, null).commitAllowingStateLoss();
        return true;
    }

    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);
        if (state != null) {
            return;
        }
        try {
            startActivityForResult(getArguments().getParcelable(INTENT), 1);
        } catch (ActivityNotFoundException error) {
            answer(new String[0]);
        }
    }

    @Override
    public void onActivityResult(int code, int result, Intent data) {
        final List<String> files = new ArrayList<>();
        final ClipData several = result == Activity.RESULT_OK && data != null ? data.getClipData() : null;
        if (several != null) {
            for (int index = 0; index < several.getItemCount(); ++index) {
                add(several.getItemAt(index).getUri(), files);
            }
        } else if (result == Activity.RESULT_OK && data != null) {
            add(data.getData(), files);
        }
        answer(files.toArray(new String[0]));
    }

    private void add(Uri address, List<String> files) {
        if (address == null) {
            return;
        }
        String name = address.getLastPathSegment();
        final String[] columns = {OpenableColumns.DISPLAY_NAME};
        try (Cursor row = getActivity().getContentResolver().query(address, columns, null, null, null)) {
            if (row != null && row.moveToFirst() && row.getString(0) != null) {
                name = row.getString(0);
            }
        } catch (RuntimeException ignored) {
            // Its address already names it.
        }
        files.add(name != null ? name : "");
        files.add(address.toString());
    }

    private void answer(String[] files) {
        getFragmentManager().beginTransaction().remove(this).commitAllowingStateLoss();
        picked(getArguments().getInt(REQUEST), files);
    }
}
