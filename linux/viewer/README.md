# TailRemote Omarchy

This branch adds a native Wayland window to the Linux hub. The window embeds the remote machine’s existing TailRemote page in Qt WebEngine. The remote machine can run stock TailRemote 2.6.0. Only the computer you type on needs this build.

## Try it

1. Open **TailRemote Omarchy** and select a trusted HTTPS peer on your tailnet.
2. Turn on **Capture input**, click the remote desktop and wait for **Capturing**. Try **Super + Space** for the remote Omarchy menu or **Super + 1** for the first workspace.
3. Use the fullscreen icon beside **×**. During fullscreen capture, hover at the top-right edge for a moment to reveal the bar.
4. Click **×** to disconnect and close the viewer, even with capture on. To release the keyboard and keep the session open, press **Ctrl + Alt + Super + Esc**.

Hover over a device name to see its full address. The capture button shows its current state. In narrow windows, hover over the button to see the release shortcut.

Capture starts off in every new window. The switch controls shortcut routing. Ordinary keyboard and mouse input still go to the focused remote desktop when the switch is off.

When enabled, capture pauses while the window is inactive, the desktop loses focus, a dialog opens or video pauses. It resumes when the remote desktop is focused and playing again. The compositor can reserve individual shortcuts. **Waiting** means Wayland has yet to grant the request. **Capture unavailable** means the viewer could not find the shortcut inhibition protocol.

## Build and install on Omarchy

Use the standard [Linux build dependencies](../README.md#build-from-source) plus a C++17 compiler, Qt 6 with matching private GUI headers, Qt Wayland and Qt WebEngine with H.264 WebRTC support. The tested Arch packages include `qt6-base`, `qt6-wayland`, `qt6-svg`, `qt6-webengine` and `wayland-protocols`. Rebuild after Qt upgrades because the Wayland surface accessor uses Qt private headers.

From the repository root, run the following commands as your own user.

```sh
linux/viewer/install-local.sh
tailremote-omarchy
```

The installer writes two binaries under `~/.local/lib/tailremote-omarchy`, a launcher in `~/.local/bin` and a desktop entry in the user applications directory. It leaves the distribution package and host service in place. The extra hub runs with `--no-tray` so it can coexist with the stock panel. Both see the same local host.

To open a specific peer directly, supply its full HTTPS address.

```sh
tailremote-omarchy https://machine.tailnet.ts.net:7443
```

To use the regular browser for this launch, run `TAILREMOTE_USE_BROWSER=1 tailremote-omarchy` and choose a peer. The original browser launch path also handles HTTP peers and missing viewer binaries. Default builds omit the feature unless configured with `-DTR_NATIVE_VIEWER=ON`.

## Verification

```sh
cmake --build .build/omarchy -j3
ctest --test-dir .build/omarchy --output-on-failure
.build/omarchy/viewer/test_viewer --wayland
.build/omarchy/viewer/test_viewer --wayland --fullscreen-close
```

Keep the test window focused until it closes. The two Wayland runs each use a local canvas stream, request a real Wayland shortcut inhibitor, send a simulated Super + 1 within Qt and check the browser event. They also check H.264 receiver support, text fields, video pause, dialogs, fullscreen, emergency release and closing the captured viewer in windowed and fullscreen modes. Neither opens a remote session.

For a two-machine check, observe which machine changes workspaces, try opening the remote terminal with **Super + Enter**, then release capture and confirm **Super + Space** opens the local menu. Test both windowed and fullscreen operation.

## Scope

The viewer uses the host page’s existing input, WebRTC and display controls. It relies on the TailRemote 2.6.0 desktop, video and connection elements. There is no automatic display resizing in this first version. Use the remote page’s **Display** controls for virtual displays. Clipboard and file transfers depend on Qt WebEngine support and have not been verified between machines.
