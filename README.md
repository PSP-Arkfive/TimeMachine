# TimeMachine
Tool for installing and loading entire PSP firmware and CFW on Memory Stick.

- You need the latest ARK-5 installed.
- To reboot into the installed Custom Firmware you can find a new entry for Time Machine in the Extras (or Games) section of the XMB.

## PSP

- You can install PRO-D or LME-3 on 6.20, 6.39 or 6.61, M33-8 on 4.XX or 5.XX, and 1.50 ARK.
  Availability depends on model.
- Place the matching official updater at the root of `ms0:`:
  `620.PBP`, `639.PBP`, `661.PBP`, some of them need to be the PSAR (i.e. `570.PSAR`).
  On PSP Go use its matching updater named `570GO.PSAR`, `620GO.PBP`, `639GO.PBP` or `661GO.PBP`.
  For 1.50 ARK use `150.PBP`.
  You can obtain official updaters here: https://darthsternie.net/psp/
- Each installation is stored separately under `ms0:/TM/`, for example
  `ms0:/TM/620PRO`, `ms0:/TM/639LME`, `ms0:/TM/570M33`, etc.
- The installer includes `usbdevice.prx` and installs it for PRO-D and LME-3.
  Each firmware's destination is configured in `Installer/menu_items.h`, relative
  to its Time Machine firmware directory; use `NULL` when it is not needed.

## Vita

- Supports `Adrenaline` only. Latest version is needed for Time Machine support in Epinephrine.
- It installs files needed to boot into ARK-5, Epinephrine or the older TN-V2 CEF from either ARK-5 or Epinephrine.

## Building

The LME reboot payloads require a psp-cfw-sdk with the BootLoadEx LME decoder
tag check and cache-flush fixes. Rebuild and install the SDK before building
TimeMachine.
The build downloads the latest CustomIPL release for the 6.20/6.39 MS IPL
packages and requires network access, `curl` and `unzip`.
