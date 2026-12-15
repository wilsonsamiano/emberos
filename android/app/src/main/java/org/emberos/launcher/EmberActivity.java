/*
 * Ember itself: the launcher (launcher/src/main.c) in SDL's activity.
 * android.h in the launcher calls launchGame() and openSettings() here.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
package org.emberos.launcher;

import android.app.AlertDialog;
import android.content.Intent;
import android.os.Bundle;

import org.libsdl.app.SDLActivity;

public class EmberActivity extends SDLActivity {

    @Override
    protected void onCreate(Bundle saved) {
        EmberFiles.prepare(this);          /* before SDL starts the launcher */
        super.onCreate(saved);
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL2", "SDL2_image", "SDL2_ttf", "main"};
    }

    /* the launcher keeps its state in C globals, which survive in a process
       Android keeps around: start it fresh each time */
    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (isFinishing()) System.exit(0);
    }

    /* from android.h (the launcher's thread): starts the game, null or why not */
    public String launchGame(String system, String name, String core, String rom) {
        return Emulators.load(this).launch(this, system, name, core, rom);
    }

    /* from android.h: a built-in emulator (libretro core) for the launcher's
       player (play.h), from libretro's build server. "" when it is there,
       else why not. Runs on the launcher's thread, which waits for it. */
    public String downloadCore(String core) {
        return Cores.download(this, core);
    }

    /* Settings > Library > Games folder & emulators */
    public String openSettings() {
        runOnUiThread(() -> {
            String dir = EmberFiles.romsDir(this);
            java.util.List<String> items = new java.util.ArrayList<>();
            items.add("Choose games folder (now " + (dir != null ? dir : "none") + ")");
            for (int i = 0; i < SetupActivity.APPS.length; i++) {
                boolean have = Emulators.installed(this, SetupActivity.APPS[i][1]);
                for (String o : SetupActivity.ALSO[i]) have |= Emulators.installed(this, o);
                items.add(SetupActivity.APPS[i][0] + (have ? ": installed" : ": get it from the Play Store"));
            }
            new AlertDialog.Builder(this)
                .setTitle("Games folder & emulators")
                .setItems(items.toArray(new String[0]), (d, which) -> {
                    if (which == 0) FolderPicker.open(this);
                    else SetupActivity.openStore(this, SetupActivity.APPS[which - 1][1]);
                })
                .setNegativeButton("Close", null)
                .show();
        });
        return null;
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        /* the launcher sees the new folder when it is back in front (android.h) */
        FolderPicker.picked(this, request, result, data);
    }
}
