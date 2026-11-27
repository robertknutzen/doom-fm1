# Before the first install on an FM-1

DOOMed has run only in the host simulator. This page covers what to do the first time it goes on a real FM-1, and
how to get back if something goes wrong.

## What DOOMed changes and what it does not

DOOMed does not change these parts of OPLBOX: the boot path (`crt0`, `app.ld`, the boot guard), the update loader
and `ota.c` (`firmware/bsp/`), the USB rescue (`recovery.c`), the flash ranges the firmware may write
(`FL_RANGE_OK`), and the settings sector address.

It does change two things:

- `recovery.c` and `platform.c` accept a second flash chip, the UC25HQ80 (`0xB36014`), after Dinghy `f77bf03`.
  Without that, a newer FM-1 would save nothing and both the updater and the rescue would refuse to install.
- `platform.c` turns on TRS MIDI in (`FELUCCA_UART 1`, Dinghy 0.4's reader). This touches UART1 and pin PH8 at
  boot. If TRS MIDI is the cause of a problem on your unit, setting `FELUCCA_UART 0` turns it off.

## The install

On the computer, with the FM-1 switched on and running its current firmware (stock V14/V15, Felucca, SLOOP, Dinghy
or OPLBOX):

```sh
pip3 install mido python-rtmidi
python3 tools/fm1_install.py --info                       # note what it runs now, and its identity
./build.sh GENMIDI=.cache/genmidi/freedoom.op2 --release 0.1
python3 tools/fm1_install.py build/doomed-0.1.fwsc        # asks before writing, then restarts into DOOMed
```

The installer checks the identity after the restart. DOOMed 0.1 answers `FM-1_951`.

Things to check on the first run:

1. The DOOMED screen appears, the keys play, and SELECT / PRESETS change track and patch.
2. PLAY runs a pattern, and the status bar's CPU figure stays well under 85 %.
3. MIDI in over USB and the TRS jack.
4. SAVE TO SLOT, switch off and on, and the project comes back.
5. Hold OCT− at power-on: the screen shows `DOOMED USB RESCUE`, and `fm1_install.py --info` sees `FM-1_000`.

## Going back to M-VAVE's firmware

DOOMed keeps the stock update path: install V15 or V16 with M-VAVE's own updater (M-Updater) while DOOMed runs.
This was done on the author's unit. `tools/fm1_install.py` installs only Felucca-family packages and refuses
M-VAVE's (`--force` overrides that, but that route has not been tried). The FM-1 Firmware Hub works too.

M-Updater leaves the stock presets broken (garbage names, notes that do not stop), and Reset Patches and
reinstalling do not fix them. To get the factory presets back, use M-VAVE's alternative updater (`FM1.zip`) and
its **Update Preset** button. The steps are under "Going back to M-VAVE's firmware, with the factory presets" in
the README (tested to V15 on the author's unit). To go back to the previous custom firmware, install
its `.fwsc` the same way. DOOMed's projects in slots 0x98000-0xE0000 are left in place. Felucca-family firmware
that uses that area will overwrite them.

## If the screen stays black or DOOMed will not start

1. **USB rescue.** Switch off and hold **OCT−** (only OCT−). Switch on while holding it, and keep holding until
   the screen shows `DOOMED USB RESCUE`. The key is read in the first 50 ms, so it must already be down. There is
   no sound in the rescue, only the updater. From there, install V15 or any other `.fwsc` with
   `fm1_install.py`.
2. **Automatic rescue.** If the firmware crashes twice during boot, the boot guard opens the rescue on its own
   at the next power-on.
3. **If the screen stays black even in the rescue** (the panel never comes up, so you cannot tell), try the
   rescue anyway: hold OCT−, switch on, and run `python3 tools/fm1_install.py --info`. If it answers `FM-1_000`,
   install from there without the screen.
4. **The chip's boot ROM.** The AC791N's ROM bootloader still updates over USB when nothing in flash runs
   (FM-1-transporter). DOOMed never writes the flash head that the ROM uses.

## Your unit's flash chip

`fm1_install.py --info` does not report the flash chip, but once DOOMed runs, `tools/fm1_projects.py list` does
(`flash: UC25HQ80 (0xb36014)`). Before you have checked which chip your unit has, assume it may be the UC25HQ80. DOOMed and Dinghy after `f77bf03` handle it. Upstream OPLBOX and older firmware do not.
Installing one of those on a UC25HQ80 unit leaves only the boot ROM (step 4) as a way back.
