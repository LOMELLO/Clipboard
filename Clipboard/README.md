# Clipboard 

Fast conectivity between multiply devices (mac, win, linux, android) with fluent design

## Windows installer

A themed, offline installer is available under `packaging/windows`. It installs
Clipboard for the current user, offers desktop/startup options, adds a Start menu
shortcut, and supports updates and standard Windows uninstallation. See the
[build and verification instructions](packaging/windows/README.md).

## Linux installer

A self-extracting installer and a portable AppImage for x86_64 are built with the
scripts under `packaging/linux`. The installer needs no administrator rights: it
installs Clipboard for the current user, adds an application menu entry, offers
login startup and a desktop shortcut, and supports updates and uninstallation.
See the [build and verification instructions](packaging/linux/README.md), which
also describe how the app behaves on X11 and Wayland.

## Bluetooth startup

Bluetooth starts automatically when Clipboard opens, including when launched at
system login. In **Settings → Devices**, **Bluetooth on startup** is enabled by
default. Disable it to restore the last explicitly selected connection type
(Wi-Fi or Bluetooth) instead.

Pair the devices in system settings, open Clipboard on both, and connect once.
The app saves the address and name of the last successful Clipboard Bluetooth
connection, including connections initiated by the other device. Older versions
did not save this information, so one connection after updating is necessary.
The saved device remains in the list even when it is not discoverable.

At startup the app requests Bluetooth permission, powers on the adapter where
supported, waits until it is ready, and reconnects directly to the saved address.
The operating system may require confirmation to enable Bluetooth. On macOS,
Bluetooth must be enabled in system settings; the app resumes when it turns on.
See [Qt's platform notes](https://doc.qt.io/qt-6.9/qbluetoothlocaldevice.html#powerOn).

An unavailable device is retried after 5, 10, 20, then 30 seconds between attempts.
Each connection attempt has a 20-second timeout. Switching to Wi-Fi stops retries.
Pressing Disconnect or choosing another device suspends local automatic attempts
until a connection succeeds, Bluetooth mode is reselected, or the app restarts.
Only successful connections replace the saved device.

## Bluetooth photos and files

Bluetooth sync supports text, copied images (including screenshots), and copied
files. Select files in your file manager and copy them as usual. A selection may
contain up to **32 files and 5 MiB (5,242,880 bytes) in total**; the same size limit
applies to a single photo and to text. Clipboard images are sent as PNG; copied
files keep their original bytes and names. Directories are not transferred.

Update Clipboard on **both devices** before sending attachments. Text retains
the previous wire format, but older versions cannot receive attachments. Large
items are skipped with an explanation in **Settings → Devices → Bluetooth**;
use Wi-Fi for larger desktop files. Transfer status also appears there. If no
device is connected, the most recently copied item waits for the connection.
An interrupted transfer never replaces the receiving clipboard with a partial
file; copy the item again after reconnecting.

Received items are immediately available in the clipboard and History. Selecting
a file or group in History copies the actual files, ready to paste into a file
manager or an app that accepts attachments. Files are kept in the app's cache;
save needed files elsewhere before clearing history. Files with the same name
and different contents are kept separately.

On Android, copy a photo/file and bring Clipboard to the foreground, use **Send
clipboard** in the notification, or choose **Share → Clipboard sync** (including
multiple files). URI attachments imported on Android have the same 5 MiB/32-file
limit. Receiving and copying files uses Android content URIs with read grants,
so other apps can paste the attachment. Availability of background clipboard
reading still depends on the existing Android permissions and system restrictions.

## Remote keyboard

Type on a computer from the phone. On Android, open the **Keyboard** tab, place
the cursor in a text field on the computer, and type. Text appears as you type,
including autocorrect, swipe typing, other languages, and emoji. The buttons under
the field send Esc, Tab, the arrow keys, Backspace, and Enter. **Clear** empties
the field without deleting anything on the computer.

The computer does not accept typing until you turn on **Settings → Devices →
Typing from phone** there. While this is on, any device running Clipboard in the
same Wi-Fi network can type on the computer, so use it only in networks you trust.
Over Wi-Fi the phone types on every computer it found that has this option on;
over Bluetooth it types on the connected computer.

- **Windows:** works in any app except apps that run as administrator, which
  Windows protects from simulated input.
- **Linux:** needs an X11 session. On Wayland, only apps that run through XWayland
  receive the text. Building requires `libxtst-dev` and `libxkbcommon-dev`.
- **macOS:** not supported yet.

Update Clipboard on both devices. Older versions ignore the keystrokes; over
Bluetooth they report an invalid attachment instead.

The field on the phone holds what was typed since it was last cleared, and
corrections are sent as Backspace and arrow presses. Arrows, Tab, Esc, and the
Enter button start a new, empty field. If you click elsewhere or type on the
computer's keyboard, tap **Clear** before you correct earlier text from the phone.

## Regression tests

With Qt 6 (including Qt Test) and a desktop compiler configured:

```sh
cmake -S . -B build -DCLIPBOARD_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The tests use temporary settings and do not access a Bluetooth adapter. They check
startup preferences, remembered peers, delayed adapter readiness, retry after
failure, incoming connections, cancellation, and the settings page bindings.
The transfer tests cover binary/image/empty-file round trips, the size boundary,
fragmented messages, short writes and backpressure, bounded queues, disconnects,
malformed messages, safe file names, grouped files, history copying, and echo
suppression with history disabled.
The remote keyboard tests check that edits of the phone's field turn into the
right keystrokes (including emoji and accents), message limits and validation, the
Bluetooth encoding, and ordered delivery over one Wi-Fi connection. On Linux,
`tst_input_injector` types into a real window; run it under X11, for example
`xvfb-run ctest --test-dir build --output-on-failure` (without a display it is skipped).

Hardware check: connect two devices once, restart Clipboard without opening
settings, and copy text in both directions. Repeat with the second app initially
closed, then open it and verify reconnection. Also check startup with Bluetooth
off, the system permission prompt, and switching to Wi-Fi during a pending retry.
Copy a screenshot, a small binary file, an empty file, and a multi-file selection
in both directions. Verify pasted bytes, Android Share and History copying, a
selection exceeding 5 MiB, and disconnect/reconnect midway through a transfer.
