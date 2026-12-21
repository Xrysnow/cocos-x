package org.cocos.lib;

import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

import java.util.HashSet;

/** One focus owner for game audio, FFmpeg queues and MediaPlayer overlays. */
public final class CocosAudioFocus implements AudioManager.OnAudioFocusChangeListener {
    // OpenAL may start from the engine or a decoder worker. The focus listener
    // and all video controls run on UI. Never wait for UI or engine callbacks.
    private static final Handler UI = new Handler(Looper.getMainLooper());
    private static final HashSet<Object> videos = new HashSet<>();
    private static CocosAudioFocus current;
    private static AudioManager manager;
    private static boolean nativeActive;
    private static boolean interrupted;

    private AudioFocusRequest request;
    private boolean granted;
    private boolean permanentLoss;

    private CocosAudioFocus() {}

    static synchronized void resume(CocosActivity owner) {
        manager = owner.getApplicationContext().getSystemService(AudioManager.class);
        // A permanent loss is retried only on a new foreground session.
        setInterrupted(nativeActive && !acquire());
    }

    static synchronized void pause() {
        abandon();
        manager = null;
    }

    @SuppressWarnings("deprecation")
    private static boolean acquire() {
        if (manager == null) return false;
        if (current != null) return current.granted;
        final CocosAudioFocus focus = new CocosAudioFocus();
        final int result;
        if (Build.VERSION.SDK_INT >= 26) {
            focus.request = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                    .setAudioAttributes(new AudioAttributes.Builder()
                            .setUsage(AudioAttributes.USAGE_GAME)
                            .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
                    .setWillPauseWhenDucked(true)
                    .setOnAudioFocusChangeListener(focus, UI).build();
            result = manager.requestAudioFocus(focus.request);
        } else {
            result = manager.requestAudioFocus(focus, AudioManager.STREAM_MUSIC, AudioManager.AUDIOFOCUS_GAIN);
        }
        if (result != AudioManager.AUDIOFOCUS_REQUEST_GRANTED) {
            Log.w("CocosAudioFocus", "Audio focus request denied");
            return false;
        }
        current = focus;
        focus.granted = true;
        return true;
    }

    @SuppressWarnings("deprecation")
    private static void abandon() {
        if (current == null) return;
        final CocosAudioFocus old = current;
        current = null;
        if (Build.VERSION.SDK_INT >= 26) manager.abandonAudioFocusRequest(old.request);
        else manager.abandonAudioFocus(old);
    }

    // JNI. Called only when the native mix becomes active or idle.
    private static synchronized boolean beginNativePlayback() {
        if (!acquire()) return false;
        nativeActive = true;
        return true;
    }

    private static synchronized void endNativePlayback() {
        nativeActive = false;
        if (videos.isEmpty()) {
            abandon();
            setInterrupted(false);
        }
    }

    static synchronized boolean setVideoActive(Object video, boolean active) {
        if (active) {
            videos.add(video);
            return acquire();
        }
        if (videos.remove(video) && videos.isEmpty() && !nativeActive) {
            abandon();
            setInterrupted(false);
        }
        return false;
    }

    private static void setInterrupted(boolean value) {
        if (interrupted == value) return;
        interrupted = value;
        CocosEngine.runOnGLThread(() -> nativeSetInterrupted(value));
    }

    @Override
    public void onAudioFocusChange(int change) {
        synchronized (CocosAudioFocus.class) {
            if (this != current || permanentLoss) return;
            permanentLoss = change == AudioManager.AUDIOFOCUS_LOSS;
            granted = change == AudioManager.AUDIOFOCUS_GAIN;
            setInterrupted(!granted);
        }
        VideoHelper.onAudioFocusChanged();
    }

    private static native void nativeSetInterrupted(boolean interrupted);
}
