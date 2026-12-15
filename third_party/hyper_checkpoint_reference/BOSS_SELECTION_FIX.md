# Hyper Alpha boss selection — palette update 5

On the character grid, hover Akuma or M. Bison and tap Start **once**.
The Akuma portrait changes to the original Shin Akuma art; Bison's portrait
and standing sprite change color and retain his original name. Tap any punch or kick
to confirm. A second Start tap restores the normal version.

For the variant fighter in a match, choose **ALPHA3** in the following version
menu and continue through its style and ISM selection. The Bison choice carries
his boss flag through the Alpha 3 match and uses the game's blue costume
palette. Shin uses the Alpha 3 Shin fighter ID and original on-screen name.
Choosing another game version follows that version's regular fighter rules;
the Bison boss flag is disabled there to avoid an invalid move-table lookup.

Update 5 maps the cloth entries in Bison's original select-screen portrait and
standing sprite explicitly for each player. The previous hue test skipped the
warm highlight (`ff65`) in the top and lower strips and could also affect
unrelated yellow art. The cloth entries now have one consistent blue violet
preview palette through the screen edges. Skin, gold details, neighboring player
art, and unrelated UI palettes retain their game colors. The select preview is
a port palette adaptation; no separate official Final Bison select portrait or
palette was established in the extracted select-screen behavior. The ALPHA3
match costume remains the game's original blue choice.

The existing Hyper standalone driver enters the hidden game directly. Its
12 KiB NVRAM payload contains game tables/settings, not the collection menu's
Arcade completion record. The available save differs from the initial payload
by one settings byte. There is no verified per-character saved-unlock bit to
flip in this driver.

Focused direct-host probes exercised P1 Akuma and Bison, P2 Bison, the Start
preview, attack confirmation, Alpha 3 version and ISM selection, versus and
active matches. A separate Alpha version match completed without the boss
flag or a memory fault. The Windows executable is cross-compiled; real Windows
controller testing remains on the user's machine. The ROM/audio archives are
unchanged. Update 5 compared raw and recolored select frames for both players:
6,354 P1 pixels changed with zero P2 pixels changed in the P1 case; 6,221 P2
pixels changed with zero P1 pixels changed in the P2 case. Both comparisons
include the top and bottom screen edges. See the verification images and JSON
included with the patch.
