/*
 * The first screen: file access, the games folder and the emulator apps.
 * Goes straight on to Ember when the first two are done (unless opened from
 * Ember's Settings, with EXTRA_STAY).
 *
 * Plain Android views made in code: no layout files, no AndroidX.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
package org.emberos.launcher;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

public class SetupActivity extends Activity {
    static final String EXTRA_STAY = "stay";
    private static final int REQUEST_PERMS = 4243;

    /* the apps worth getting, for the list at the bottom: name, package (Play Store) */
    static final String[][] APPS = {
        {"RetroArch (most consoles)", "com.retroarch"},
        {"PPSSPP (PSP)", "org.ppsspp.ppsspp"},
        {"Dolphin (GameCube, Wii)", "org.dolphinemu.dolphinemu"},
    };
    /* the other names they are installed under */
    static final String[][] ALSO = {
        {"com.retroarch.aarch64", "com.retroarch.ra32"},
        {"org.ppsspp.ppssppgold"},
        {"org.dolphinemu.mmjr"},
    };

    private LinearLayout box;

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        ScrollView sv = new ScrollView(this);
        sv.setBackgroundColor(Color.rgb(0x17, 0x12, 0x10));
        box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(24);
        box.setPadding(pad, pad, pad, pad);
        sv.addView(box);
        setContentView(sv);
    }

    @Override
    protected void onResume() {
        super.onResume();
        boolean files = EmberFiles.hasFileAccess(this), folder = EmberFiles.romsDir(this) != null;
        if (files && folder && !getIntent().getBooleanExtra(EXTRA_STAY, false)) { startEmber(); return; }
        draw(files, folder);
    }

    private void draw(boolean files, boolean folder) {
        box.removeAllViews();
        TextView t = text("Ember", 30, true);
        box.addView(t);
        box.addView(text("Your games, from one place. Most consoles play right inside Ember; its emulators download by themselves the first time.", 16, false));

        box.addView(text("1. Access to your files", 20, true));
        box.addView(text(files ? "Done." : "Ember reads your games folder and keeps your saves beside your games (and hands games to RetroArch, which "
            + "needs their file paths). Android calls this \"All files access\": turn it on for Ember on the next screen.", 15, false));
        if (!files) box.addView(button("Allow access", v -> askFileAccess()));

        String dir = EmberFiles.romsDir(this);
        box.addView(text("2. Your games folder", 20, true));
        box.addView(text(dir != null ? dir : "Pick the folder with your games: one folder per console inside it "
            + "(gba, snes, psx...), like on Ember's handhelds. An empty folder gets them made for you.", 15, false));
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.addView(button(dir != null ? "Choose another" : "Choose folder", v -> FolderPicker.open(this)));
        if (dir == null) row.addView(button("Use Internal storage/ROMs", v -> {
            if (EmberFiles.setRomsDir(this, EmberFiles.defaultRomsDir())) onResume();
        }));
        box.addView(row);

        box.addView(text("3. Emulator apps (optional)", 20, true));
        box.addView(text("Only for N64, DS, PSP, Dreamcast, GameCube, Wii, PS2 and 3DS, which Ember can't play by itself yet.", 15, false));
        for (int i = 0; i < APPS.length; i++) {
            final String pkg = APPS[i][1];
            boolean have = Emulators.installed(this, pkg);
            for (String o : ALSO[i]) have |= Emulators.installed(this, o);
            LinearLayout r = new LinearLayout(this);
            r.setOrientation(LinearLayout.HORIZONTAL);
            r.setGravity(Gravity.CENTER_VERTICAL);
            TextView name = text(APPS[i][0] + (have ? ": installed" : ""), 15, false);
            name.setLayoutParams(new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
            r.addView(name);
            if (!have) r.addView(button("Get it", v -> openStore(this, pkg)));
            box.addView(r);
        }
        box.addView(text("In RetroArch, download each console's core once (Main Menu > Load Core > Download a Core).", 14, false));

        Button start = button("Start Ember", v -> startEmber());
        start.setEnabled(files && folder);
        box.addView(start);
    }

    private void askFileAccess() {
        if (Build.VERSION.SDK_INT >= 30) {
            try {
                startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + getPackageName())));
            } catch (ActivityNotFoundException e) {
                startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
            }
        } else {
            requestPermissions(new String[]{android.Manifest.permission.READ_EXTERNAL_STORAGE,
                android.Manifest.permission.WRITE_EXTERNAL_STORAGE}, REQUEST_PERMS);
        }
    }

    static void openStore(Context c, String pkg) {
        Intent i = new Intent(Intent.ACTION_VIEW, Uri.parse("market://details?id=" + pkg));
        i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        try {
            c.startActivity(i);
        } catch (ActivityNotFoundException e) {
            i.setData(Uri.parse("https://play.google.com/store/apps/details?id=" + pkg));
            try { c.startActivity(i); } catch (ActivityNotFoundException ignored) { }
        }
    }

    private void startEmber() {
        startActivity(new Intent(this, EmberActivity.class));
        finish();
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        FolderPicker.picked(this, request, result, data);
    }

    private int dp(int v) { return (int) (v * getResources().getDisplayMetrics().density + 0.5f); }

    private TextView text(String s, int sp, boolean bold) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(sp);
        t.setTextColor(bold ? Color.rgb(0xff, 0x9a, 0x3c) : Color.rgb(0xee, 0xe6, 0xdf));
        if (bold) t.setTypeface(Typeface.DEFAULT_BOLD);
        t.setPadding(0, dp(bold ? 16 : 4), 0, dp(4));
        return t;
    }

    private Button button(String s, View.OnClickListener l) {
        Button b = new Button(this);
        b.setText(s);
        b.setOnClickListener(l);
        b.setAllCaps(false);
        return b;
    }
}
