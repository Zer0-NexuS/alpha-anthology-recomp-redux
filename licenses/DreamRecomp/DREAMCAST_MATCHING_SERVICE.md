# Dreamcast — Zero 3 for Matching Service

Windows 11 x64. Select **Alpha 3 Upper → Dreamcast** in the anthology selector.
The first launch asks for the user's Matching Service Japan CHD. Product T1230M
V1.002 is supported; the boot program is verified before play. The game file and
audio files are not included. Removing the game file requires selecting it again.

The separate AlphaDreamcast.exe uses compiled native SH4 and original game sound
code, a hardware Direct3D 11 renderer, four application roles and sharp bilinear
by default. Target refresh is 60 Hz. No Dreamcast BIOS file is required. Original
platform service calls are handled by native adapters. CPU instruction decoding
and software pixel rendering are excluded from the Windows player.

**Home / Esc** opens the game overlay. **F10** toggles FPS; **F11** toggles full
screen; **F12** captures a screen. Use **Return to Game Select** to close the
Dreamcast player and return to the same disc in the version selector.

## Digital VMU

Open **Home → Digital VMU**. Choose Player 1 (A1) or Player 2 (B1), then insert
a whole 128 KiB card (.bin/.vmu) or an individual .vms, .vmi or Nexus .dci save.
Keep a VMI beside its matching VMS. A VMS without VMI must use its original VMU
filename, for example SFZ3_MT_.SYS.vms. The importer preserves the internal
filename and copies the input to managed storage; it does not modify the input.

Resume to insert/eject at the next frame. An empty Player 1 VMU is created on
first launch if no socket preference exists. Explicitly ejecting it is retained.
Game writes are committed automatically to the managed card. Export VMU makes
a whole-card backup that can be inserted again. Both player slots are separate.

Matching Service uses SFZ3_MT_.SYS. The earlier Japanese game uses STFZERO3.SYS;
the American game uses SFALPHA3.SYS. Use the original Matching Service
**Memory Card → Convert** workflow for earlier Japanese saves. Changing a save's
filename alone is not a conversion. Original system-save conversion and recognition of the resulting Matching Service
save by the native NAOMI diagnostic are verified. The delivered NAOMI player-side
VMU update follows this Dreamcast milestone.

## Verification limits

The current development checks include all 111 character-module bank registrations
and corruption rejection; actual native game save creation and cold reload; VMS
import and cold reload; native battle execution; and production shader reference
captures. These checks do not mean every fighter or game mode has been played
through. Windows hardware execution and measured Windows FPS remain a separate
acceptance check. Private reference tools and their CPU/Vulkan components are
not shipped in the player. Dreamcast native widescreen and online rollback are
separate outstanding tasks; this integration currently preserves original 4:3.

Runtime and translator sources are retained with the project source checkpoint;
see licenses/DreamRecomp and third_party/dream-recomp for upstream attribution.
