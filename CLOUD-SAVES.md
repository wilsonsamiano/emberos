# Cloud saves and save sync

Ember keeps saves the same way everywhere, on the handheld, the PC app (Linux, macOS,
Windows) and Android:

    <games folder>/saves/<system>/<game>.srm, .state, .state.auto ...

So a save made on one device can carry on on another. There are two ways to do it, and
they can be used together.

## Cloud saves (rclone)

Settings > **Saves**:

| Row | What it does |
| --- | --- |
| **Cloud saves** | On: saves sync with the cloud when Ember starts and after each game. Left/right picks the cloud login when there are several. Before you sign in (PC app), left/right picks Dropbox, Google Drive, OneDrive, pCloud or Box and A opens the browser to sign in. |
| **Sync saves now** | The same sync, now. |
| **Back up saves** | A copy of this device's saves. Earlier backups are kept by date. |
| **Restore last backup** | This device's last backup (on a new device: the newest backup of any device). Saves it replaces are kept in `.ember/cloud/undo/<date>`. |

In the cloud drive:

    Ember/saves/                        kept in step with every device
    Ember/backups/<device>/latest/      the last backup of that device
    Ember/backups/<device>/<date>/      what each later backup replaced or removed

How syncing decides: it is `rclone bisync`. A save changed on one side goes to the other.
When the same save changed on two devices between syncs, the newer one wins and the other
is kept next to it as `<name>.conflict1`. The first sync on a device (and after the games
folder moves) merges both sides and deletes nothing.

### Signing in

rclone keeps the login in a config file. Ember uses, in this order:

1. `<games folder>/.ember/rclone.conf`: where "Sign in" in the PC app writes it.
2. `<games folder>/rclone.conf` (moved into `.ember/` the first time), or on Android
   `Download/rclone.conf`.
3. On a PC: rclone's own config, if you already use rclone.

**Handheld**: put the card in your PC, start Ember with that card as its games folder
(it finds a card labelled ROMS by itself), and sign in under Settings > Saves. The login is
now on the card. Or, with the card in the handheld: turn on Settings > Network > **Network
share**, open its address in the PC's file browser, and copy the PC's
`~/Ember/.ember/rclone.conf` to the top of the **Games** share. Ember moves it into place.

**Which cloud**: Dropbox is the simplest. rclone's shared Google sign-in
[is being shut down](https://rclone.org/drive/#making-your-own-client-id) during 2026;
Google Drive then needs a client ID of your own in `rclone.conf`. A Box login can't be
copied to a second device (each use replaces it): sign in separately on each.

**What carries over**: in-game saves work between the handheld and the PC for consoles
whose emulators keep them alike (Game Boy, GBA, NES, SNES, Mega Drive, PlayStation...).
Save states only load in the same emulator, and the PC uses a better one for SNES,
PlayStation and Nintendo DS. Nintendo DS in-game saves are in different files too
(DeSmuME's `.dsv`, melonDS's `.sav`): pick DeSmuME 2015 under the game's X menu >
Emulator on the PC to share them. The game files need the same name on both devices.

**Android**: copy `rclone.conf` from your PC into the phone's Download folder.

### rclone itself

- Handheld: built in (Buildroot package `rclone-bin`, about 78 MB). A build without it
  also finds `<card>/.ember/bin/rclone`.
- Linux: in the AppImage and the tarball (`make package-desktop`). For an app you built
  yourself: `sudo pacman -S rclone`, `sudo apt install rclone` or `sudo dnf install rclone`
  (1.66 or newer for bisync's `--resync-mode`).
- macOS / Windows: from rclone.org, in PATH or next to Ember.
- Android: built into the APK as `lib/arm64-v8a/librclone.so` when built with
  `./gradlew assembleDebug -PrcloneVersion=v1.76.0` (or `-Prclone=<file>`).

What it did last is in `<games folder>/.ember/cloud/status` and `rclone.log` beside it.

## Save sync (Syncthing), with no cloud

Settings > Saves > **Save sync** (handheld) runs Syncthing and shares the saves folder as
**EmberOS saves**, folder ID `emberos-saves`. Open the address shown in About from a
computer, add your computer as a device, and accept the folder there:

- PC app: point it at the Ember games folder's `saves` (`~/Ember/saves` by default).
- Android: Syncthing-Fork, pointing at Ember's `ROMs/saves` folder.

Keep the same folder ID on every device, so they all share one folder. Syncthing's own
`.stfolder` and `.stversions` are left out of cloud saves, so both can be on.
