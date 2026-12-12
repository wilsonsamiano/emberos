/*
 * Starting a game in another app: emulators-android.cfg (in Ember's files,
 * and the user's own in the games folder) says which app, and how to hand it
 * the game. See that file for its lines.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
package org.emberos.launcher;

import android.content.ActivityNotFoundException;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Environment;
import android.provider.Settings;
import android.util.Log;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

final class Emulators {
    static final class Entry {
        String key, name, activity, how;
        String[] packages;
    }

    final List<Entry> entries = new ArrayList<>();
    final Map<String, String> coreNames = new HashMap<>();

    static Emulators load(Context c) {
        Emulators e = new Emulators();
        String roms = EmberFiles.romsDir(c);
        if (roms != null) e.read(new File(roms, "emulators-android.cfg"));
        e.read(new File(EmberFiles.shareDir(c), "emulators-android.cfg"));
        return e;
    }

    private void read(File f) {
        if (!f.exists()) return;
        try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(f), StandardCharsets.UTF_8))) {
            for (String line; (line = r.readLine()) != null; ) {
                line = line.trim();
                if (line.isEmpty() || line.startsWith("#")) continue;
                if (line.startsWith("core ") && line.contains("=")) {
                    String[] kv = line.substring(5).split("=", 2);
                    String k = kv[0].trim();
                    if (!coreNames.containsKey(k)) coreNames.put(k, kv[1].trim());
                    continue;
                }
                String[] p = line.split("\\|", -1);
                if (p.length < 5) continue;
                Entry en = new Entry();
                en.key = p[0].trim();
                en.name = p[1].trim();
                en.packages = p[2].trim().split("\\s+");
                en.activity = p[3].trim();
                en.how = p[4].trim();
                entries.add(en);
            }
        } catch (IOException ex) {
            Log.e(EmberFiles.TAG, f + ": " + ex);
        }
    }

    static boolean installed(Context c, String pkg) {
        try {
            c.getPackageManager().getPackageInfo(pkg, 0);
            return true;
        } catch (PackageManager.NameNotFoundException e) {
            return false;
        }
    }

    /* the lines for this console, in order */
    List<Entry> forSystem(String id, String core) {
        List<Entry> out = new ArrayList<>();
        boolean app = core.startsWith("app:") || core.equals("port");
        for (Entry e : entries)
            if (e.key.equals(id) || e.key.equals(core) || (!app && e.key.equals("*"))) out.add(e);
        return out;
    }

    /* Starts the game: null, or why it couldn't (shown in Ember) */
    String launch(Context c, String id, String name, String core, String rom) {
        List<Entry> list = forSystem(id, core);
        if (list.isEmpty()) return name + " games can't be played on Android yet";
        for (Entry e : list)
            for (String pkg : e.packages)
                if (installed(c, pkg)) return start(c, e, pkg, core, rom);
        /* none installed: say what to get */
        StringBuilder want = new StringBuilder();
        for (int i = 0; i < list.size(); i++) {
            if (i > 0) want.append(i == list.size() - 1 ? " or " : ", ");
            want.append(list.get(i).name);
        }
        return name + " games need " + want + ": get it from the Play Store (Settings > Library)";
    }

    private String start(Context c, Entry e, String pkg, String core, String rom) {
        Intent i;
        String how = e.how;
        if (how.equals("retroarch")) {
            String cn = coreNames.containsKey(core) ? coreNames.get(core) : core;
            i = new Intent(Intent.ACTION_MAIN);
            i.setComponent(new ComponentName(pkg, e.activity));
            i.putExtra("ROM", rom);
            i.putExtra("LIBRETRO", "/data/data/" + pkg + "/cores/" + cn + "_libretro_android.so");
            i.putExtra("CONFIGFILE", Environment.getExternalStorageDirectory().getAbsolutePath()
                + "/Android/data/" + pkg + "/files/retroarch.cfg");
            i.putExtra("QUITFOCUS", "");
            String ime = Settings.Secure.getString(c.getContentResolver(), Settings.Secure.DEFAULT_INPUT_METHOD);
            if (ime != null) i.putExtra("IME", ime);
        } else if (how.startsWith("extra ")) {
            String[] p = how.split("\\s+");
            if (p.length < 3) return "emulators-android.cfg: \"" + how + "\" needs a name and {path} or {uri}";
            i = new Intent(Intent.ACTION_VIEW);
            if (!e.activity.equals("-")) i.setComponent(new ComponentName(pkg, e.activity));
            else i.setPackage(pkg);
            if (p[2].equals("{uri}")) {
                Uri u = EmberFiles.fileUri(c, rom);
                if (u != null) {
                    i.putExtra(p[1], u.toString());
                    i.setData(u);       /* where the read permission travels */
                    i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
                } else i.putExtra(p[1], rom);   /* not in the picked folder: its path */
            } else i.putExtra(p[1], rom);
        } else if (how.equals("view")) {
            i = new Intent(Intent.ACTION_VIEW);
            if (!e.activity.equals("-")) i.setComponent(new ComponentName(pkg, e.activity));
            else i.setPackage(pkg);
            Uri u = EmberFiles.fileUri(c, rom);
            if (u == null) return "Pick the folder this game is in as the games folder (Settings > Library)";
            i.setDataAndType(u, "application/octet-stream");
            i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
        } else {
            return "emulators-android.cfg: unknown way to start \"" + how + "\"";
        }
        i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        Log.i(EmberFiles.TAG, "starting " + i + " " + i.getExtras());
        try {
            c.startActivity(i);
            return null;
        } catch (ActivityNotFoundException | SecurityException ex) {
            Log.e(EmberFiles.TAG, "start " + pkg + ": " + ex);
            return e.name + " didn't start: " + ex.getMessage();
        }
    }
}
