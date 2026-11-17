# firmware/hal: DOOMed's own hardware code

Register access that DOOMed adds and felucca-bsp does not have would go here, GPL-3.0-only like the rest of DOOMed.
There is none at present: OPLBOX's WiFi and Bluetooth ports lived here and were removed with those stacks. The chip
and board layer DOOMed shares with Felucca is in `firmware/bsp/` (MPL-2.0).

`tools/build.py` puts this directory on the include path after `firmware/bsp/`, and its register check lets code
here, and in `firmware/bsp/`, touch hardware registers; code in `firmware/src/` must call a helper from one of them.
