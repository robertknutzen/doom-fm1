# SPDX-License-Identifier: GPL-3.0-only
"""tests/run_host.sh: project backup (tools/fm1_projects.py) against the firmware's own commands in the simulator,
and projects built in (PROJECT=).

  python3 tests/projects_test.py FIXTURE.dmp SIM SIM_SHIPPED OUTDIR

FIXTURE is a slot the simulator saved (tests/script_seq.txt's slot 1); SIM_SHIPPED the simulator built with it as
PROJECT= (-DSHIPPED_PROJECTS). The tool's frames go to the app as the platform hands them over (the script's "usb" lines) and
its replies are decoded with the tool's own parsing: INFO, a backup of slot 1 that is the fixture byte for byte, a
restore into slot 3 that the slot file then is, a damaged project refused (slot 4 stays empty), an empty slot
answered as one, CLEAR emptying slot 3 (its file gone) and refusing slot 7. CLEAR SLOT in the menu: one ENV press only
asks, the second empties the slot. Then the built-in project: written to an empty slot 1 and loaded; a slot 1 in use kept."""
import re
import shutil
import struct
import subprocess
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import fm1_projects as fp  # noqa: E402

bad = []


def check(ok, what):
    if not ok:
        bad.append(what)


def run(sim, slots, lines, name):
    script = slots.parent / f"{name}.txt"
    script.write_text("\n".join(lines) + "\n")
    p = subprocess.run([sim, str(slots.parent / name), str(script)], env={"HOST_SLOTS": str(slots / "slot")},
                       capture_output=True, text=True)
    if p.returncode or "FAIL" in p.stdout:
        bad.append(f"{name}: the simulator failed\n" + "\n".join(l for l in p.stdout.splitlines() if "FAIL" in l))
    return p.stdout


def replies(out):
    """-> [(cmd, body)] as tools/fm1_projects.py parse()s them, from the printed (already decoded) replies"""
    got = []
    for cmd, hx in re.findall(r"usb-reply ([0-9A-F]{2}) ([0-9A-F]*)", out):
        body = bytes.fromhex(hx)
        n = len(body)
        pkt = fp.frame(int(cmd, 16), body)          # the device's framing, then the tool's parser on it
        check(fp.parse(pkt, int(cmd, 16)) == body, "frame / parse disagree")
        got.append((int(cmd, 16), fp.parse(pkt, int(cmd, 16))))
        assert n == len(body)
    return got


def usb(t, cmd, body):
    return f"{t} usb {cmd:02X} {body.hex()}"


def main():
    fixture, sim, sim_shipped, out = Path(sys.argv[1]).read_bytes(), sys.argv[2], sys.argv[3], Path(sys.argv[4])
    size = fp.check_image(fixture)
    img = fixture[:fp.HDR + size]
    # the files: the checks the tool makes before anything goes to the FM-1
    for broken, why in ((b"XXXX" + img[4:], "no DMPG header"), (img[:-1] + bytes([img[-1] ^ 1]), "CRC"),
                        (img[:100], "cut off")):
        try:
            fp.check_image(broken)
            bad.append(f"a file with {why} accepted")
        except fp.ProjectError:
            pass
    check(fp.zero_unrle(fp.zero_rle(img)) == img, "zero_rle round trip")

    # backup and restore
    shutil.rmtree(out, ignore_errors=True)
    slots = out / "bk"
    slots.mkdir(parents=True)
    (slots / "slot1.dmp").write_bytes(fixture)
    damaged = bytearray(img); damaged[fp.HDR + 5] ^= 0xFF          # the CRC no longer matches
    lines, t = [usb(100, fp.INFO, b"")], 101
    for off in range(0, len(img), fp.CHUNK):
        lines.append(usb(t, fp.READ, fp.read_body(0, off, min(fp.CHUNK, len(img) - off)))); t += 1
    for off in range(0, len(img), fp.CHUNK):
        lines.append(usb(t, fp.WRITE, fp.write_body(2, off, img[off:off + fp.CHUNK]))); t += 1
    lines.append(usb(t, fp.COMMIT, bytes([2]))); t += 1
    for off in range(0, len(damaged), fp.CHUNK):
        lines.append(usb(t, fp.WRITE, fp.write_body(3, off, damaged[off:off + fp.CHUNK]))); t += 1
    lines += [usb(t, fp.COMMIT, bytes([3])), usb(t + 1, fp.READ, fp.read_body(4, 0, 16)), usb(t + 2, fp.INFO, b""),
              f"{t + 3} is 3 2 0 1", f"{t + 3} is 3 3 0 0", f"{t + 100} end"]
    rs = replies(run(sim, slots, lines, "backup"))
    info = [b for c, b in rs if c == fp.INFO]
    reads = [b for c, b in rs if c == fp.READ]
    commits = [b for c, b in rs if c == fp.COMMIT]
    writes = [b for c, b in rs if c == fp.WRITE]
    check(len(info) == 2 and fp.parse_info(info[0]) == (6, size, [True] + [False] * 5),
          f"INFO before: {info and fp.parse_info(info[0])}")
    check(info and len(info[0]) == 10 and fp.flash_of(info[0]) == "not reported (host simulator)",
          f"INFO's flash ID: {info and fp.flash_of(info[0])}")
    check(fp.flash_of(bytes([1, 6, 0, 0, 0, 0, 0, 0x14, 0x60, 0xB3])) == "UC25HQ80 (0xb36014)" and
          fp.flash_of(bytes(7)) is None, "flash_of names the parts")
    check(len(info) == 2 and fp.parse_info(info[1])[2] == [True, False, True, False, False, False],
          f"INFO after: {info[1:] and fp.parse_info(info[1])}")
    data = b"".join(b[6:] for b in reads[:-1] if b[0] == 0)
    check(data == img, f"the backup of slot 1 is not the slot ({len(data)} of {len(img)} B)")
    check(reads and reads[-1][0] == 2, "an empty slot read: not status 2")
    check(all(w == b"\0" for w in writes), "a WRITE refused")
    check(commits == [b"\0", b"\3"], f"COMMIT answers {commits}, not ok then 3 (damaged)")
    check((slots / "slot3.dmp").exists() and (slots / "slot3.dmp").read_bytes() == img, "slot 3 is not the restored file")
    check(not (slots / "slot4.dmp").exists(), "the damaged project was written")

    # CLEAR over USB: slot 3 (the restored one) emptied, slot 1 kept, slot 7 refused
    shutil.copytree(slots, out / "cl")
    rs = replies(run(sim, out / "cl", ["100 is 3 2 0 1", usb(200, fp.CLEAR, bytes([2])), usb(300, fp.CLEAR, bytes([6])),
                                       "400 is 3 2 0 0", "400 is 3 0 0 1", "500 end"], "clear"))
    clears = [b for c, b in rs if c == fp.CLEAR]
    check(clears == [b"\0", b"\1"], f"CLEAR answers {clears}, not ok then 1 (slot 7)")
    check(not (out / "cl" / "slot3.dmp").exists() and (out / "cl" / "slot1.dmp").exists(), "CLEAR's slot files")

    # CLEAR SLOT in the menu (SAVE opens it at SAVE TO SLOT; SELECT twice: CLEAR SLOT, slot 1)
    menu = out / "menu"
    menu.mkdir()
    (menu / "slot1.dmp").write_bytes(fixture)
    run(sim, menu, ["100 is 3 0 0 1", "200 btn 9", "300 enc 0 2", "400 btn 4", "500 is 3 0 0 1",
                    "600 btn 4", "700 is 3 0 0 0", "800 end"], "menuclear")
    check(not (menu / "slot1.dmp").exists(), "CLEAR SLOT in the menu left slot 1")

    # built in: an empty slot 1 gets it and it is the project; a used slot 1 is kept
    empty = out / "ship1"
    empty.mkdir()
    o = run(sim_shipped, empty, ["100 is 3 0 0 1", "100 is 2 0 11 1", "200 end"], "ship1")
    check("slot 1 written" in o and (empty / "slot1.dmp").read_bytes() == img, "the built-in project not in slot 1")
    other = bytearray(img); other[fp.HDR + 5] ^= 0xFF
    struct.pack_into("<I", other, 8, zlib.crc32(bytes(other[fp.HDR:])))
    used = out / "ship2"
    used.mkdir()
    (used / "slot1.dmp").write_bytes(bytes(other))
    o = run(sim_shipped, used, ["100 is 3 0 0 1", "100 is 2 0 11 0", "200 end"], "ship2")
    check("slot 1 written" not in o and (used / "slot1.dmp").read_bytes() == bytes(other), "a used slot 1 overwritten")

    for b in bad:
        print("FAIL: projects:", b)
    if bad:
        sys.exit(1)
    print(f"projects: backup of a {len(img)} B slot, restore, a damaged one refused, clear (USB and menu), built in when "
          "empty, kept when not")


if __name__ == "__main__":
    main()
