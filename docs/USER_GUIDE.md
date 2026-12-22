# BMNeXT User Guide

BMNeXT turns a Raspberry Pi 4 or 5 into a NeXT: the NeXT Computer (the
68030 Cube), the NeXTcube, NeXTstation and their Turbo and Color models.
It runs the Previous emulator on the bare hardware, so it starts in a couple
of seconds and can be switched off at any time.

On a Raspberry Pi 5, NeXTSTEP 3.3 and OPENSTEP 4.2 run at the real
machines' speed or more. The Pi 4 kernel hasn't been tried on a Pi 4 yet.

## The SD card

| File or folder   | What it is                                                  |
|------------------|-------------------------------------------------------------|
| `kernel8-rpi4.img`, `kernel_2712.img` | BMNeXT for the Pi 4 and Pi 400, and the Pi 5, 500 and 500+ |
| `bootcode.bin`, `start.elf`, `fixup.dat`, `start4.elf`, `fixup4.dat`, `armstub8-rpi4.bin`, `*.dtb`, `overlays/` | Raspberry Pi firmware |
| `config.txt`     | Raspberry Pi firmware settings: the display mode            |
| `cmdline.txt`    | BMNeXT's options (see Options)                              |
| `bmnext.cfg`     | Settings changed in BMNeXT's menu (written by BMNeXT)       |
| `previous.cfg`   | Previous's settings: the machine, ROMs, memory, the disks (written by Previous when the menu changes them) |
| `roms/`          | The NeXT's ROMs: your own (see ROMs)                        |
| `disks/`         | For your disk images (any folder works)                     |
| `screencaptures/` | Screen captures (see Screen captures)                      |
| `profiles/`      | Profiles other than Main (see Profiles)                     |
| `firmware/`      | Wi-Fi firmware                                              |

The NeXT writes straight to its disk images on the card, and BMNeXT pushes
everything out to the card every second, so the Pi can be switched off at
any time; but as with a real NeXT, shutting NeXTSTEP down first (its Power
Off) keeps its disk tidy.

## ROMs

A NeXT starts from its ROM. NeXT's ROMs are copyrighted and not included:
copy images of yours into the card's `roms` folder (see
[ROMS.txt](ROMS.txt)). BMNeXT finds them by size: 64K for the NeXT Computer
(ROM 0.8 to 1.2), 128K for the 68040 machines (ROM 2.x) and the Turbos
(ROM 3.x, told by a name with "3." in it, as `Rev_3.3_v74.BIN`). Another can
be chosen in the menu: *Machine*, *ROM*. The NeXTdimension board's ROM (see
below) is found by its name: `ND_step1_v43.BIN` or `dimension_eeprom.bin`.

A new card's NeXT starts in its ROM monitor, the `NeXT>` prompt (`help`
there lists its commands), until a hard disk is put in SCSI disk 0 (see
Disks); then it starts from that disk.

## Disks

*Disks* in the menu has the NeXT's drives:

- **SCSI Disk 0 to 6**: each a hard disk, a CD-ROM or a floppy drive, with
  a disk image. NeXTSTEP and OPENSTEP are installed on a hard disk image
  (a raw image of the whole disk), of at most 4 GB on the Pi (the most a
  file on a FAT32 card or stick can be). Inserting a hard disk in SCSI
  disk 0 also makes the NeXT start from it (*Machine*, *Boot*, *Start From*
  chooses otherwise).
- **Optical Drive 0, 1**: the NeXT Computer's magneto-optical drives, with
  optical disk images.
- **Floppy Drive**: the 2.88 MB floppy drive of the 68040 machines.

Changing a hard disk restarts the NeXT, and so does making a SCSI disk
something else or connecting a drive. A CD-ROM, an optical disk or a floppy
in a drive that is there already is changed while the NeXT runs; eject it in
NeXTSTEP first, as on a real NeXT. An image can be in one drive only.

**USB sticks.** Disk images can be on a USB stick (FAT32, exFAT or FAT16),
up to three at once. While a stick is plugged in, the menu's file browser has a
**[ Drives ]** entry, and `..` above a drive's top folder goes to it: a
page with the SD card and each stick (*USB stick 1 (USB:)*, *2 (USB2:)*,
*3 (USB3:)*). A disk on a stick is used from it, as from the card, so
leave the stick in while the NeXT uses the disk: pulling it out is like
pulling a disk out of a running NeXT. The web UI shows the sticks too.

**Blank disks**: *Create a Blank Hard Disk...* (in a SCSI disk's menu) and
*Create a Blank Disk...* (the floppy drive's) make an empty disk image in
the card's `disks` folder and insert it, for installing NeXTSTEP on (from
a CD-ROM image in another SCSI disk) or for more space. The sizes are those
of the NeXT's own drives, which Previous recognises: 105 MB to 2.8 GB hard
disks (the two "early NeXTSTEP" ones for NeXTSTEP before 2.0), and 720 KB,
1.44 MB and 2.88 MB floppies. NeXTSTEP's BuildDisk (or Disk.app) then
labels and formats it. A big one takes a while to write to the SD card;
the menu shows how far it is.

## The menu

**F12** (or a gamepad's Home, or Select and Start together) opens the menu,
and the NeXT stops while it's open. The arrow keys (or the D-pad) move,
**Enter** (or A) chooses, **Esc** (or B) goes back, and F12 again closes it.

| Item          | What it has |
|---------------|-------------|
| Disks         | SCSI disks, optical drives and the floppy drive; blank disks |
| Restart       | Switching the NeXT off and on |
| Machine       | The machine, its ROM, memory, what it starts from (Boot), variable speed, swapping Command and Alt, mouse speed |
| Video         | Screen size, CRT effect, smooth scaling, disk activity |
| Sound         | Volume, HDMI or the headphone jack |
| Network       | The Pi's Ethernet or Wi-Fi, the web UI |
| Profiles      | More than one NeXT, each with its own settings (see Profiles) |
| About         | Versions, the machine, the display, how fast the emulation runs |

The menu's last line shows how fast the emulation runs, as a percentage of
the real machine's speed. Under 100% the Pi can't keep up with the machine.

The NeXT's settings (machine, ROM, disks) are Previous's, kept in
`previous.cfg`; a change that needs it restarts the NeXT, as in Previous's
own settings dialog. BMNeXT's own (video, sound, network) are kept in
`bmnext.cfg`.

## Profiles

A profile is a NeXT with its own machine, ROM, memory, boot options and
disks: one for NeXTSTEP 3.3 on a NeXTcube and one for OPENSTEP 4.2 on a
Turbo Color, say. Without any there is one, **Main**.

*Profiles* in the menu has:

- *Switch to*: restarts the NeXT as another profile. Shut NeXTSTEP down
  first. BMNeXT starts the same one at the next power-on.
- *New Profile from the Settings Now...*: asks for a name, and makes a
  profile with the settings as they are. The NeXT goes on running, as the
  new profile: what is changed from then on is changed in it only.
- *Rename This Profile...* and *Delete a Profile*: not Main, and not the one
  running for Delete. Disk images are never deleted.

Two profiles can use the same disk image: it is one disk, not a copy. The
video, sound and network settings are the same in all profiles.

Main's settings are `previous.cfg` in the card's root; another's are in a
folder of its own, `profiles/<name>/previous.cfg`, with its name in
`profile.txt`. `profiles/active.txt` has the one to start. If that can't be
read, BMNeXT starts Main and says so.

## Screen captures

**Shift+F12** saves the NeXT's screen as it is, 1120x832 in its own colours
and without the CRT effect or the menu, as a PNG in the card's
`screencaptures` folder: `000001-nextstation-turbo-color.png`, and so on.
With a NeXTdimension it is the screen being shown. The web UI takes them too,
and has a page to see, download and delete them.

## Keyboard and mouse

Keys go to the NeXT by where they are on the keyboard. The NeXT's keys a PC
keyboard doesn't have, as in Previous:

| PC key                   | NeXT key                  |
|--------------------------|---------------------------|
| Windows (Command on a Mac keyboard) | Command        |
| Alt                      | Alternate                 |
| Control                  | Control                   |
| F10 or Delete            | Power                     |
| F5 and F6, End and Home  | Sound volume down and up  |
| F1 and F2, Page Down and Page Up | Brightness down and up |

*Machine*, *Swap Command and Alt* swaps those two. Caps Lock holds Shift,
as on a NeXT keyboard (which has none). F12 is BMNeXT's menu, and Shift+F12
saves a screen capture; the Pi's own
power key (a Pi 400's Fn+F10) shuts the Pi down.

A USB mouse is the NeXT's mouse, with its left and right buttons. Its
movements are scaled, with some acceleration, as in Previous;
*Machine*, *Mouse Speed* makes it slower or faster (`fLinScale` and
`fExpScale` in `previous.cfg`'s `[Mouse]` section are the exact
settings).

## Boot

*Machine*, *Boot* has Previous's boot options, which the NeXT keeps in its
NVRAM: what it starts from (the ROM monitor, a SCSI disk, the network, an
optical disk or the floppy), and its power-on tests (the memory test, the
power-on test with its sound and SCSI parts, verbose output, extended
diagnostics). A change restarts the NeXT. The ROM monitor has more: `p`
sets the boot settings, `b` starts from a device, as `b sd(1,0,0)` for SCSI
disk 1.

## Machines and speed

*Machine*, *Machine* chooses the NeXT, each with its own CPU, as Previous
sets them: the NeXT Computer's 68030 at 25 MHz, the 68040 at 25 MHz in the
NeXTcube and NeXTstation, at 33 MHz in the Turbos. The Color models show
4096 colours, the others four greys. *Memory* is 8 to 128 MB.

Previous normally keeps the NeXT's time by its CPU: a busy NeXT on a Pi
that can't keep up runs slow, clock and all. *Variable Speed* runs the
NeXT's clock in real time instead while programs run, as Previous's own
option does, so it keeps time whatever the Pi manages.

Not emulated: sound input and the laser printer.
For colour, choose the NeXTstation Color or NeXTstation Turbo Color: 4096
colours on the same display, which NeXTSTEP shows in colour as it is; or
a NeXTcube with a NeXTdimension board (below).

## The NeXTdimension board

On a Raspberry Pi 5, a NeXTcube (or NeXTcube Turbo) can have a
NeXTdimension: NeXT's 32-bit colour graphics board, with an Intel i860
processor of its own, in slot 2. It needs its own ROM in the `roms` folder
(see ROMs). In the menu: *Machine*, *NeXTdimension Board* puts it in (the
NeXT restarts).

The board has a screen of its own, which NeXTSTEP (tested with 3.3) uses
for its desktop. There is one display, so *Video*,
*Screen* chooses which is shown:

- *Auto* (the default): the NeXT's own screen while it starts (its ROM
  and NeXTSTEP's start-up messages), then the board's once NeXTSTEP draws
  there (the login window); the NeXT's again when it restarts
- *NeXT*: always the NeXT's own MegaPixel Display
- *NeXTdimension*: always the board's

Notes:

- The board's i860 has a Pi core of its own (core 3), and keeps up with
  the real board's 33 MHz. While the i860 only waits for work, BMNeXT
  runs it just enough to notice the work coming, so that core is mostly
  idle; the log's speed lines show how many MHz it really ran.
- The board's screen is shown in its full 24-bit colour, except with
  the CRT look (`crt_shader=1`), which draws in 16 bits a pixel (65536
  colours): smooth shades may show bands then.
- Not on the Pi 4: the i860 needs a Pi 5 core of its own, and a Pi 4's
  cores are too slow for it (the menu item is not there).

## Display

The NeXT's MegaPixel Display is 1120x832, scaled to fill the screen at its
own shape (square pixels): on a 1080p display (`config.txt`'s default)
pixel for pixel, with black bars around it; on a 720p one shrunk to fit.
The display runs at 60 Hz; the NeXT's own 68 Hz frames are shown as they
come.

## The NeXT's network

*Machine*, *Ethernet Connected* plugs the NeXT's Ethernet in (it is
unplugged on a new card, as in Previous). The NeXT is then on a small
network of its own inside BMNeXT, with a router (SLiRP, as in Previous)
that takes its connections out through the Pi's own network: turn that on
too (*Network*, below). NeXTSTEP gets its address (10.0.2.15) and its
router (10.0.2.2) by itself as it starts, and can reach what the Pi can:
ftp, telnet, web servers.

The network inside has Previous's own servers too, which NeXTSTEP asks for
its settings as it starts (NetInfo), and an NFS server sharing the SD card
with the NeXT (as `nfs`, at 10.0.2.254).

For names to resolve, create `/etc/resolv.conf` on the NeXT (as root)
with this line (10.0.2.3 is the DNS server inside BMNeXT, which passes
lookups on to your network's):

    nameserver 10.0.2.3

**Ping won't work** to anything outside: SLiRP can't send real pings
(Previous on a desktop is the same), so only its own addresses, 10.0.2.2
and 10.0.2.3, answer. Connections to servers (telnet, ftp, the web) work:
test the network with one of those.

Nothing comes in from outside: the NeXT can connect out, but other
computers can't connect to it.

Tested on a Raspberry Pi 5 with OPENSTEP 4.2.

## Networking and the web UI

BMNeXT can join your network over Ethernet or Wi-Fi and serve a web page
for managing the SD card from any browser on the same network, so files can
be copied to and from the Pi without taking the card out. It is the web UI
from BMC64.

Turn it on in the menu's *Network*. For Ethernet, set *Network* to Ethernet
and reboot. For Wi-Fi, choose *Scan for Wi-Fi Networks*: the first time,
it offers to switch Wi-Fi on and reboot; after that it lists the networks
it can hear, strongest first. Pick yours: it fills in *Wi-Fi Network*, and
if the network needs a password, *Wi-Fi Password* is next. Then reboot.
Set *Wi-Fi Country* to your two letter country code too; it decides which
channels are allowed. A hidden network can be typed in under *Wi-Fi
Network* instead. Or, in `cmdline.txt` (on the same single line as the
other options):

- Ethernet: `network=ethernet`
- Wi-Fi: `network=wifi`, and copy `wpa_supplicant.conf.example` to
  `wpa_supplicant.conf` in the root of the card with your network's name,
  password and country.

Wi-Fi needs the files in the `firmware` folder, which `build_sdcard.sh` puts
there.

Once the Pi has an address, it is shown at the bottom of the screen for a
few seconds (`WEB UI: HTTP://192.168.1.50/`) and written to the log.
Open that address in a browser.

The web UI has:

- **Dashboard**: the Pi's model, address, uptime, temperature, power and
  throttling warnings and free space on the card. Buttons to **Restart**
  the NeXT (as switching it off and on), **Reboot** BMNeXT, **Shut
  Down** (the Pi halts; switch it off, then on again to restart; a Pi 400
  switches itself off, and its power key starts it again), **Take Screen
  Capture**, and **Disable Web UI** until the next reboot. **Disks** has
  what is in the NeXT's drives, with a button to eject each.
- **Files**: browse the SD card and USB sticks (a button for each drive,
  while a stick is plugged in; reload the page after plugging one in);
  upload (or drag and drop) files into a
  folder, download, rename, delete, and create folders. Clicking a disk
  image (`.dsk`, `.img`, `.dd`, `.hd`, `.sd`, `.raw`) **starts it**: it becomes
  the NeXT's first SCSI hard disk and the NeXT starts from it. A disk image's
  *Actions* also put it in a drive: the floppy drive, a CD-ROM drive, an
  optical drive, or as another hard disk; it asks first if the NeXT has to
  restart for it. `cmdline.txt`, `config.txt`,
  `bmnext.cfg`, `previous.cfg` and `wpa_supplicant.conf` can be **edited**
  in the browser; changes take effect after a reboot, and the previous
  version is kept as `.bak`.
- **Screen Captures**: the list or a gallery of them; click one to see it.
- **Profiles**: what each sets up; switch, make, rename and delete them, and
  edit their settings (see Profiles).

Uploads can't overwrite `cmdline.txt`, `config.txt` or `wpa_supplicant.conf`
(edit them instead), or anything in `firmware`. Everything else, including
the kernels, can be replaced, so a new build of BMNeXT can be uploaded and
started with **Reboot**. A mistake in `cmdline.txt` or `config.txt` can stop
the Pi starting, and then needs the card in a computer (the `.bak` copy
makes that easy).

The web UI is open to anyone on your network. To protect it with a PIN, set
`webui_pin=1234` in `cmdline.txt`; the browser then asks for a user name
(anything) and the PIN. To network without the web UI, set `webui=0`.

The network also sets the Pi's clock, so files saved on the card get the
right date and time. Set `timezone` to your offset from UTC in minutes, for
example `timezone=600` for UTC+10. (Previous sets the NeXT's clock to the Pi's date and time when it starts.)

## Options

`cmdline.txt` is a single line of `name=value` options separated by spaces.
BMNeXT's menu saves the options it changes to `bmnext.cfg`, one
`name=value` per line, and those win over `cmdline.txt`. Either file can be
edited from the web UI. Everything about the emulated machine is in
Previous's settings, `previous.cfg`, which the menu changes.

| Option              | Values                       | Default  | What it does |
|---------------------|------------------------------|----------|--------------|
| `aspect`            | number                       | `1.0`    | Multiplies the width of the picture |
| `disk_activity`     | `0`, `1`                     | `1`      | Show which disk the NeXT is using at the bottom left (Video, Show Disk Activity) |
| `scale`             | 0.1 to 1.0                   | `1.0`    | Height of the picture as a fraction of the screen (Video, Screen Size; less for a TV that cuts off the edges) |
| `smooth`            | `0`, `1`                     | `0`      | Bilinear filtering instead of sharp pixels |
| `crt_shader`        | `0`, `1`                     | `0`      | CRT look (scanlines) from BMC64 |
| `crt_curvature`     | `0`, `1`                     | `0`      | With `crt_shader`, a curved screen |
| `crt_gpu`           | `0`, `1`                     | `1`      | Pi 4 and 5: the 3D GPU draws the smooth and CRT pictures; `0` has the ARM draw them (see [PI4.md](PI4.md)) |
| `resolution`        | `auto`, `1920x1080`, `1280x720` | `auto` | Pi 5 only, with `video_driver=kms`: the display's resolution; `auto` keeps the one the firmware chose (the Pi 5's firmware ignores `hdmi_mode`) |
| `video_driver`      | `kms`, `hvs`, `firmware`     | `kms`    | Pi 4 and 5: `kms` sets the display mode itself (60 Hz); `hvs` leaves the mode set in `config.txt`; `firmware` uses the firmware's framebuffer, if the others give trouble (see [PI4.md](PI4.md) and [PI5.md](PI5.md)) |
| `sound`             | `0`, `1`                     | `1`      | Sound on or off |
| `volume`            | 0 to 100                     | `100`    | Sound volume |
| `audio_out`         | `auto`, `hdmi`, `headphones` | `auto`   | Where the sound goes (`auto`: HDMI, or the headphone jack if the display takes no sound) |
| `audio_buffer_ms`   | 20 to 500                    | `120`    | Sound buffer; raise it if the sound breaks up |
| `enable_logging`    | `off`, `uart`, `file`        | `off`    | Where the log goes (see Logging) |
| `network`           | `off`, `ethernet`, `wifi`    | `off`    | Networking (see Networking and the web UI) |
| `webui`             | `0`, `1`                     | `1`      | Web UI when networking is on |
| `webui_pin`         | digits                       | none     | PIN for the web UI |
| `timezone`          | minutes east of UTC          | `0`      | Time zone for the network clock |
| `usbpowerdelay`     | milliseconds                 | Circle's | Circle: wait for USB devices to power up (by default 300 ms, 510 ms behind a hub) |
| `task_time_us`      | microseconds                 | `1000`   | The least time the network, Wi-Fi and the web UI get each frame; `0` is one turn a frame |

## Logging

BMNeXT logs what it is doing, which helps when something doesn't work:
the version, the display and sound set up, the ROMs found, devices coming
and going, network status, and Previous's own messages (the ROM loaded,
disks inserted, anything it didn't like). Every 10 seconds it notes how
fast the NeXT runs, the Pi's CPU clock and temperature, and what part of
the emulator's time went to the picture, the network, sound and waiting.
Below that come the average speed over the 10 seconds, the longest single
wait of each kind, and how long the NeXT waited for its disks: the reads
and writes, in how many pieces they went from and to the card, their
time, the longest one and how many took over 50 ms. A
wait of a quarter of a second or more gets a line of its own.
Choose where it goes with `enable_logging` in `cmdline.txt`:

- **Off** (the default, also when `enable_logging` isn't set): no log.
- **UART**: the serial port, GPIO14 TX and GPIO15 RX at 115200 baud
  (all boards, the Pi 5 too). Needs a USB serial adapter.
- **File**: the serial port, and `bmnext.log` in the root of the SD
  card. The file starts with what was logged since boot, is written to the
  card every few seconds (and is complete after a crash, a hang or
  switching off), and starts again at boot once it is over 1 MB. Download
  it from the web UI's file manager to send with a bug report. Writing it
  costs a little time on each frame, so switch it off once you have what
  you need.

## Troubleshooting

**"No ROM for the NeXT Computer" (or another machine)**: there is no ROM
for the machine in the card's `roms` folder (see ROMs). Copy yours there.

**"The NeXT's CPU halted"**: usually a ROM that isn't the machine's (a 2.x
or 3.x ROM on the 68030 NeXT Computer, or the other way round). Choose the
machine again in the menu (Machine, Machine), which sets its CPU, and
check Machine, ROM.

**The NeXT stops at the "NeXT>" prompt**: that is its ROM monitor, where a
NeXT with no disk to start from ends up. Insert a disk image with NeXTSTEP
(Disks, SCSI Disk 0), which restarts it from that disk; or type `b` and
Enter at the prompt to start from the boot device (Machine, Boot).

**"boot sd(0,0,0)" and nothing more**: the NeXT is waiting for a SCSI disk
that isn't there (a Turbo's ROM waits a long time for one to spin up).
Insert one, or set Machine, Boot, Start From to the ROM Monitor.

**The mouse pointer is too fast or too slow**: Machine, Mouse Speed.

**No picture**: uncomment `hdmi_safe=1` in `config.txt`. If that works, your
display doesn't accept 1080p at 60 Hz; try another `hdmi_mode`.

**No sound over HDMI**: try `hdmi_drive=2` in `config.txt`, or
`audio_out=hdmi` in `cmdline.txt`.

**Sound breaks up, or the menu's speed line is under 100%**: the Pi can't
keep up with that machine. The NeXT Computer (68030, 25 MHz) and the
68040 machines at 25 MHz take less than the Turbos (33 MHz). For the sound
alone, raise `audio_buffer_ms` in `cmdline.txt`, e.g. to 200.

**The TV cuts off the edges of the picture or the menu**: many TVs enlarge
the picture and crop its edges (overscan). Make *Video*, *Screen Size*
smaller (90% usually does), or turn overscan off on the TV ("Just Scan",
"Screen Fit" or "1:1").

**Keyboard or mouse not working**: unplug it and plug it in again; devices
can come and go while the emulator runs. Some keyboards need a longer
`usbpowerdelay` (add `usbpowerdelay=1000` to `cmdline.txt`).
