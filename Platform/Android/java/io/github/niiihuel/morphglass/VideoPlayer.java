//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

package io.github.niiihuel.morphglass;

import android.content.ComponentCallbacks2;
import android.content.Context;
import android.content.res.Configuration;
import android.graphics.SurfaceTexture;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.media.MediaPlayer;
import android.media.PlaybackParams;
import android.net.Uri;
import android.opengl.EGL14;
import android.opengl.EGLConfig;
import android.opengl.EGLContext;
import android.opengl.EGLDisplay;
import android.opengl.EGLSurface;
import android.opengl.GLES11Ext;
import android.opengl.GLES20;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Looper;
import android.view.Surface;

import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

// What MediaPlayer::open plays with on Android (Platform/Android/Media/AndroidPlayer.cpp): the device's player
// draws into a texture, and a thread of its own reads each picture. The rest happens on the main thread.
final class VideoPlayer {
    // The application's. A host view sets it.
    static Context context;

    private static final int NOWHERE = -1;

    private final Handler main = new Handler(Looper.getMainLooper());
    private final MediaPlayer player = new MediaPlayer();
    private final AudioManager audio;
    private final AudioFocusRequest focus;
    // A video stops when the application leaves the screen, as on iOS. Music goes on.
    private final ComponentCallbacks2 departure = new ComponentCallbacks2() {
        @Override
        public void onTrimMemory(int level) {
            if (level >= TRIM_MEMORY_UI_HIDDEN && pictures.width > 0) {
                pause();
            }
        }

        @Override
        public void onConfigurationChanged(Configuration configuration) {}

        @Override
        public void onLowMemory() {}
    };
    private final Pictures pictures;
    private final List<Integer> languages = new ArrayList<>();
    private final List<Integer> subtitles = new ArrayList<>();
    private MediaPlayer.TrackInfo[] tracks = {};
    // The native player, until it is closed.
    private long handle;
    private String error = "";
    private String subtitle = "";
    private int language;
    private int selectedSubtitles = -1;
    private int duration;
    // Where it was asked to go, and where it is going.
    private int target = NOWHERE;
    private int going = NOWHERE;
    private float speed = 1;
    private boolean prepared;
    private volatile boolean playing;
    private boolean loading;
    private boolean ended;

    private static native void changed(long handle);

    VideoPlayer(String source, long handle) {
        this.handle = handle;
        pictures = new Pictures(() -> {
            // While it plays, each frame of the interface asks.
            if (!playing) {
                main.post(this::change);
            }
        });
        final AudioAttributes attributes = new AudioAttributes.Builder()
            .setUsage(AudioAttributes.USAGE_MEDIA)
            .setContentType(AudioAttributes.CONTENT_TYPE_MOVIE)
            .build();
        player.setAudioAttributes(attributes);
        audio = context.getSystemService(AudioManager.class);
        // A call, or another application that plays, takes the sound. A notice only lowers it, by the system.
        focus = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
            .setAudioAttributes(attributes)
            .setOnAudioFocusChangeListener(change -> {
                if (change == AudioManager.AUDIOFOCUS_LOSS || change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT) {
                    pause();
                }
            }, main)
            .build();
        context.registerComponentCallbacks(departure);
        player.setSurface(pictures.surface);
        player.setOnPreparedListener(ignored -> prepare());
        player.setOnVideoSizeChangedListener((ignored, width, height) -> pictures.setSize(width, height));
        player.setOnSeekCompleteListener(ignored -> arrive());
        player.setOnCompletionListener(ignored -> {
            playing = false;
            ended = true;
            audio.abandonAudioFocusRequest(focus);
            change();
        });
        player.setOnInfoListener((ignored, what, extra) -> {
            if (what == MediaPlayer.MEDIA_INFO_BUFFERING_START || what == MediaPlayer.MEDIA_INFO_BUFFERING_END) {
                loading = what == MediaPlayer.MEDIA_INFO_BUFFERING_START;
                change();
            }
            return false;
        });
        player.setOnTimedTextListener((ignored, text) -> {
            final String words = text != null && selectedSubtitles >= 0 ? text.getText() : null;
            subtitle = words != null ? words.trim() : "";
            change();
        });
        player.setOnErrorListener((ignored, what, extra) -> {
            fail("It cannot be played (" + what + ", " + extra + ")");
            return true;
        });
        try {
            if (source.contains("://")) {
                player.setDataSource(context, Uri.parse(source));
            } else {
                player.setDataSource(source);
            }
            player.prepareAsync();
        } catch (IOException | RuntimeException problem) {
            fail("It cannot be opened: " + problem.getMessage());
        }
    }

    void close() {
        handle = 0;
        context.unregisterComponentCallbacks(departure);
        audio.abandonAudioFocusRequest(focus);
        player.release();
        pictures.close();
    }

    // Its duration, its time, its size, and whether it plays or waits.
    void state(double[] out) {
        out[0] = duration / 1000.0;
        out[1] = (target != NOWHERE ? target
            : ended ? duration
            : prepared && error.isEmpty() ? Math.min(player.getCurrentPosition(), duration) : 0) / 1000.0;
        out[2] = pictures.width;
        out[3] = pictures.height;
        out[4] = playing ? 1 : 0;
        out[5] = error.isEmpty() && (!prepared || target != NOWHERE || (playing && loading)) ? 1 : 0;
    }

    String error() {
        return error;
    }

    void play() {
        if (playing || !error.isEmpty()
            || audio.requestAudioFocus(focus) != AudioManager.AUDIOFOCUS_REQUEST_GRANTED) {
            return;
        }
        playing = true;
        ended = false;
        if (prepared) {
            start();
        }
        change();
    }

    void pause() {
        if (playing) {
            playing = false;
            audio.abandonAudioFocusRequest(focus);
            if (prepared) {
                player.pause();
            }
            change();
        }
    }

    void seek(double time) {
        if (!prepared || !error.isEmpty() || duration <= 0) {
            return;
        }
        ended = false;
        target = (int) Math.round(Math.max(0, Math.min(time * 1000, duration)));
        if (going == NOWHERE) {
            go();
        }
        change();
    }

    void setSound(double speed, double volume, boolean muted) {
        final float heard = muted ? 0 : (float) volume;
        player.setVolume(heard, heard);
        if (this.speed != (float) speed) {
            this.speed = (float) speed;
            // Something that is paused would play.
            if (prepared && playing) {
                player.setPlaybackParams(new PlaybackParams().setSpeed(this.speed));
            }
        }
        change();
    }

    boolean takePicture(ByteBuffer out) {
        return pictures.take(out);
    }

    boolean hasPicture() {
        return pictures.fresh;
    }

    String[] names(boolean texts) {
        final List<Integer> indices = texts ? subtitles : languages;
        final String[] names = new String[indices.size()];
        for (int index = 0; index < names.length; ++index) {
            final String code = tracks[indices.get(index)].getLanguage();
            final String name = new Locale(code).getDisplayLanguage();
            names[index] = code.equals("und") || name.isEmpty() ? "Track " + (index + 1) : name;
        }
        return names;
    }

    // None below zero.
    int selected(boolean texts) {
        return texts ? selectedSubtitles : language;
    }

    void select(boolean texts, int index) {
        try {
            if (!texts) {
                player.selectTrack(languages.get(index));
                language = index;
            } else {
                if (selectedSubtitles >= 0) {
                    player.deselectTrack(subtitles.get(selectedSubtitles));
                }
                selectedSubtitles = index;
                subtitle = "";
                if (index >= 0) {
                    player.selectTrack(subtitles.get(index));
                }
            }
        } catch (RuntimeException problem) {
            // The device's player does not change it at this moment: it stays as it was.
            android.util.Log.w("Morphglass", "The track cannot be changed", problem);
        }
        change();
    }

    String subtitle() {
        return subtitle;
    }

    private void prepare() {
        prepared = true;
        duration = Math.max(0, player.getDuration());
        tracks = player.getTrackInfo();
        for (int index = 0; index < tracks.length; ++index) {
            if (tracks[index].getTrackType() == MediaPlayer.TrackInfo.MEDIA_TRACK_TYPE_AUDIO) {
                languages.add(index);
            } else if (tracks[index].getTrackType() == MediaPlayer.TrackInfo.MEDIA_TRACK_TYPE_TIMEDTEXT) {
                subtitles.add(index);
            }
        }
        if (playing) {
            start();
        } else if (duration > 0) {
            // There is no picture before it goes somewhere.
            target = 0;
            go();
        }
        change();
    }

    private void start() {
        player.start();
        if (speed != 1) {
            player.setPlaybackParams(new PlaybackParams().setSpeed(speed));
        }
    }

    // A finger asks for many places before the first is reached: it goes to the last one.
    private void go() {
        going = target;
        player.seekTo(going, MediaPlayer.SEEK_CLOSEST);
    }

    private void arrive() {
        if (going != target) {
            go();
            return;
        }
        going = target = NOWHERE;
        change();
    }

    private void fail(String reason) {
        error = reason;
        playing = false;
        change();
    }

    private void change() {
        if (handle != 0) {
            changed(handle);
        }
    }

    // Reads the pictures that the player draws, whatever format the device decodes them to.
    private static final class Pictures {
        final Surface surface;
        volatile int width;
        volatile int height;
        volatile boolean fresh;

        private final Runnable drawn;
        private final SurfaceTexture texture = new SurfaceTexture(false);
        private final HandlerThread thread = new HandlerThread("Morphglass video");
        private final Handler handler;
        private final float[] transform = new float[16];
        private EGLDisplay display = EGL14.EGL_NO_DISPLAY;
        private EGLContext context = EGL14.EGL_NO_CONTEXT;
        private EGLSurface anchor = EGL14.EGL_NO_SURFACE;
        private int program;
        private int target;
        private int targetWidth;
        private int targetHeight;
        private boolean arrived;
        // The last picture, and where the next one is read.
        private ByteBuffer ready;
        private ByteBuffer spare;

        Pictures(Runnable drawn) {
            this.drawn = drawn;
            surface = new Surface(texture);
            thread.start();
            handler = new Handler(thread.getLooper());
            handler.post(this::start);
            texture.setOnFrameAvailableListener(ignored -> {
                if (context != EGL14.EGL_NO_CONTEXT) {
                    texture.updateTexImage();
                    texture.getTransformMatrix(transform);
                    arrived = true;
                    draw();
                }
            }, handler);
        }

        void setSize(int width, int height) {
            handler.post(() -> {
                this.width = width;
                this.height = height;
                draw();
            });
        }

        synchronized boolean take(ByteBuffer out) {
            if (!fresh || ready == null || out.capacity() != ready.capacity()) {
                return false;
            }
            fresh = false;
            ready.rewind();
            out.put(ready);
            return true;
        }

        void close() {
            handler.post(() -> {
                texture.setOnFrameAvailableListener(null);
                surface.release();
                texture.release();
                if (context != EGL14.EGL_NO_CONTEXT) {
                    EGL14.eglMakeCurrent(
                        display, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT
                    );
                    EGL14.eglDestroySurface(display, anchor);
                    EGL14.eglDestroyContext(display, context);
                    context = EGL14.EGL_NO_CONTEXT;
                    EGL14.eglReleaseThread();
                }
            });
            thread.quitSafely();
        }

        private void start() {
            display = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY);
            EGL14.eglInitialize(display, null, 0, null, 0);
            final EGLConfig[] configs = new EGLConfig[1];
            EGL14.eglChooseConfig(display, new int[] {
                EGL14.EGL_RENDERABLE_TYPE, EGL14.EGL_OPENGL_ES2_BIT,
                EGL14.EGL_SURFACE_TYPE, EGL14.EGL_PBUFFER_BIT,
                EGL14.EGL_NONE
            }, 0, configs, 0, 1, new int[1], 0);
            context = EGL14.eglCreateContext(
                display, configs[0], EGL14.EGL_NO_CONTEXT,
                new int[] {EGL14.EGL_CONTEXT_CLIENT_VERSION, 2, EGL14.EGL_NONE}, 0
            );
            anchor = EGL14.eglCreatePbufferSurface(
                display, configs[0], new int[] {EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE}, 0
            );
            if (!EGL14.eglMakeCurrent(display, anchor, anchor, context)) {
                android.util.Log.e("Morphglass", "A video cannot be drawn: EGL error " + EGL14.eglGetError());
                context = EGL14.EGL_NO_CONTEXT;
                return;
            }
            // The first row that is read is the one at the bottom: the top of the picture is put there, and its
            // colors in the order of the interface's.
            program = GLES20.glCreateProgram();
            attach(GLES20.GL_VERTEX_SHADER,
                "attribute vec2 place; uniform mat4 transform; varying vec2 from;"
                    + "void main() { gl_Position = vec4(place, 0.0, 1.0);"
                    + "from = (transform * vec4(place.x * 0.5 + 0.5, 0.5 - place.y * 0.5, 0.0, 1.0)).xy; }");
            attach(GLES20.GL_FRAGMENT_SHADER,
                "#extension GL_OES_EGL_image_external : require\n"
                    + "precision highp float; uniform samplerExternalOES video; varying vec2 from;"
                    + "void main() { gl_FragColor = vec4(texture2D(video, from).bgr, 1.0); }");
            GLES20.glBindAttribLocation(program, 0, "place");
            GLES20.glLinkProgram(program);
            GLES20.glUseProgram(program);
            final FloatBuffer corners = ByteBuffer.allocateDirect(32).order(ByteOrder.nativeOrder()).asFloatBuffer();
            corners.put(new float[] {-1, -1, 1, -1, -1, 1, 1, 1}).rewind();
            GLES20.glEnableVertexAttribArray(0);
            GLES20.glVertexAttribPointer(0, 2, GLES20.GL_FLOAT, false, 0, corners);
            final int[] names = new int[1];
            GLES20.glGenTextures(1, names, 0);
            GLES20.glBindTexture(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, names[0]);
            texture.attachToGLContext(names[0]);
            GLES20.glGenRenderbuffers(1, names, 0);
            target = names[0];
            GLES20.glGenFramebuffers(1, names, 0);
            GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, names[0]);
        }

        private void attach(int type, String source) {
            final int shader = GLES20.glCreateShader(type);
            GLES20.glShaderSource(shader, source);
            GLES20.glCompileShader(shader);
            GLES20.glAttachShader(program, shader);
        }

        // shortcut: the picture comes through the memory of the application. A video in 4K needs the engine to draw
        // from the texture itself.
        private void draw() {
            if (!arrived || width <= 0 || height <= 0 || context == EGL14.EGL_NO_CONTEXT) {
                return;
            }
            if (targetWidth != width || targetHeight != height) {
                targetWidth = width;
                targetHeight = height;
                // GL_RGBA8_OES, which every device with Vulkan has.
                GLES20.glBindRenderbuffer(GLES20.GL_RENDERBUFFER, target);
                GLES20.glRenderbufferStorage(GLES20.GL_RENDERBUFFER, 0x8058, width, height);
                GLES20.glFramebufferRenderbuffer(
                    GLES20.GL_FRAMEBUFFER, GLES20.GL_COLOR_ATTACHMENT0, GLES20.GL_RENDERBUFFER, target
                );
                GLES20.glViewport(0, 0, width, height);
            }
            if (spare == null || spare.capacity() != width * height * 4) {
                spare = ByteBuffer.allocateDirect(width * height * 4);
            }
            GLES20.glUniformMatrix4fv(GLES20.glGetUniformLocation(program, "transform"), 1, false, transform, 0);
            GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4);
            spare.rewind();
            GLES20.glReadPixels(0, 0, width, height, GLES20.GL_RGBA, GLES20.GL_UNSIGNED_BYTE, spare);
            synchronized (this) {
                final ByteBuffer read = spare;
                spare = ready;
                ready = read;
                fresh = true;
            }
            drawn.run();
        }
    }
}
