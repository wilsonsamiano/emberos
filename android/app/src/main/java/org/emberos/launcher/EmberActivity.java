package org.emberos.launcher;

import android.os.Bundle;
import android.system.ErrnoException;
import android.system.Os;

import org.libsdl.app.SDLActivity;

public class EmberActivity extends SDLActivity {

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // Cloud saves (launcher/src/cloud.h): rclone is packaged as
        // lib/<abi>/librclone.so, as Android only runs programs from the
        // app's native library folder. Tell the launcher where that is.
        try {
            Os.setenv("EMBER_NATIVE_LIB_DIR", getApplicationInfo().nativeLibraryDir, true);
        } catch (ErrnoException e) {
            // no cloud saves then; everything else works
        }
        super.onCreate(savedInstanceState);
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL2",
            "SDL2_image",
            "SDL2_ttf",
            "main"
        };
    }

    @Override
    protected String getMainFunction() {
        return "SDL_main";
    }
}
