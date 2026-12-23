package org.emberos.brightguard;

import android.content.Context;
import android.net.wifi.WifiManager;
import android.os.Bundle;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

/** Brightguard: SDL runs the game; this keeps the screen on and lets other devices find a world hosted here. */
public class GameActivity extends SDLActivity {
    private WifiManager.MulticastLock lock;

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
