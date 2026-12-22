#!/bin/bash
#
# Runs the emulator port on the PC (see host_sim.c) through a set of
# scripted tests and checks the results.
#
#   BMNEXT_ROMS=folder tools/hostsim/run_tests.sh
#   tools/hostsim/run_tests.sh --bmnet-only    (the tests that need no ROMs)
#   tools/hostsim/run_tests.sh --part 1        (or 2: half of them, so that
#                                              both can run at the same time)
#
# The NeXT's ROMs are not part of BMNeXT: BMNEXT_ROMS is a folder with
# yours (searched with its subfolders for 64K and 128K .bin files, as
# Previous's Rev_1.0_v41.BIN, Rev_2.5_v66.BIN and Rev_3.3_v74.BIN). The
# tests boot each NeXT to its ROM monitor (there is no disk to start
# from). Output, including screenshots (.ppm), goes to tools/hostsim/out/.
#

set -u

HERE=$(cd "$(dirname "$0")" && pwd)
OUT=$HERE/out
SIM=$HERE/build/bmnext_sim

# The network's sockets (bmnet.c) first: they need no ROMs.
make -s -C "$HERE" build/bmnet_test || exit 1
if ! "$HERE/build/bmnet_test"; then
    echo "bmnet's tests failed." >&2
    exit 1
fi
# And DMA to addresses with no memory (dma.c).
make -s -C "$HERE" build/dma_test || exit 1
if ! "$HERE/build/dma_test"; then
    echo "The DMA tests failed." >&2
    exit 1
fi
# And the disk images' reads and writes in big pieces (diskcache.c).
make -s -C "$HERE" build/disk_test || exit 1
if ! "$HERE/build/disk_test"; then
    echo "The disk tests failed." >&2
    exit 1
fi
if [ "${1:-}" = "--bmnet-only" ]; then
    exit 0
fi

if [ -z "${BMNEXT_ROMS:-}" ] || [ ! -d "$BMNEXT_ROMS" ]; then
    echo "Set BMNEXT_ROMS to a folder with your NeXT ROMs." >&2
    exit 2
fi

# Part 2 is the screen captures, disks and profiles; part 1 the rest. Build
# first (make -C tools/hostsim) when running both at once.
PART=all
if [ "${1:-}" = "--part" ]; then
    PART=$2
    OUT=$OUT/part$PART
fi

make -s -C "$HERE" -j"$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)" || exit 1

rm -rf "$OUT"
mkdir -p "$OUT/roms"
find "$BMNEXT_ROMS" -iname '*.bin' \( -size 65536c -o -size 131072c \) -exec cp {} "$OUT/roms/" \;

FAILED=0
pass() { echo "PASS  $1"; }
fail() { echo "FAIL  $1: $2"; FAILED=$((FAILED + 1)); }

# run NAME CMDLINE SCRIPT [SYSTEM]: runs the simulator in out/NAME, a
# stand-in SD card with the ROMs in its roms folder; SYSTEM, if given, is
# previous.cfg's [System] section. At most two minutes.
run() {
    local name=$1 cmdline=$2 script=$3 system=${4:-}
    mkdir -p "$OUT/$name"
    ln -s "$OUT/roms" "$OUT/$name/roms" 2>/dev/null
    [ -n "$system" ] && printf "[System]\n$system" > "$OUT/$name/previous.cfg"
    (cd "$OUT/$name" && printf "$script" | BMNEXT_CMDLINE="root=. $cmdline" "$SIM" > log.txt 2>&1 &
     pid=$!; (sleep 120; kill $pid 2>/dev/null) & killer=$!; wait $pid; kill $killer 2>/dev/null)
}

# check_log NAME REGEX MESSAGE: the log must contain REGEX
check_log() {
    if grep -Eq "$2" "$OUT/$1/log.txt"; then
        pass "$1: $3"
    else
        fail "$1" "$3 (see out/$1/log.txt)"
    fi
}

# check_cfg NAME FILE REGEX MESSAGE: out/NAME/FILE must have a line REGEX
check_cfg() {
    if grep -Eq "$3" "$OUT/$1/$2" 2>/dev/null; then
        pass "$1: $4"
    else
        fail "$1" "$4 (not in out/$1/$2)"
    fi
}

# count NAME FILE R G B: how many pixels of that colour the screenshot has
count() {
    python3 - "$OUT/$1/$2.ppm" "$3" "$4" "$5" <<'EOF'
import sys
try:
    data = open(sys.argv[1], 'rb').read()
except OSError:
    print(0)
    sys.exit(0)
parts = data.split(b'\n', 3)
px = parts[3]
want = bytes(int(v) for v in sys.argv[2:5])
print(sum(1 for i in range(0, len(px), 3) if px[i:i + 3] == want))
EOF
}

# monitor NAME FILE: a ROM monitor's window (white, 0x000 in the NeXT's
# greys) fills much of the screen
monitor() {
    local n
    n=$(count "$1" "$2" 255 255 255)
    if [ "$n" -gt 300000 ]; then
        pass "$1: the ROM monitor's window ($2)"
    else
        fail "$1" "no ROM monitor in $2.ppm ($n white pixels)"
    fi
}

same() {
    if [ -f "$OUT/$1/$2.ppm" ] && [ -f "$OUT/$1/$3.ppm" ] && cmp -s "$OUT/$1/$2.ppm" "$OUT/$1/$3.ppm"; then
        pass "$1: $2 and $3 are the same"
    else
        fail "$1" "$2 and $3 differ"
    fi
}
differ() {
    if [ -f "$OUT/$1/$2.ppm" ] && [ -f "$OUT/$1/$3.ppm" ] && ! cmp -s "$OUT/$1/$2.ppm" "$OUT/$1/$3.ppm"; then
        pass "$1: $2 and $3 differ"
    else
        fail "$1" "$2 and $3 should differ"
    fi
}

# USB HID usages used below.
F12=0x45 DOWN=0x51 UP=0x52 ENTER=0x28 ESC=0x29 POWER=0x66 A=0x04
# KEY USAGE FRAME: press at FRAME, release two frames later
key() { printf '%d key %s 1\\n%d key %s 0\\n' "$2" "$1" $(($2 + 2)) "$1"; }

# capture FRAME: Shift+F12
capture() { printf '%d key 0xe1 1\\n' "$1"; key $F12 $(($1 + 2)); printf '%d key 0xe1 0\\n' $(($1 + 6)); }
# is_capture NAME CAPTURE SHOT...: the PNG in screencaptures/ is the picture of
# one of the screenshots (which have 5, 6 and 5 bits of each colour)
is_capture() {
    local name=$1 capture=$2 shot shots=()
    shift 2
    for shot in "$@"; do shots+=("$OUT/$name/$shot.ppm"); done
    set -- "$name" "$capture"
    if python3 - "$OUT/$1/screencaptures/$2.png" "${shots[@]}" <<'PY'
import struct, sys, zlib
def png(path):
    d = open(path, 'rb').read()
    assert d[:8] == b'\x89PNG\r\n\x1a\n'
    at, chunks = 8, {}
    while at < len(d):
        n, kind = struct.unpack('>I4s', d[at:at + 8])
        body = d[at + 8:at + 8 + n]
        assert struct.unpack('>I', d[at + 8 + n:at + 12 + n])[0] == zlib.crc32(kind + body)
        chunks[kind] = body
        at += 12 + n
    assert kind == b'IEND'
    w, h, bits, mode = struct.unpack('>IIBB', chunks[b'IHDR'][:10])
    raw, size = zlib.decompress(chunks[b'IDAT']), {2: 3, 3: 1}[mode]
    assert bits == 8 and len(raw) == h * (w * size + 1)
    out = b''
    for y in range(h):
        line = raw[y * (w * size + 1):(y + 1) * (w * size + 1)]
        assert line[0] == 0
        out += line[1:]
    if mode == 3:
        pal = chunks[b'PLTE']
        out = b''.join(pal[i * 3:i * 3 + 3] for i in out)
    return w, h, out
w, h, picture = png(sys.argv[1])
masks = (0xf8, 0xfc, 0xf8)
def is_shot(path):
    _, size, _, frame = open(path, 'rb').read().split(b'\n', 3)
    return size == b'%d %d' % (w, h) and len(frame) == len(picture) and all(
        (a ^ b) & masks[i % 3] == 0 for i, (a, b) in enumerate(zip(picture, frame)))
assert any(is_shot(path) for path in sys.argv[2:])
PY
    then
        pass "$1: $2.png is the NeXT's screen"
    else
        fail "$1" "$2.png isn't the NeXT's screen"
    fi
}

# job FRAME JOB: a web UI request (webjob.c), and its answer 40 frames later
job() { printf '%d job %s\\n%d job-result\\n' "$1" "$2" $(($1 + 40)); }
# no_log NAME REGEX MESSAGE: the log must not contain REGEX
no_log() {
    if grep -Eq "$2" "$OUT/$1/log.txt"; then
        fail "$1" "$3 (see out/$1/log.txt)"
    else
        pass "$1: $3"
    fi
}

# [System] settings as Previous's Configuration_SetSystemDefaults() makes
# them for each machine.
STATION='nMachineType = 2\nbTurbo = FALSE\nbColor = FALSE\nnCpuLevel = 4\nnCpuFreq = 25\nn_FPUType = 68040\nnSCSI = 1\nnRTC = 0\nbADB = FALSE\nbNBIC = FALSE\nbDSPMemoryExpansion = TRUE\n'
TURBOCOLOR='nMachineType = 2\nbTurbo = TRUE\nbColor = TRUE\nnCpuLevel = 4\nnCpuFreq = 33\nn_FPUType = 68040\nnSCSI = 1\nnRTC = 1\nbADB = TRUE\nbNBIC = FALSE\nbDSPMemoryExpansion = TRUE\n'

if [ "$PART" != 2 ]; then
echo "The NeXT Computer (68030) starts to its ROM monitor"
run boot "" '900 shot a.ppm\n1800 shot b.ppm\n1801 quit\n'
check_log boot "Loading ROM from .*roms/" "a ROM found in roms/"
check_log boot "CPU=68030, FPU=68882, MMU=68030" "a 68030 with its FPU and MMU"
check_cfg boot previous.cfg "^szRom030FileName = .*roms/" "a new card's previous.cfg names the ROM"
monitor boot b
same boot a b

echo "The NeXTstation (68040, ROM 2.x) and NeXTstation Turbo Color (ROM 3.x)"
run station "" '1800 shot a.ppm\n1801 quit\n' "$STATION"
check_log station "CPU=68040, FPU=68040, MMU=68040" "a 68040"
check_log station "Loading ROM from .*roms/.*2" "the 2.x ROM"
# previous.cfg was there (its [System]): saving it goes through a
# temporary file, which on the Pi is in memory (posix_extra.c).
check_cfg station previous.cfg "^\\[Dimension\\]" "settings saved over an existing previous.cfg"
check_cfg station previous.cfg "^szRom040FileName = .*roms/" "the ROM saved over an existing previous.cfg"
monitor station a
run turbocolor "" '1800 shot a.ppm\n1801 quit\n' "$TURBOCOLOR"
check_log turbocolor "Loading ROM from .*roms/.*3" "the 3.x ROM"
monitor turbocolor a

# A NeXTcube (68040) with a NeXTdimension board in slot 2, when its ROM
# is there (dimension_eeprom.bin or ND_step1_v43.BIN, 128K).
if ls "$OUT/roms" | grep -Eiq '^nd[_-]|dimension'; then
    echo "The NeXTdimension board"
    run dimension "" '1800 shot a.ppm\n1801 quit\n' \
        "${STATION/nMachineType = 2/nMachineType = 1}[Dimension]\nbEnabled0 = TRUE\n"
    check_log dimension "NeXTdimension board at slot 2" "the board is in slot 2"
    check_log dimension "\\[ND\\] Read ROM from .*roms/" "its ROM, found in roms/"
    check_log dimension "\\[i860\\] \\*+ RESTARTED" "the NeXT starts its i860"
    # Screen Auto: the NeXT's, as the board's ROM leaves its own plain.
    monitor dimension a
    # The i860 on a helper core of its own, as on the Pi 5 (a thread here).
    BMNEXT_SIM_HELPER=1 run dimension_helper "" '1800 shot a.ppm\n1801 quit\n' \
        "${STATION/nMachineType = 2/nMachineType = 1}[Dimension]\nbEnabled0 = TRUE\n"
    check_log dimension_helper "i860 at slot 2 on the helper core" "the i860 on the helper core"
    check_log dimension_helper "\\[i860\\] \\*+ RESTARTED" "the NeXT starts it there"
    monitor dimension_helper a
    # Machine > NeXTdimension Board off and on again: the i860's thread ends
    # and a new one starts on the helper.
    BMNEXT_SIM_HELPER=1 run dimension_helper "" "$(key $F12 600)$(key $DOWN 610)$(key $DOWN 615)$(key $ENTER 620)$(key $DOWN 630)$(key $DOWN 635)$(key $DOWN 640)$(key $DOWN 645)$(key $ENTER 655)$(key $ENTER 900)$(key $F12 1000)2400 quit\n"
    n=$(grep -c "i860 at slot 2 on the helper core" "$OUT/dimension_helper/log.txt")
    if [ "$n" -eq 2 ]; then
        pass "dimension_helper: the board off and on again, a new i860 thread"
    else
        fail "dimension_helper" "the i860 started $n time(s) on the helper, not 2"
    fi
    # Screen NeXTdimension: the board's, with no ROM monitor on it.
    run dimension_screen "nd_screen=dimension" '1800 shot a.ppm\n1801 quit\n' \
        "${STATION/nMachineType = 2/nMachineType = 1}[Dimension]\nbEnabled0 = TRUE\n"
    n=$(count dimension_screen a 255 255 255)
    if [ "$n" -lt 1000 ]; then
        pass "dimension_screen: the board's screen when chosen"
    else
        fail "dimension_screen" "the NeXT's screen in a.ppm ($n white pixels)"
    fi
    # In 24-bit colour, on the 32-bit frame buffer.
    check_log dimension_screen "showing the 32-bit frame buffer" "the board's screen in 32 bits"
    # On a display without one, in RGB565.
    BMNEXT_SIM_NO32=1 run dimension_16 "nd_screen=dimension" '1800 shot a.ppm\n1801 quit\n' \
        "${STATION/nMachineType = 2/nMachineType = 1}[Dimension]\nbEnabled0 = TRUE\n"
    n=$(count dimension_16 a 255 255 255)
    if [ "$n" -lt 1000 ] && ! grep -q "32-bit frame buffer" "$OUT/dimension_16/log.txt"; then
        pass "dimension_16: the board's screen in RGB565 without a 32-bit frame buffer"
    else
        fail "dimension_16" "not the board's screen in RGB565 ($n white pixels)"
    fi
else
    echo "(no NeXTdimension ROM: its test skipped)"
fi

echo "Typing at the ROM monitor"
run typing "" "1200 shot before.ppm\n1210 type help\n$(key $ENTER 1260)1500 shot after.ppm\n1501 quit\n"
differ typing before after
# The same keys, each pressed and let go in the same frame as the others
# (fast typing, a key let go as the next is pressed): the NeXT's keyboard
# holds one event at a time, so they must reach it one by one.
FAST=""
for u in 0x0b 0x08 0x0f 0x13 $ENTER; do FAST="${FAST}1210 key $u 1\n1210 key $u 0\n"; done
run fasttype "" "${FAST}1500 shot after.ppm\n1501 quit\n"
cp "$OUT/typing/after.ppm" "$OUT/fasttype/typed.ppm"
same fasttype typed after
# The Turbos' keyboard is Apple's (ADB): A is its key code 0, which the
# key table also had for "no key", so A did nothing.
run adbkeys "" "1800 shot before.ppm\n$(key $A 1810)1900 shot after.ppm\n1901 quit\n" "$TURBOCOLOR"
differ adbkeys before after

echo "The menu"
run menu "" "1200 shot before.ppm\n$(key $F12 1210)1230 shot menu.ppm\n$(key $ESC 1240)1260 shot after.ppm\n1261 quit\n"
differ menu before menu
same menu before after
run padmenu "" '1200 pad 0 0\n1210 pad 0 0x0100\n1214 pad 0 0\n1230 shot menu.ppm\n1231 quit\n'
cp "$OUT/menu/menu.ppm" "$OUT/padmenu/f12menu.ppm"
same padmenu f12menu menu

echo "The menu's settings"
# Menu, Machine (two down), Mouse Speed (eight down), the last: Fastest.
run mouse "" "$(key $F12 600)$(key $DOWN 610)$(key $DOWN 615)$(key $ENTER 620)$(key $DOWN 650)$(key $DOWN 655)$(key $DOWN 660)$(key $DOWN 665)$(key $DOWN 670)$(key $DOWN 675)$(key $DOWN 680)$(key $DOWN 685)$(key $ENTER 690)$(key $DOWN 720)$(key $DOWN 725)$(key $DOWN 730)$(key $DOWN 735)$(key $ENTER 740)$(key $F12 760)800 quit\n"
check_cfg mouse previous.cfg "^fLinScale = 2" "Machine > Mouse Speed saved in previous.cfg"
# Menu, Machine, Boot (three down), Start From, SCSI Disk (one down).
run boot_menu "" "$(key $F12 600)$(key $DOWN 610)$(key $DOWN 615)$(key $ENTER 620)$(key $DOWN 630)$(key $DOWN 635)$(key $DOWN 640)$(key $ENTER 650)$(key $ENTER 680)$(key $DOWN 710)$(key $ENTER 720)$(key $F12 760)800 quit\n"
check_cfg boot_menu previous.cfg "^nBootDevice = 1" "Machine > Boot > Start From saved in previous.cfg"
check_log boot_menu "boot options reset" "the NeXT restarts for it"
# Menu, Machine, Ethernet Connected (five down): the NeXT's network on.
run ethernet "" "$(key $F12 600)$(key $DOWN 610)$(key $DOWN 615)$(key $ENTER 620)$(key $DOWN 630)$(key $DOWN 635)$(key $DOWN 640)$(key $DOWN 645)$(key $DOWN 650)$(key $ENTER 655)$(key $F12 700)1200 quit\n"
check_cfg ethernet previous.cfg "^bEthernetConnected = TRUE" "Machine > Ethernet Connected saved in previous.cfg"
# Menu, Disks, SCSI Disk 0, Create a Blank Hard Disk (two down), 105 MB.
run blank "" "$(key $F12 600)$(key $ENTER 610)$(key $ENTER 620)$(key $DOWN 650)$(key $DOWN 655)$(key $ENTER 660)$(key $ENTER 690)$(key $F12 910)1200 quit\n"
if [ "$(wc -c < "$OUT/blank/disks/blank105.sd" 2>/dev/null)" -eq 110100480 ] 2>/dev/null &&
   cmp -s -n 110100480 "$OUT/blank/disks/blank105.sd" /dev/zero; then
    pass "blank: a 105 MB blank disk, all zeros, in disks/"
else
    fail "blank" "no 105 MB blank disk in out/blank/disks/"
fi
check_cfg blank previous.cfg "^szImageName0 = .*disks/blank105\.sd" "it is SCSI disk 0"
check_log blank "SCSI disk 0: Insert .*blank105\.sd" "the NeXT has it"
# A disk to start from, with nothing on it: the ROM reads it at least once.
mkdir -p "$OUT/disktime"
dd if=/dev/zero of="$OUT/disktime/zero.sd" bs=1024 count=10240 2>/dev/null
run disktime "" '1900 quit\n' 'nMachineType = 0\n[Boot]\nnBootDevice = 1\n[HardDisk]\nnDeviceType0 = 1\nszImageName0 = zero.sd\n'
check_log disktime "BMNeXT: disk: [1-9][0-9]* reads [0-9]+ KB in [1-9]" "the log has the time the disk's reads took"
check_log disktime "BMNeXT: average speed (9[0-9]|10[0-9])% over 1[0-9] s" "and the average speed"
# A disk on a USB stick (BMNEXT_USB: the folder usb/): Menu, Disks, SCSI
# Disk 0, Insert a Disk Image (one down); the browser opens in disks/; up
# to "[ Drives ]", the second drive (the stick) and its first file.
mkdir -p "$OUT/usbdisk/disks" "$OUT/usbdisk/usb"
dd if=/dev/zero of="$OUT/usbdisk/disks/card.img" bs=1024 count=1024 2>/dev/null
dd if=/dev/zero of="$OUT/usbdisk/usb/stick.img" bs=1024 count=1024 2>/dev/null
BMNEXT_USB=1 run usbdisk "" "$(key $F12 600)$(key $ENTER 610)$(key $ENTER 620)$(key $DOWN 640)$(key $ENTER 650)$(key $UP 680)$(key $ENTER 690)$(key $DOWN 710)$(key $ENTER 720)$(key $ENTER 740)$(key $F12 900)1200 quit\n"
check_cfg usbdisk previous.cfg "^szImageName0 = .*usb/stick\.img" "a disk image on a USB stick, from the drives page"
check_log usbdisk "SCSI disk 0: Insert .*usb/stick\.img" "the NeXT has it"

echo "The network (SLiRP)"
# Started from the network: the ROM asks for its address (BOOTP), which
# SLiRP answers, and loads its boot file over TFTP.
run netboot "" '3000 shot a.ppm\n3001 quit\n' 'nMachineType = 0\n[Boot]\nnBootDevice = 2\n[Ethernet]\nbEthernetConnected = TRUE\n'
check_log netboot "Starting SLIRP" "SLiRP starts"
check_log netboot "network: first packet from the NeXT" "the NeXT's packets reach SLiRP"
check_log netboot "network: first packet to the NeXT" "SLiRP's answers reach the NeXT"

echo "A CPU that halts stops, and waits"
run halt "" '600 quit\n' 'nMachineType = 2\nnCpuLevel = 3\n'
check_log halt "CPU halted" "the CPU halted"
if [ "$(grep -c "CPU halted" "$OUT/halt/log.txt")" -le 2 ]; then
    pass "halt: it halted once, and waited"
else
    fail "halt" "it halted again and again (see out/halt/log.txt)"
fi

echo "Sound at the NeXT's pitch over the Pi 5's HDMI (48 kHz, 32 ms at a time)"
# Sound, Test Tone (NeXT's Way): two seconds at 44.1 kHz, made the NeXT's
# way, must be two seconds at 48 kHz, 96000 frames, neither stretched
# (lower) nor squeezed (higher). With a buffer too small for the HDMI's
# transfers it came out stretched.
TONE_SCRIPT="$(key $F12 300)$(key $DOWN 320)$(key $DOWN 330)$(key $DOWN 340)$(key $DOWN 350)$(key $ENTER 360)$(key $DOWN 380)$(key $DOWN 390)$(key $DOWN 400)420 audio\n$(key $ENTER 430)800 audio\n801 quit\n"
mkdir -p "$OUT/tone"
ln -s "$OUT/roms" "$OUT/tone/roms" 2>/dev/null
(cd "$OUT/tone" && printf "$TONE_SCRIPT" | BMNEXT_SIM_RATE=48000 BMNEXT_SIM_CHUNK=1536 \
    BMNEXT_CMDLINE="root=." "$SIM" > log.txt 2>&1)
tone=$(grep "audio written" "$OUT/tone/log.txt" | sed 's/.*sound \([0-9]*\) frames.*/\1/' |
       awk 'NR == 1 { a = $1 } NR == 2 { print $1 - a }')
check_log tone "test tone, 440 Hz at 44100 Hz .the NeXT's way." "the tone played the NeXT's way"
if [ -n "$tone" ] && [ "$tone" -ge 95000 ] && [ "$tone" -le 97000 ]; then
    pass "tone: 2 s of it is 2 s at 48 kHz ($tone frames)"
else
    fail "tone" "2 s of sound came out as ${tone:-no} frames at 48 kHz, not 96000"
fi

echo "No ROM"
mkdir -p "$OUT/norom"
(cd "$OUT/norom" && printf '120 quit\n' | BMNEXT_CMDLINE="root=." "$SIM" > log.txt 2>&1)
check_log norom "No ROM for the NeXT Computer" "says there is no ROM"

echo "Web UI requests"
run reboot "" '1200 webui reboot\n1260 quit\n'
check_log reboot "reboot requested" "reboots"
run coldstart "" '1200 webui coldstart\n1260 quit\n'
check_log coldstart "Web UI: restart" "restarts the NeXT"

fi

if [ "$PART" != 1 ]; then
echo "Screen captures (Shift+F12, and the web UI's)"
mkdir -p "$OUT/capture/screencaptures"
echo other > "$OUT/capture/screencaptures/000007-other.png"
run capture "" "1200 shot before.ppm\n$(capture 1210)1230 shot saved.ppm\n1450 shot after.ppm\n1460 webui capture\n1460 capture-result\n1460 webui capture\n1465 capture-result\n$(key $F12 1480)1500 shot menu.ppm\n1501 webui capture\n1506 capture-result\n$(key $ESC 1520)1700 shot end.ppm\n1701 quit\n"
check_log capture "Screen capture saved: .*screencaptures/000008-next-computer\.png" "Shift+F12: numbered after the highest there"
check_log capture "screen capture result: pending" "the web UI waits for the file"
check_log capture "screen capture request: busy" "one web UI request at a time"
check_log capture "screen capture result: 000009-next-computer\.png" "the web UI gets the name"
check_log capture "screen capture result: 000010-next-computer\.png" "one while the menu is open"
differ capture before saved
same capture before after
differ capture before menu
same capture before end
for n in 08 09 10; do is_capture capture "0000$n-next-computer" before; done
if [ "$(cat "$OUT/capture/screencaptures/000007-other.png")" = other ]; then
    pass "capture: files there are left alone"
else
    fail "capture" "a file there was overwritten"
fi
run capturecolor "" "1800 shot a.ppm\n$(capture 1810)1840 quit\n" "$TURBOCOLOR"
is_capture capturecolor 000001-nextstation-turbo-color a
run capturestation "" "1800 shot a.ppm\n$(capture 1810)1840 quit\n" "$STATION"
is_capture capturestation 000001-nextstation a
if ls "$OUT/roms" | grep -Eiq '^nd[_-]|dimension'; then
    run capturend "nd_screen=dimension" "1800 shot a.ppm\n$(capture 1810)1840 quit\n" \
        "${STATION/nMachineType = 2/nMachineType = 1}[Dimension]\nbEnabled0 = TRUE\n"
    is_capture capturend 000001-nextcube a
fi
mkdir -p "$OUT/capturefail"
touch "$OUT/capturefail/screencaptures"
run capturefail "" '600 webui capture\n600 capture-result timeout\n610 webui capture\n620 capture-result\n630 quit\n'
check_log capturefail "screen capture result: timed out" "the web UI can give up"
check_log capturefail "screen capture result: failed" "the web UI hears of a failure"
check_log capturefail "Screen capture: cannot" "a failure is logged"

echo "Disks put in and taken out while the NeXT runs"
# images NAME: a CD-ROM, a floppy, an optical disk, a hard disk and a file
# that is no floppy
images() {
    mkdir -p "$OUT/$1/disks"
    dd if=/dev/zero of="$OUT/$1/disks/cd.iso" bs=2048 count=512 2>/dev/null
    dd if=/dev/zero of="$OUT/$1/disks/cd2.iso" bs=2048 count=1024 2>/dev/null
    dd if=/dev/zero of="$OUT/$1/disks/floppy.fd" bs=1024 count=1440 2>/dev/null
    dd if=/dev/zero of="$OUT/$1/disks/optical.od" bs=1024 count=1024 2>/dev/null
    dd if=/dev/zero of="$OUT/$1/disks/hard.sd" bs=1024 count=10240 2>/dev/null
    dd if=/dev/zero of="$OUT/$1/disks/hard2.sd" bs=1024 count=10240 2>/dev/null
}
# resets NAME N MESSAGE: the NeXT restarted N times
resets() {
    local n
    n=$(grep -c '^- Reset$' "$OUT/$1/log.txt")
    if [ "$n" -eq "$2" ]; then pass "$1: $3"; else fail "$1" "$3: $n restarts, not $2"; fi
}
DRIVES='[HardDisk]\nnDeviceType3 = 2\n[MagnetoOptical]\nbDriveConnected0 = TRUE\n[Floppy]\nbDriveConnected0 = TRUE\n'
# Menu, Disks, SCSI Disk 3 (three down), Insert (one down), the first file;
# then Eject (three down from Insert).
images menucd
run menucd "" "$(key $F12 600)$(key $ENTER 610)$(key $DOWN 620)$(key $DOWN 625)$(key $DOWN 630)$(key $ENTER 640)$(key $DOWN 650)$(key $ENTER 660)$(key $ENTER 690)$(key $F12 720)800 job media\n810 job-result\n$(key $F12 820)$(key $ENTER 830)$(key $ENTER 840)$(key $DOWN 850)$(key $DOWN 855)$(key $DOWN 860)$(key $ENTER 870)$(key $F12 890)900 job media\n910 job-result\n920 quit\n" "nMachineType = 0\n$DRIVES"
check_log menucd "SCSI disk 3: Insert .*disks/cd\.iso" "the menu's CD-ROM is in the NeXT's drive"
check_log menucd '"id":"sd3".*"kind":"cd","connected":true,"inserted":true,"protected":true,"image":".*disks/cd\.iso"' "and in the web UI's list"
resets menucd 0 "without a restart"
images media
run media "" "$(job 600 'insert sd3 | disks/cd.iso')$(job 650 'insert sd3 | disks/cd2.iso')$(job 700 'insert fd0 | disks/floppy.fd')$(job 750 'insert mo0 | disks/optical.od')$(job 800 media)$(job 850 'insert fd0 | disks/cd.iso')$(job 900 'insert sd3 | disks/none.iso')$(job 950 'insert-hd sd3 | disks/hard.sd')$(job 1000 'insert sd9 | disks/hard.sd')$(job 1050 'eject sd3')$(job 1100 'eject sd3')$(job 1150 'eject fd0')$(job 1200 'eject mo0')1250 quit\n" "nMachineType = 0\n$DRIVES"
check_log media "SCSI disk 3: Insert .*disks/cd\.iso" "the web UI puts in a CD-ROM"
check_log media "SCSI disk 3: Insert .*disks/cd2\.iso" "another in its place"
check_log media "Floppy disk 0: Insert .*floppy\.fd, 1440K" "a floppy"
check_log media "MO disk 0: Insert .*optical\.od" "an optical disk"
check_log media '"id":"fd0".*"inserted":true.*"image":".*disks/floppy\.fd"' "they are in the list"
check_log media "job result: 409 Not a floppy disk image" "a floppy of the wrong size is refused"
check_log media "job result: 409 The disk image can't be read" "and a file that isn't there"
check_log media "job result: 409 SCSI Disk 3 is something else now" "and a hard disk in a CD-ROM drive"
check_log media "job result: 400 There is no such drive" "and a drive that isn't there"
check_log media "job result: 409 There is no disk in it" "an empty drive has nothing to eject"
check_cfg media previous.cfg "^bDiskInserted3 = FALSE" "ejected, and saved so"
check_log media "MO disk 0: Eject" "the optical disk ejected"
resets media 0 "none of it restarts the NeXT"
images mediahd
run mediahd "" "$(job 600 'insert-hd sd1 | disks/hard.sd')$(job 700 'insert-cd sd2 | disks/cd.iso')$(job 800 'insert fd0 | disks/floppy.fd')$(key $F12 900)$(job 910 'insert-hd sd0 | disks/hard2.sd')1000 shot a.ppm\n$(job 1010 'eject sd1')$(job 1060 'insert-hd sd4 | disks/hard2.sd')1110 quit\n"
check_log mediahd "SCSI disk 1: Insert .*hard\.sd" "a hard disk"
check_cfg mediahd previous.cfg "^nDeviceType2 = 2" "a CD-ROM drive for a CD-ROM"
check_cfg mediahd previous.cfg "^bDriveConnected0 = TRUE" "a floppy drive for a floppy"
check_cfg mediahd previous.cfg "^nBootDevice = 1" "started from SCSI disk 0"
check_cfg mediahd previous.cfg "^nDeviceType1 = 0" "a hard disk ejected is taken away"
check_log mediahd "job result: 409 That disk image is already in SCSI Disk 0" "not one image in two drives"
resets mediahd 5 "each restarts the NeXT"

images mediastart
run mediastart "" "$(job 600 'insert-hd sd1 | disks/hard.sd')700 run disks/hard.sd\n$(job 800 media)850 quit\n" "nMachineType = 0\n"
check_log mediastart '"id":"sd0"[^}]*"inserted":true[^}]*hard\.sd"' "Start puts it in SCSI disk 0"
check_log mediastart '"id":"sd1"[^}]*"inserted":false' "and out of the drive it was in"
check_cfg mediastart previous.cfg "^nBootDevice = 1" "which the NeXT starts from"

echo "Profiles"
# create, change (Machine > Mouse Speed as in the mouse test), rename, back
# to Main, delete.
images profile
run profile "" "$(job 600 'insert-hd sd0 | disks/hard.sd')$(job 700 'create NeXTSTEP 3.3!')$(job 750 'insert-cd sd2 | disks/cd.iso')$(job 850 profiles)$(job 900 'delete nextstep-3-3')$(job 950 'rename nextstep-3-3 | Work "disk"')$(job 1000 'rename main | Other')$(job 1050 'switch main')$(job 1150 'create Work')$(job 1200 'switch nothere')$(job 1250 'switch nextstep-3-3')$(job 1350 profiles)$(job 1400 'delete work')$(job 1450 'switch nextstep-3-3')1500 quit\n"
check_log profile "job result: 200 OK" "requests done"
check_log profile '"running":"nextstep-3-3".*"id":"main","name":"Main","machine":"NeXT Computer \(68030\)".*"name":"NeXTSTEP 3\.3!"' "a new profile runs, and is listed"
check_log profile '"name":"Work \\"disk\\"".*"disks":\[\{"drive":"SCSI Disk 0","image":"hard\.sd"\},\{"drive":"SCSI Disk 2","image":"cd\.iso"\}\]' "renamed, with its own disks"
check_log profile "job result: 409 The running profile can't be deleted" "the running one can't be deleted"
check_log profile "job result: 409 Main keeps its name" "nor Main renamed"
check_log profile "job result: 409 There is no such profile" "one that isn't there"
check_log profile "is already running" "nor the running one switched to"
check_cfg profile profiles/active.txt "^profile=nextstep-3-3$" "the one to start with"
check_cfg profile profiles/nextstep-3-3/previous.cfg "^szImageName2 = .*cd\.iso" "its settings are its own"
check_cfg profile previous.cfg "^nDeviceType2 = 0" "and Main's are Main's"
if [ -e "$OUT/profile/profiles/work" ]; then
    fail profile "the deleted profile is still there"
else
    pass "profile: one deleted, with its folder"
fi
# The next boot starts it; and one that can't be read, Main.
run profile "" '600 quit\n'
check_log profile "BMNeXT: profile Work \"disk\" .*profiles/nextstep-3-3/previous\.cfg" "it starts at the next boot"
check_log profile "SCSI disk 2: Insert .*cd\.iso" "with its disks"
echo "profile=gone" > "$OUT/profile/profiles/active.txt"
run profile "" '600 job profiles\n640 job-result\n650 quit\n'
check_log profile 'Profile "gone" can.t be read: started Main' "one that can't be read: Main"
check_log profile '"running":"main","message":"Profile \\"gone\\"' "and the web UI says so"
# A machine of another kind and back, without its ROM: refused, and the NeXT
# goes on.
run profilerom "" "$(job 1200 'create Station')1250 quit\n" "$STATION"
sed -i.x "s/^nMachineType = 2/nMachineType = 0/;s/^bDSPMemoryExpansion.*//;s/^nCpuLevel = 4/nCpuLevel = 3/;s/^n_FPUType = .*/n_FPUType = 68882/;s/^nSCSI = 1/nSCSI = 0/" "$OUT/profilerom/previous.cfg"
run profilerom "" "1200 shot station.ppm\n$(job 1210 'switch main')2400 shot cube.ppm\n$(job 2410 'switch station')3600 shot again.ppm\n3601 quit\n"
check_log profilerom "CPU=68030, FPU=68882" "from a NeXTstation to a NeXT Computer"
monitor profilerom cube
same profilerom station again
mkdir -p "$OUT/noprofilerom/profiles/turbo" "$OUT/noprofilerom/roms"
find "$OUT/roms/" -size 65536c -exec cp {} "$OUT/noprofilerom/roms/" \;
printf "[System]\n$TURBOCOLOR" > "$OUT/noprofilerom/profiles/turbo/previous.cfg"
echo "name=Turbo" > "$OUT/noprofilerom/profiles/turbo/profile.txt"
run noprofilerom "" "1200 shot before.ppm\n$(job 1210 'switch turbo')1300 shot after.ppm\n1301 quit\n"
check_log noprofilerom "job result: 409 Turbo has no ROM for its NeXTstation Turbo Color" "a machine without a ROM is refused"
check_cfg noprofilerom previous.cfg "^nMachineType = 0" "the settings stay as they were"
same noprofilerom before after
# Started with it, there is nothing to run: the web UI can still switch.
echo "profile=turbo" > "$OUT/noprofilerom/profiles/active.txt"
run noprofilerom "" "$(job 300 'switch main')400 quit\n"
check_log noprofilerom "No ROM for the NeXTstation Turbo Color" "started with it, it says so"
check_log noprofilerom "reboot requested" "and the web UI switches by rebooting"
check_cfg noprofilerom profiles/active.txt "^profile=main$" "to Main"
# Menu, Profiles (six down), New (one down), a name; Rename (two down).
run profilemenu "" "$(key $F12 600)$(for i in 1 2 3 4 5 6; do key $DOWN $((605 + i * 5)); done)645 shot main.ppm\n$(key $ENTER 650)$(key $DOWN 660)$(key $ENTER 670)680 type Mine\n$(key $ENTER 710)725 shot made.ppm\n$(key $ENTER 730)745 shot menu.ppm\n$(key $UP 750)$(key $ENTER 760)$(key $UP 780)775 shot list.ppm\n$(key $ENTER 790)$(key $UP 800)805 shot ask.ppm\n$(key $ENTER 810)900 quit\n"
check_cfg profilemenu profiles/mine/profile.txt "^name=Mine$" "New Profile"
check_log profilemenu "BMNeXT: new profile Mine" "the NeXT runs as it"
check_log profilemenu "BMNeXT: profile Main " "Switch to Main"
check_cfg profilemenu profiles/active.txt "^profile=main$" "and it is the one to start with"
resets profilemenu 1 "which restarts the NeXT"

fi

if [ "$PART" != 2 ]; then
echo "Wi-Fi settings changed in the menu keep the Wi-Fi key"
# Menu, Network (five down), Wi-Fi Country (four down): GB. wifi NAME PSK TEXT
wifi() {
    mkdir -p "$OUT/$1"
    printf 'country=US\n\nnetwork={\n\tssid="Home"\n\tpsk=%s\n\tkey_mgmt=WPA-PSK\n}\n' "$2" > "$OUT/$1/wpa_supplicant.conf"
    run "$1" "" "$(key $F12 600)$(for i in 1 2 3 4 5; do key $DOWN $((605 + i * 5)); done)$(key $ENTER 640)$(for i in 1 2 3 4; do key $DOWN $((645 + i * 5)); done)$(key $ENTER 675)$(key 0x2a 680)$(key 0x2a 685)690 type GB\n$(key $ENTER 710)740 shot menu.ppm\n741 quit\n"
    if grep -q "^country=GB" "$OUT/$1/wpa_supplicant.conf"; then
        pass "$1: the country changed"
    else
        fail "$1" "the country didn't change (see out/$1/wpa_supplicant.conf)"
    fi
    if grep -qF "psk=$2" "$OUT/$1/wpa_supplicant.conf"; then
        pass "$1: $3"
    else
        fail "$1" "the key was spoiled (see out/$1/wpa_supplicant.conf)"
    fi
}
# As wpa_passphrase writes it, not in quotes.
wifi wifikey 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef "a key of 64 hex digits kept"
wifi wifiquote '"pass"word1"' "a password with a quote in it kept"

echo "The power key (Pi 400: Fn+F10) shuts down"
run powerkey "" "$(key $POWER 1200)1260 quit\n"
check_log powerkey "power off requested" "the power key powers off"
fi

echo
if [ $FAILED -eq 0 ]; then
    echo "All tests passed."
else
    echo "$FAILED test(s) failed."
fi
exit $((FAILED > 0))
