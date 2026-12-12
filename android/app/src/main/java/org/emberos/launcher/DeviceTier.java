/*
 * How much this phone or tablet can emulate: a tier from 0 to 3, from its
 * graphics (OpenGL ES version), memory and fastest processor core. The
 * launcher hides the consoles that need more (launcher/src/android.h,
 * AN_HEAVY), so they don't show up only to stutter.
 *
 *   0  anything:                     8- and 16-bit consoles, GBA, PlayStation...
 *   1  GLES 3.0, 2.5 GB, 1.8 GHz:   + N64, DS, PSP
 *   2  GLES 3.1, 3.5 GB, 2.2 GHz:   + Dreamcast / NAOMI
 *   3  GLES 3.2, 6 GB, 2.8 GHz:     + GameCube, Wii, PS2, 3DS
 *
 * GUESS: the limits come from what those emulators are known to need, not
 * from measurements on these devices yet.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
package org.emberos.launcher;

import android.app.ActivityManager;
import android.content.Context;
import android.content.pm.ConfigurationInfo;
import android.os.Build;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.IOException;

final class DeviceTier {
    private DeviceTier() {}

    static int glesVersion(Context c) {        /* 0x30002 is 3.2 */
        ActivityManager am = (ActivityManager) c.getSystemService(Context.ACTIVITY_SERVICE);
        ConfigurationInfo ci = am.getDeviceConfigurationInfo();
        return ci != null ? ci.reqGlEsVersion : 0x20000;
    }

    static long ramMb(Context c) {
        ActivityManager am = (ActivityManager) c.getSystemService(Context.ACTIVITY_SERVICE);
        ActivityManager.MemoryInfo mi = new ActivityManager.MemoryInfo();
        am.getMemoryInfo(mi);
        return mi.totalMem / (1024 * 1024);
    }

    /* the fastest core's top speed, in MHz (0 when the system doesn't say) */
    static int maxMhz() {
        int best = 0;
        File[] cpus = new File("/sys/devices/system/cpu").listFiles();
        if (cpus == null) return 0;
        for (File cpu : cpus) {
            if (!cpu.getName().matches("cpu[0-9]+")) continue;
            File f = new File(cpu, "cpufreq/cpuinfo_max_freq");
            try (BufferedReader r = new BufferedReader(new FileReader(f))) {
                String l = r.readLine();
                if (l != null) best = Math.max(best, Integer.parseInt(l.trim()) / 1000);
            } catch (IOException | NumberFormatException ignored) {
            }
        }
        return best;
    }

    static int tier(Context c) {
        int gl = glesVersion(c);
        long ram = ramMb(c);
        int mhz = maxMhz();
        boolean is64 = Build.SUPPORTED_64_BIT_ABIS.length > 0;
        if (mhz == 0) mhz = 1800;                /* unknown: middling */
        /* totalMem leaves out what the system keeps for itself: "4 GB" phones say about 3.6 */
        if (is64 && gl >= 0x30002 && ram >= 5500 && mhz >= 2800) return 3;
        if (is64 && gl >= 0x30001 && ram >= 3300 && mhz >= 2200) return 2;
        if (gl >= 0x30000 && ram >= 2300 && mhz >= 1800) return 1;
        return 0;
    }

    static String describe(Context c) {
        int gl = glesVersion(c);
        return Build.MANUFACTURER + " " + Build.MODEL + ", OpenGL ES " + (gl >> 16) + "." + (gl & 0xffff)
            + ", " + ramMb(c) + " MB, " + maxMhz() + " MHz, tier " + tier(c);
    }
}
