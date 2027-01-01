# pipewire-bluetooth-backoff

Fixes Bluetooth mouse lag on Linux that starts when multipoint headphones or earbuds switch to your phone.

## The problem

- Your headphones are connected to both your computer and your phone.
- Your computer is playing audio. The phone rings or plays a video, and the headphones switch to it.
- The Bluetooth mouse on the computer starts to stutter. The touchpad and wired mice are fine.
- It stops when the phone stops or the computer's audio is paused.

While the headphones are busy with the phone, they are slow to acknowledge the audio packets the computer keeps sending. The Bluetooth adapter repeats each packet until it is acknowledged. That takes up nearly all radio time, and the mouse shares the same radio.

## The fix

A small patch for PipeWire's Bluetooth plugin. When a packet has been stuck for 100 ms, PipeWire stops sending the whole stream and only sends single packets, with growing gaps in between. Once they get through quickly again, normal playback continues. There is no background service, and nothing changes while the connection is fine.

Measured on my laptop with audio playing:

| | Mouse updates per second | Audio packets per second |
|---|---|---|
| Phone silent | 114 | 47 |
| Phone in use, without the patch | about 38 | about 23 |
| Phone in use, with the patch | 113–115 | 2–8 |

The mouse can still be slower for a moment right when the headphones switch. You don't hear the missing audio packets, because the headphones are playing the phone.

## Install

You need PipeWire 1.6, WirePlumber running as a systemd user service, and BlueZ and a kernel that report when a packet was delivered. To check the last one:

```
busctl get-property org.bluez /org/bluez/hci0 org.bluez.Media1 SupportedFeatures
```

The output should contain `tx-timestamping`. Without it the patch does nothing.

You also need a C compiler, `ninja`, `pkg-config`, `patch`, `curl` and the development files of PipeWire, BlueZ, D-Bus, GLib, SBC, libusb and udev. Then:

```
git clone https://github.com/egeisik35/pipewire-bluetooth-backoff
cd pipewire-bluetooth-backoff
./install.sh
systemctl --user restart wireplumber
```

This builds the plugin for your PipeWire version and installs it in `~/.local/lib/bluez5-backoff`. No root is needed and system files are not changed. If the headphones come back in hands-free mode after the restart, reconnect them.

After a PipeWire update the normal plugin is used again and a notification tells you to rerun `./install.sh`.

To uninstall:

```
./install.sh remove
systemctl --user restart wireplumber
```

To see when it is active, turn on its log messages and look for `link congested, backing off` and `link recovered`:

```
systemctl --user set-environment WIREPLUMBER_DEBUG=N,spa.bluez5.sink.media:I
systemctl --user restart wireplumber
journalctl --user -fu wireplumber
```

## Limits

- Used on one setup so far: MediaTek MT7922, soundcore Liberty 5 Pro (AAC), Logitech M650 L, PipeWire 1.6.12, Linux 7.4. Reports from other hardware are welcome.
- The 1.6 patch applies to 1.5.81 through 1.6.12. The other patch is for the development version (1.7.0).
- It only affects normal music playback (A2DP). Lag while the headset microphone is in use is a different problem, and so is audio that stutters when a mouse connects.
- On a very weak connection it can drop a little more audio than stock PipeWire.

## License

MIT, same as PipeWire. Anyone is welcome to take this upstream.
