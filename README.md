# GD Frame Recorder & Replayer — prototype v0.2

Target: Geometry Dash Android 2.2.145, Geode Android64.

## Included
- In-level REC / STOP / SAVE / LOAD / PLAY / LOOP controls.
- Per-PlayLayer-update player transform samples (position, rotation, scale, visibility).
- Input down/up events with update index.
- Text recording file `recording.gdfr` in the Geode mod save directory.

## Important limitations
This is experimental source, not a compiled or tested `.geode` binary. The exact Geode SDK/Geode 1.9.1 bindings and Android64 ABI must be used to compile it. Hook signatures and cocos menu APIs must be validated by the compiler against the user's installed SDK.

"Full frame" here means player transform telemetry plus input transitions. It is NOT a full physics snapshot, pixel recording, or full-level object capture. The replay injects recorded button transitions; it does not force recorded positions back onto the player and is not guaranteed deterministic. Use offline/practice testing and back up saves.

The simple loop option restarts the recorded input sequence; it does not automatically reset the level to its initial state. A user must restart the level or implement a verified reset hook for deterministic loop playback.

## Build
Install the Geode SDK/CLI matching the installed loader, Android NDK, and set `GEODE_SDK` and `ANDROID_NDK_ROOT`.

```sh
geode sdk install-binaries -p android64
geode build -p android64
```

Geode's current Android build instructions:
https://github.com/geode-sdk/docs/blob/main/getting-started/create-mod.md

After a successful build, copy the `.geode` from `build-android64` to:

`/storage/emulated/0/Android/media/com.geode.launcher/game/geode/mods/`

Enable it in Geode. If it fails to load, send the complete build error or Geode crash log so the API mismatches can be corrected.
