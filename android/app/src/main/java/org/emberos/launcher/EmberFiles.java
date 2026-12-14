/*
 * Where Ember keeps things on Android, and the games folder.
 *
 *  - Ember's pictures, themes, sounds and systems.cfg are in the APK's assets
 *    (assets/ember, from android/prepare-assets.sh). The launcher reads plain
 *    files, so they are copied to <files>/share/ember once per installed
 *    version, and EMBER_SHARE points there.
 *  - The games folder is picked with Android's folder picker (the Storage
 *    Access Framework). The launcher reads it as a plain folder (it needs
 *    "All files access" for that), and so does RetroArch, which only takes
 *    file paths: the picked folder is turned back into its path and written
 *    to <files>/ember/roms_dir, where the launcher looks (desktop.h).
 *    The picker's address is kept too, for the apps that take content://
 *    addresses (Dolphin, PPSSPP).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
package org.emberos.launcher;

import android.content.Context;
import android.content.SharedPreferences;
import android.content.UriPermission;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.res.AssetManager;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.system.Os;
import android.util.Log;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;

final class EmberFiles {
    static final String TAG = "ember";
    private static final String EXT_AUTHORITY = "com.android.externalstorage.documents";

    private EmberFiles() {}

    static SharedPreferences prefs(Context c) {
        return c.getSharedPreferences("ember", Context.MODE_PRIVATE);
    }

    /* Android 11 and later: "All files access"; before: the storage permission */
    static boolean hasFileAccess(Context c) {
        if (Build.VERSION.SDK_INT >= 30) return Environment.isExternalStorageManager();
        return c.checkSelfPermission(android.Manifest.permission.READ_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED
            && c.checkSelfPermission(android.Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
    }

    static File romsFile(Context c) {
        return new File(new File(c.getFilesDir(), "ember"), "roms_dir");
    }

    /* the games folder, or null before one is picked */
    static String romsDir(Context c) {
        File f = romsFile(c);
        if (!f.exists()) return null;
        try (InputStream in = new FileInputStream(f)) {
            byte[] b = new byte[4096];
            int n = in.read(b);
            if (n <= 0) return null;
            String s = new String(b, 0, n, StandardCharsets.UTF_8).trim();
            return s.isEmpty() ? null : s;
        } catch (IOException e) {
            return null;
        }
    }

    static boolean setRomsDir(Context c, String path) {
        File f = romsFile(c);
        //noinspection ResultOfMethodCallIgnored
        f.getParentFile().mkdirs();
        new File(path).mkdirs();
        try (OutputStream o = new FileOutputStream(f)) {
            o.write((path + "\n").getBytes(StandardCharsets.UTF_8));
            return true;
        } catch (IOException e) {
            Log.e(TAG, "roms_dir: " + e);
            return false;
        }
    }

    /* "Internal storage/ROMs": where Ember puts games when nothing else is picked */
    static String defaultRomsDir() {
        return new File(Environment.getExternalStorageDirectory(), "ROMs").getAbsolutePath();
    }

    /* the folder picker's address -> its path: "primary:ROMs" is
       /storage/emulated/0/ROMs, "1234-ABCD:ROMs" the SD card's /storage/1234-ABCD/ROMs.
       null for folders that aren't on this device's storage (Google Drive...) */
    static String treeToPath(Uri tree) {
        if (tree == null || !EXT_AUTHORITY.equals(tree.getAuthority())) return null;
        String id;
        try {
            id = DocumentsContract.getTreeDocumentId(tree);
        } catch (IllegalArgumentException e) {
            return null;
        }
        int colon = id.indexOf(':');
        if (colon < 0) return null;
        String vol = id.substring(0, colon), rel = id.substring(colon + 1);
        String root = "primary".equalsIgnoreCase(vol)
            ? Environment.getExternalStorageDirectory().getAbsolutePath()
            : "/storage/" + vol;
        return rel.isEmpty() ? root : root + "/" + rel;
    }

    /* a content:// address for a file in the picked folder (Dolphin, PPSSPP
       open it without file access of their own), or null */
    static Uri fileUri(Context c, String path) {
        for (UriPermission p : c.getContentResolver().getPersistedUriPermissions()) {
            Uri tree = p.getUri();
            String base = treeToPath(tree);
            if (base == null || !p.isReadPermission()) continue;
            if (!path.startsWith(base + "/")) continue;
            String treeId = DocumentsContract.getTreeDocumentId(tree);
            String rel = path.substring(base.length() + 1);
            String docId = treeId.endsWith(":") ? treeId + rel : treeId + "/" + rel;
            return DocumentsContract.buildDocumentUriUsingTree(tree, docId);
        }
        return null;
    }

    /* the copy of assets/ember in <files>/share/ember, made again after each update */
    static File shareDir(Context c) {
        return new File(new File(c.getFilesDir(), "share"), "ember");
    }

    static void prepare(Context c) {
        File share = shareDir(c);
        String stamp = "";
        try {
            PackageInfo pi = c.getPackageManager().getPackageInfo(c.getPackageName(), 0);
            stamp = pi.versionName + " " + pi.lastUpdateTime;
        } catch (PackageManager.NameNotFoundException ignored) {
        }
        File mark = new File(share, ".installed");
        String had = "";
        try (InputStream in = new FileInputStream(mark)) {
            byte[] b = new byte[256];
            int n = in.read(b);
            if (n > 0) had = new String(b, 0, n, StandardCharsets.UTF_8);
        } catch (IOException ignored) {
        }
        if (!stamp.equals(had)) {
            deleteTree(share);
            try {
                copyAssets(c.getAssets(), "ember", share);
                try (OutputStream o = new FileOutputStream(mark)) { o.write(stamp.getBytes(StandardCharsets.UTF_8)); }
            } catch (IOException e) {
                Log.e(TAG, "copying Ember's files: " + e);
            }
        }
        try {
            Os.setenv("EMBER_SHARE", share.getAbsolutePath(), true);
            Os.setenv("HOME", c.getFilesDir().getAbsolutePath(), true);
            Os.setenv("TMPDIR", c.getCacheDir().getAbsolutePath(), true);
            /* cloud saves (launcher/src/cloud.h): rclone is packaged as
               lib/<abi>/librclone.so, as Android only runs programs from the
               app's native library folder */
            Os.setenv("EMBER_NATIVE_LIB_DIR", c.getApplicationInfo().nativeLibraryDir, true);
            Os.setenv("EMBER_TIER", String.valueOf(DeviceTier.tier(c)), true);
            Os.setenv("EMBER_DEVICE", DeviceTier.describe(c), true);
            Log.i(TAG, DeviceTier.describe(c));
        } catch (Exception e) {
            Log.e(TAG, "setenv: " + e);
        }
    }

    private static void copyAssets(AssetManager am, String from, File to) throws IOException {
        String[] list = am.list(from);
        if (list == null || list.length == 0) {           /* a file */
            //noinspection ResultOfMethodCallIgnored
            to.getParentFile().mkdirs();
            try (InputStream in = am.open(from); OutputStream o = new FileOutputStream(to)) {
                byte[] b = new byte[65536];
                for (int n; (n = in.read(b)) > 0; ) o.write(b, 0, n);
            }
            return;
        }
        //noinspection ResultOfMethodCallIgnored
        to.mkdirs();
        for (String name : list) copyAssets(am, from + "/" + name, new File(to, name));
    }

    private static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null) for (File k : kids) deleteTree(k);
        //noinspection ResultOfMethodCallIgnored
        f.delete();
    }
}
