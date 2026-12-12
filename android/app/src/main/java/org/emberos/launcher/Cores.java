/*
 * The emulators the launcher plays games with itself (launcher/src/play.h):
 * libretro cores, downloaded once from libretro's build server (the same
 * files RetroArch for Android downloads) into <files>/cores.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
package org.emberos.launcher;

import android.content.Context;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

final class Cores {
    static final String SERVER = "https://buildbot.libretro.com/nightly/android/latest/";

    private Cores() {}

    /* the build server's name for the processor this copy of Ember runs on */
    static String abi(Context c) {
        String dir = c.getApplicationInfo().nativeLibraryDir;
        String last = dir.substring(dir.lastIndexOf('/') + 1);
        switch (last) {
            case "arm64": return "arm64-v8a";
            case "arm": return "armeabi-v7a";
            case "x86": return "x86";
            default: return "x86_64";
        }
    }

    static String download(Context c, String core) {
        if (!core.matches("[a-z0-9_]+")) return "Unknown emulator \"" + core + "\"";
        File dir = new File(c.getFilesDir(), "cores");
        //noinspection ResultOfMethodCallIgnored
        dir.mkdirs();
        String name = core + "_libretro_android.so";
        File out = new File(dir, name), tmp = new File(dir, name + ".part");
        String url = SERVER + abi(c) + "/" + name + ".zip";
        HttpURLConnection h = null;
        try {
            h = (HttpURLConnection) new URL(url).openConnection();
            h.setConnectTimeout(15000);
            h.setReadTimeout(30000);
            if (h.getResponseCode() == 404) return "NOTFOUND: no " + core + " core for " + abi(c);
            if (h.getResponseCode() != 200) return "Could not download the " + core + " emulator (" + h.getResponseCode() + ")";
            try (InputStream in = h.getInputStream(); ZipInputStream z = new ZipInputStream(in)) {
                for (ZipEntry e; (e = z.getNextEntry()) != null; ) {
                    if (!e.getName().endsWith(".so")) continue;
                    try (OutputStream o = new FileOutputStream(tmp)) {
                        byte[] b = new byte[65536];
                        for (int n; (n = z.read(b)) > 0; ) o.write(b, 0, n);
                    }
                    if (!tmp.renameTo(out)) return "Could not save the " + core + " emulator";
                    Log.i(EmberFiles.TAG, "core " + core + " from " + url);
                    return "";
                }
            }
            return "The " + core + " download had no emulator in it";
        } catch (IOException e) {
            Log.e(EmberFiles.TAG, url + ": " + e);
            return "Could not download the " + core + " emulator: no internet?";
        } finally {
            if (h != null) h.disconnect();
            //noinspection ResultOfMethodCallIgnored
            tmp.delete();
        }
    }
}
