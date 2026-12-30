Sk0ll0 Tek / Digitribe 92 Alpha 2 / Pulse 10
Experimental local SD update for a working 92 Alpha 1 card. No flash.
Keep a working card untouched. Power down fully. On a spare copy of the
Alpha 1 card replace BOTH DGTAPP.BIN and DGTEXT.BIN at the root with the
two SD-ROOT files, then verify both against SHA256SUMS before ejecting.
Keep DT128S.DGT and DT128P.DGT. This overlay contains no blank banks.
An interrupted desktop copy is not protected by the running SD updater.
Re-copy both files and verify before boot. Roll back with the original card.

Save first. Stop and disarm. Tap MENU, turn VALUE to the last row,
Boot Electribe, and press RIGHT. EXIT cancels. SHIFT + RIGHT powers down.
Wait for complete power-off, remove SD and disconnect USB, then power up.
The internal system starts, normally Hacktribe on a dual-boot E2S.
To return to Digitribe power down, insert the working card and restart.
No automatic restart, startup setting change or restore to factory firmware.

Build with the toolchains in source/91r2-notes.md. Run python3 build.py
then python3 make_sd.py. For ARM tests set ARM_ROOT, install Unicorn and
Pillow locally, then run python3 tests/return92.py and python3 tests/cuts92.py
from source. sh checks.sh runs host sequencing and voice tests.
