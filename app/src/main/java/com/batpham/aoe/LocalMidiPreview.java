package com.batpham.aoe;

import android.app.Activity;
import android.media.AudioAttributes;
import android.media.AudioManager;
import android.media.MediaPlayer;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;

/** Foreground-only preview of a validated, privately imported MIDI file.
 * All lifecycle and playback operations run on the Android UI thread. */
final class LocalMidiPreview {
    static final int STOPPED=0, PREPARING=1, PLAYING=2, FINISHED=3, FAILED=4;
    interface Listener { void onState(long token, int state); }
    private final Activity activity;
    private final Listener listener;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final AudioManager audio;
    private boolean foreground;
    private boolean preparing;
    private long latestToken=0;
    private MediaPlayer player;
    private AudioManager.OnAudioFocusChangeListener focusListener;
    private File pendingCleanup;
    private Runnable playbackDeadline;

    LocalMidiPreview(Activity activity, Listener listener) {
        this.activity=activity;
        this.listener=listener;
        audio=(AudioManager)activity.getSystemService(Activity.AUDIO_SERVICE);
    }

    void setForeground(boolean active) {
        foreground=active;
        if(!active && (player!=null || pendingCleanup!=null)) finish(STOPPED);
    }

    void stop(long token) {
        if(token<latestToken) return;
        latestToken=token;
        finish(STOPPED);
    }

    void play(byte[] bytes, long token) {
        if(token<latestToken) return;
        latestToken=token;
        release();
        if(pendingCleanup!=null) {report(FAILED);return;}
        if(!foreground || activity.isFinishing() || activity.isDestroyed()) {
            report(STOPPED);
            return;
        }
        if(bytes==null || bytes.length<14 || bytes.length>2*1024*1024) {
            report(FAILED);
            return;
        }
        // FD-based playback avoids granting the media process access to the
        // imported directory. The short-lived private cache copy is unlinked
        // immediately after setDataSource duplicates the descriptor.
        File temp=null;
        try {
            temp=File.createTempFile("midi-preview-", ".mid", activity.getCacheDir());
            pendingCleanup=temp;
            try(FileOutputStream stream=new FileOutputStream(temp)) {stream.write(bytes);}
            MediaPlayer m=new MediaPlayer();
            player=m;
            m.setAudioAttributes(new AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_MEDIA)
                    .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build());
            try(FileInputStream stream=new FileInputStream(temp)) {
                m.setDataSource(stream.getFD());
            }
            if(temp.delete()) pendingCleanup=null;
            m.setOnPreparedListener(ready -> {
                if(player!=ready || token!=latestToken) return;
                if(!foreground) {finish(STOPPED);return;}
                try {
                    preparing=false;
                    if(!takeFocus(ready,token)) {finish(FAILED);return;}
                    ready.start();
                    report(PLAYING);
                    playbackDeadline=() -> {
                        if(player==ready && token==latestToken) finish(FINISHED);
                    };
                    handler.postDelayed(playbackDeadline,600000);
                } catch(RuntimeException e) {finish(FAILED);}
            });
            m.setOnCompletionListener(done -> {
                if(player==done && token==latestToken) finish(FINISHED);
            });
            m.setOnErrorListener((failed,what,extra) -> {
                if(player==failed && token==latestToken) finish(FAILED);
                return true;
            });
            preparing=true;
            report(PREPARING);
            m.prepareAsync();
            handler.postDelayed(() -> {
                if(player==m && preparing && token==latestToken) finish(FAILED);
            },10000);
        } catch(IOException | RuntimeException e) {
            finish(FAILED);
        } finally {
            if(temp!=null && temp.exists() && temp.delete() && temp.equals(pendingCleanup))
                pendingCleanup=null;
        }
    }

    @SuppressWarnings("deprecation")
    private boolean takeFocus(MediaPlayer m,long token) {
        if(audio==null) return false;
        focusListener=change -> handler.post(() -> {
            if(change<0 && player==m && token==latestToken) finish(STOPPED);
        });
        return audio.requestAudioFocus(focusListener,AudioManager.STREAM_MUSIC,
                AudioManager.AUDIOFOCUS_GAIN_TRANSIENT)==AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
    }

    private void report(int state) {
        Log.i("LocalMidiPreview","state="+state);
        listener.onState(latestToken,state);
    }
    private void finish(int state) {
        release();
        report(state);
    }
    @SuppressWarnings("deprecation")
    private void release() {
        preparing=false;
        if(playbackDeadline!=null) {
            handler.removeCallbacks(playbackDeadline);
            playbackDeadline=null;
        }
        MediaPlayer old=player;
        player=null;
        if(old!=null) {
            try {old.release();} catch(RuntimeException ignored) {}
        }
        AudioManager.OnAudioFocusChangeListener oldFocus=focusListener;
        focusListener=null;
        if(audio!=null && oldFocus!=null) {
            try {audio.abandonAudioFocus(oldFocus);} catch(RuntimeException ignored) {}
        }
        if(pendingCleanup!=null && (!pendingCleanup.exists() || pendingCleanup.delete())) pendingCleanup=null;
    }
}
