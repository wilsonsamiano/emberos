/*
 * The games folder, picked with Android's folder picker.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
package org.emberos.launcher;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.widget.Toast;

final class FolderPicker {
    static final int REQUEST = 4242;

    private FolderPicker() {}

    static void open(Activity a) {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION
            | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION | Intent.FLAG_GRANT_PREFIX_URI_PERMISSION);
        /* start where the games are now, when the picker allows it */
        String now = EmberFiles.romsDir(a);
        String root = android.os.Environment.getExternalStorageDirectory().getAbsolutePath() + "/";
        if (now != null && now.startsWith(root))
            i.putExtra(DocumentsContract.EXTRA_INITIAL_URI,
                DocumentsContract.buildDocumentUri("com.android.externalstorage.documents", "primary:" + now.substring(root.length())));
        try {
            a.startActivityForResult(i, REQUEST);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(a, "This device has no folder picker", Toast.LENGTH_LONG).show();
        }
    }

    /* from onActivityResult: true when a usable folder was picked */
    static boolean picked(Activity a, int request, int result, Intent data) {
        if (request != REQUEST || result != Activity.RESULT_OK || data == null || data.getData() == null) return false;
        Uri tree = data.getData();
        String path = EmberFiles.treeToPath(tree);
        if (path == null) {
            Toast.makeText(a, "Pick a folder on this device's storage or its SD card", Toast.LENGTH_LONG).show();
            return false;
        }
        try {
            a.getContentResolver().takePersistableUriPermission(tree,
                Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
        } catch (SecurityException e) {
            /* still usable as a path; Dolphin and PPSSPP then get the path */
        }
        if (!EmberFiles.setRomsDir(a, path)) {
            Toast.makeText(a, "Could not save the games folder", Toast.LENGTH_LONG).show();
            return false;
        }
        Toast.makeText(a, "Games folder: " + path, Toast.LENGTH_LONG).show();
        return true;
    }
}
