# Changelog

## 0.4.0 (2026-12-22)

- Screen captures: Shift+F12 saves the NeXT's screen (not the menu) as a PNG
  in the card's `screencaptures` folder. So does the web UI, which has a page
  to see, download and delete them
- Profiles: more than one NeXT on the card, each with its own machine, ROM,
  memory and disks, in the menu and on a page of the web UI. Switching
  restarts the NeXT, not the Pi
- The web UI shows the disks in the NeXT's drives, ejects them, and puts disk
  images from the Files page in them
- A CD-ROM, optical disk or floppy put in or taken out in the menu gets to the
  running NeXT: only the setting changed, and the NeXT didn't see it until it
  restarted
- A hard disk ejected in the menu stays out: it was back when the NeXT
  restarted
- One disk image can't be put in two drives
- The menu lists disk images ending in `.sd` and `.dd`, and covers the
  screen's last lines
- The NeXT's disks are written and read in bigger pieces: a write was 512
  bytes at a time, 2 to 3 ms each on an SD card, and the NeXT waited for
  every one, so saving a megabyte stopped it for seconds. Writes that
  follow one another go to the card together, a tenth of a second later at
  most; switching the Pi off without shutting down can lose that much
- The log shows how long the NeXT waited for its disks every 10 seconds,
  any single wait of a quarter of a second or more, and the average speed

From BMMacintosh 0.4.0, BMDOS and BMAtariST:

- Pi 4 and 5: three picture buffers and display lists instead of two, so
  the NeXT doesn't wait for the display to be done with a buffer before it
  can draw the next frame (two on the Pi 5 where three don't fit in the
  firmware's framebuffer)
- The CRT effect's scanlines on displays of more than 1080 lines, such as
  1920x1200: the NeXT's 832 lines were drawn at 600, and the scanlines
  vanished. They are drawn at 1080 now
- The picture keeps its shape on a display narrower than it, such as a 5:4
  monitor (1280x1024): with smooth scaling or the CRT effect, and on the
  Pi 3 and older, it was squashed to the display's width
- Changing a Wi-Fi setting in the menu keeps a Wi-Fi key of 64 hex digits
  (it was cut to 63 and put in quotes, which broke Wi-Fi) and a password
  with a " in it
- Requests to the firmware from two cores can't mix up their answers, such
  as the Pi 5's fan reading a wrong temperature
- Files the NeXT sees over NFS have their dates: it saw 1970 for all of
  them, and setting a date did nothing
- USB sticks can be exFAT, as those over 32 GB are sold. The SD card is
  still FAT32
- USB receivers whose mouse was found but didn't move, for having a
  vendor-specific part before it (from BMAmiga; unconfirmed on such a
  receiver)

From Previous's development branch (r1859, r1869, r1877 and r1880, with
WinUAE's CPU fixes up to the end of November 2026):

- Memory faults: variables the compiler could lose when an instruction is
  interrupted by one are kept
- 68030: instructions restarted after a fault put back the right stack
  pointer, and a fault whose access the system completed itself isn't
  repeated forever
- 68040: a bus error reports the address the program used, not the one the
  MMU made of it, and writes use the page's own cache setting
- DMA to an address with no memory still ends with a bus error, which the
  change above would have given to the program instead (BMNeXT's own fix)
- Floating point: subtracting a negative infinity from an infinity gives
  the right sign

## 0.3.0 (2026-11-19)

From BMA800XL 1.4.3 to 1.4.6 (by way of BMMacintosh 0.3.0):

- USB sticks: up to three, FAT32 or FAT16, as `USB:`, `USB2:` and `USB3:`.
  The menu's file browser has a **[ Drives ]** page for them, and the web
  UI shows them. Disk images and ROMs can be used from them (Previous's
  paths that name their own volume are kept as they are: `src/port/fswrap.c`)
- The Pi 5's fan (the Active Cooler or a case fan) is driven from the
  chip's temperature, with Raspberry Pi OS's steps; the power button's
  code moved to `src/pi45/board.cpp` with it
- Web UI: uploads about five times faster, no more "upload truncated"
  (Circle's TCP receive window, `src/patches/`), idle connections kept
  open until a request arrives (Safari reuses them), and the file list
  sorted by name, size or date

From BMAmiga 0.6.2:

- Circle's tasks (the network, Wi-Fi, the web UI, and the NeXT's own
  connections through them) get at least 1 ms each frame instead of one
  turn, so a busy NeXT no longer starves them (`task_time_us`). On a
  Pi 5 it costs the NeXT about 8% of its top speed under full load (a
  Turbo NeXTcube ran at 126% instead of 137%), and nothing while idle;
  `task_time_us=0` gives the old behaviour

Fixed:

- Building on a Pi 5 (or CM5) running Linux failed in the scaler tests:
  ThreadSanitizer doesn't run on a kernel with 47-bit addresses. The frame
  sharing test now runs without it there (GitHub issue #1, reported by
  mibosshard)
- A disk started from the web UI (or a USB stick's) is now found again
  after a reboot: Previous put the current folder in front of a path that
  names its volume (`SD:/disks/x.img` became `SD:/SD:/disks/x.img`)
- Documents: the status (tested on the Pi 5), disk images up to 4 GB, and
  leftover comments from the projects BMNeXT came from

Already in BMNeXT, so not taken: the Pi 5 at 2.4 GHz, and the HDMI sound
clock for a display mode the firmware set. Not taken: BMA800XL's Updater,
its USB paddles and Trak-ball, and the R: modem.

## 0.2.0 (2026-11-07)

- The NeXTdimension board on the Raspberry Pi 5: a NeXTcube with NeXT's
  32-bit colour board in slot 2, with Previous's Intel i860 emulator (by
  Jason Eckhardt) running the board's ROM and NeXTSTEP's NeXTdimension
  software. Machine, NeXTdimension Board puts it in; its ROM
  (ND_step1_v43.BIN or dimension_eeprom.bin) is found in the roms folder.
- Video, Screen: the NeXT's screen or the board's; Auto (the default)
  shows the board's once NeXTSTEP draws on it
- The i860 runs on a core of its own (the Pi 5's core 3, the helper
  core), as Previous runs it on a thread of its own
- The board's screen in its full 24-bit colour, on a 32-bit frame buffer
  beside the RGB565 one (16 bits a pixel with the CRT shader)
- The i860's wait loops are skipped: while it only waits for the NeXT, it
  runs 16 cycles every 100 microseconds, so its core is mostly idle (the
  log's speed lines show the i860's MHz)
- Previous's NeXTbus (NextBus.cpp) replaces BMNeXT's nextbus.c
- Fixed: disk images over 2 GB (FAT32 allows up to 4 GB) couldn't be read
  past 2 GB: Circle's C library seeked with an int (newlib_seek64_patch.diff,
  from BMAmiga)
- Fixed: changing the machine a few times (the CPU, the memory, the
  board) ran out of memory and stopped BMNeXT. Circle's heap loses big
  blocks when they are freed, and Previous frees and allocates the NeXT's
  memory (up to 128 MB) and the board's (68 MB) each time; BMNeXT now keeps
  those blocks and gives them again (src/port/bigalloc.c)

## 0.1.0 (2026-10-28)

The first BMNeXT: BMAtariST 0.1.0 (itself from BMApple2, BMCoco, BMA800XL
and BMC64), with Hatari replaced by Previous (SVN trunk r1858, Previous
4.5), for the Raspberry Pi 4 and 5.

- Emulates the NeXT Computer (68030), NeXTcube, NeXTcube Turbo,
  NeXTstation, NeXTstation Turbo, NeXTstation Color and NeXTstation Turbo
  Color, with Previous's CPU, MMU, FPU, DSP and chips
- Previous on one thread (its single thread mode); no NeXTdimension, no
  network yet
- The user's own ROMs in the roms folder, found by size
- SCSI hard disk, CD-ROM and floppy images, optical disks and the floppy
  drive, from the menu
- The MegaPixel Display's 1120x832 in four greys or 4096 colours
- USB keyboards by key position (Windows is Command, F10 Power), USB mice
- Sound at 44.1 kHz, resampled to the output's rate
- A CPU that halts (the wrong ROM for the machine) stops and says so, and
  a NeXT that switches itself off waits for a key
- Blank hard disks (105 MB to 2.8 GB, the NeXT's own drive sizes) and
  floppies made from the menu
- Boot options in the menu (Machine, Boot): what the NeXT starts from and
  its power-on tests; a hard disk inserted in SCSI disk 0 is started from
- The mouse scaled with acceleration, as in Previous, with a Mouse Speed
  setting
- No NeXTdimension yet (planned); the NeXTstation Color and Turbo Color
  give colour
- Keys reach the NeXT one at a time: its keyboard holds one event, so keys
  pressed and let go close together (fast typing) were lost, or stayed down
- The web UI and the live simulator's page in a NeXT style, NeXTSTEP's
  greys, with "NeXT" spelt as it is
- The NeXT's network (Machine, Ethernet Connected): Previous's SLiRP and
  its NetInfo, NFS and other servers, on one thread, over BMNeXT's own
  sockets (127.0.0.1 in memory, the rest through the Pi's network);
  NeXTSTEP gets 10.0.2.15 and starts with it. Tested in the PC simulator
- The PC simulator's tests boot each kind of NeXT to its ROM monitor, with
  the user's ROMs (BMNEXT_ROMS)

- First tests on a Raspberry Pi 5: OPENSTEP 4.2 starts to its login
  window on a NeXTstation Turbo Color, at the real machine's speed or
  more (Variable Speed), with the web UI and the network working. Fixed
  on the way:
  - A black screen at start: Previous asks for its memory 64K aligned,
    which Circle's memalign() can't do (it asserts, and the panic stops
    every core before anything is shown); plain malloc() on the Pi now. A
    panic on any core now writes the log to the card before it stops
  - "Error saving config file", and settings lost: Previous saves
    previous.cfg through tmpfile(), which on the Pi wanted a /tmp the card
    hasn't (and deletes the file while it is open, which FatFs doesn't
    stand); its temporary files are in memory now
  - Very slow (5 to 10 minutes to start OPENSTEP): the whole 1120x832
    picture was converted and written out sixty times a second, most of
    the emulator's time; now only the lines that changed, and nothing when
    the picture is the same (the Pi 4 and 5's display driver)
  - The Pi 5 is asked for its full clock (2.4 GHz), as the Pi 4 is
  - FatFs's fast seek for big files (disk images): seeking back in a file
    no longer reads its cluster chain from the start (patches to Circle
    and circle-newlib, see src/patches/README.md)
  - The log notes every 10 s how fast the NeXT runs, the CPU's clock and
    temperature, and where the emulator's time went
  - Sound too fast and high, then (once paced) too slow and low: Previous
    sends the NeXT's sound faster than it plays and waits while the output
    says it has enough, which BMNeXT never said; and the Pi 5's HDMI takes
    32 ms at a time, too much for the 60 ms buffer, which the conversion
    took for running dry and stretched. Now the output says, the buffer is
    120 ms, and 44.1 kHz becomes 48 kHz at exactly their ratio
  - HDMI sound's clock regeneration (CTS) set for the mode the firmware
    chose, which the Pi 5's sound worked out from the wrong clock
  - Sound, Test Tone and Test Tone (NeXT's Way) in the menu: 440 Hz
    straight to the output, or made at 44.1 kHz the NeXT's way
  - The A key on the Turbos' Apple (ADB) keyboard: Apple's key code for A
    is 0, which the key table took for no key
  - Keys to the Apple keyboard at most every 15 ms: a burst of them
    overran its 16 events, losing keys, or a key's release (the key then
    repeated)
  - No default route for the NeXT, so no connections out: SLiRP's routing
    broadcasts give the address family as the C library's AF_INET, which
    is 1 in Circle's, not BSD's 2, so the NeXT's routed ignored them; they
    get 2 on their way to the NeXT now
- The NeXT needs `/etc/resolv.conf` (`nameserver 10.0.2.3`) for names;
  ping to the Internet doesn't work (SLiRP's, as in Previous)
- Disk images are at most 2 GB on the Pi (circle-newlib's lseek())

Tested in the PC simulator, where NeXTSTEP 3.3 starts to its login window,
and on a Raspberry Pi 5; not yet on a Pi 4.

## Earlier: BMAtariST

BMNeXT's history before this is BMAtariST's (and before it BMApple2's,
BMCoco's and BMA800XL's); see the git log.
