package org.emberos.brightguard;

import android.content.Context;
import android.content.pm.ActivityInfo;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Bundle;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

/** Brightguard: SDL runs the game; this keeps the screen on and lets other devices find a world hosted here. */
public class GameActivity extends SDLActivity {
    private WifiManager.MulticastLock lock;
    private int how;                         /* 0 turns with the device, 1 upright, 2 flat */

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL2", "SDL2_image", "SDL2_ttf", "main"};
    }

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        /* without this lock Android drops the broadcasts that ask "is there a world here?" */
        WifiManager wifi = (WifiManager) getApplicationContext().getSystemService(Context.WIFI_SERVICE);
        if (wifi != null) {
            lock = wifi.createMulticastLock("brightguard");
            lock.setReferenceCounted(false);
        }
    }

    /* SDL asks once, when it opens its window; the player's choice comes after that */
    @Override
    public void setOrientationBis(int w, int h, boolean resizable, String hint) {
        setRequestedOrientation(how == 1 ? ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT
            : how == 2 ? ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE : ActivityInfo.SCREEN_ORIENTATION_FULL_USER);
    }

    /** Called by the game (set_turn in main.c), at the start and when the player changes it. */
    public void turn(int to) {
        runOnUiThread(() -> {
            how = to;
            setOrientationBis(0, 0, true, "");
            if (Build.VERSION.SDK_INT >= 28) {           /* nothing of the game behind a camera hole */
                WindowManager.LayoutParams p = getWindow().getAttributes();
                p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_NEVER;
                getWindow().setAttributes(p);
            }
        });
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (lock != null) lock.acquire();
    }

    @Override
    protected void onPause() {
        if (lock != null && lock.isHeld()) lock.release();
        super.onPause();
    }

    /* the game keeps its state in C globals, which survive in a process
       Android keeps around: start it fresh each time */
    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (isFinishing()) System.exit(0);
    }
}
