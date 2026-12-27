# Akuji the Demon (魔王のアクジ) - first findings, 2026-12-22

Originals: ~/handhelds/Development/Datafrog/SF3500/ports/akujithedemon (Installer/akuji_ver101 = Japanese v1.01,
identical to Akuji-game.zip; Akuji_Patcher.exe = D-Boy English patch, Visual Patch 2.0 wrapper, 2 MB).

## Who / what
- Author Buster (E. Hashimoto) = same author as Hydra Castle Labyrinth. 320x240, 60 FPS, DirectDraw+D3DRM+DirectSound+DirectInput, KBGM (MIDI) via kbgm32.dll.
- NO open source port exists (HCL had ptitSeb's GPLv2 PHL port; Akuji has nothing). Needs an own engine reading the original data (Castle of Demon model),
  with the HCL package layout/platform layer (no SDL, hwdisp/hwaudio/joykey, controls A jump B fire).
- bmp.qda = same QDA0 container as HCL (HCL src/qda.c: headers at 0x100, 0x10C each: offset,size,bytes,name[0x100]).
  Akuji: 44 entries, plain uncompressed BMPs (24-bit 320x240 = 230456 B).

## Data formats (all text unless noted)
- data/stage.dat  : CSV per screen (65 screens; map/NNN.map, 65 files), Shift-JIS irrelevant (numbers).
- data/evNNN.dat  : per-screen event/object placement, text lines "kind,a,b,x,y,sprite-?-?,params".
- data/sprNNN.dat / surfNNN.dat : sprite sheet cells / surface (bmp name,w,h) per stage group.
- data/tkNNN.dat  : sign texts, Shift-JIS with \n \k \e escapes (Japanese; English patch changes these).
- map/NNN.map     : binary, first dwords 0x1e,0x18,0x20,0x20,0x0a,0x0a then u16 tile ids (30x24 tiles of 32? to decode).
- midi/*.mid (15), wav/*.wav (58): standard.

## Licence (readme, Shift-JIS)
- Freeware; copyright with the author; forbids passing it off as own; "graphics, music, WAV files: unauthorised use prohibited".
- No explicit redistribution grant. Credits: Quadruple D (SANDMAN), KBGM, KbgmPlayer (naruto), SFX Osabishi Yuuki, music ZAC, title/ending art Naoku.
- Decision pending with user: ship data in package vs BYO.

## English
- Patcher is Visual Patch 2.0 (VC20X) - cannot be unpacked here; needs Wine to apply to a copy (host access: ask user) OR reverse the patch payload.

## 2026-12-22 (later): decisions + progress
- USER: Wine on host OK; BYO files (nothing of the game in repo/package); repo https://github.com/Kryptikone316/akujithedemon-port (empty, nothing pushed).
- English patch = "Akuji the Demon English OFFICIAL Update Program" by Do-jin Nyuu (translation Nobuyuki). Its readme says Buster gave
  permission to edit portions of the game and allowed distributing only certain parts; exe/intro/ending/items text was translated "in good faith".
  Patch applied under Wine (wine/runpatch.sh, GUI driven) -> wine/en/. It changes: akuji.exe (+4 bytes), every image in bmp.qda (same size),
  all 65 tk*.dat, readme/faq. Patcher writes UPPERCASE names (TK001.DAT) beside lowercase originals on case-sensitive fs: rename.
- Reference oracle: wine/shoot.sh <name> sleep:N shot:L tap:KEY (windowed 320x240; fullscreen=off in system.ini; first start needs ~12 s).
- akuji.exe is a DELPHI program (CODE/DATA sections, AnsiString literals FFFFFFFF+len+text). All in-exe English text (intro, ending, ability
  names, RANK C..SS, menu labels, "[ item ] is discovered!") is extractable: Notes/exe-strings-en.txt. BYO plan: read these from the player's exe.
- map/NNN.map decoded: u32 w,h,tilew=32,tileh=32,sheetcols=10,sheetrows=10, then w*h u16 tile ids (id -> sheet cell id%10, id/10 in bg sheet).
  Verified: map 001 renders correctly with bg001.bmp (re/map001.png). Collision attributes not yet found (exe table or id ranges).
- bmp.qda extractor: tools/qda.py. Images in re/jp, re/en (24-bit BMP; 320x320 sheets chr01..04, bg001..005, boss01..06, sys, font9x9-01).

## 2026-12-22: what the English patch really changes (for a first-run patch step)
- Images: pixel-identical to Japanese except THREE: title.bmp (11875 px, box 0,42-137,168), option.bmp (37066 px, 0,0-158,240), ed005.bmp (4235 px, 4,1-312,62). The rest of bmp.qda differs only because the archive was repacked (entry offsets), image bytes identical.
- Text: all 65 data/tk*.dat (sign text), plus Delphi string literals in akuji.exe (intro, ending, ability names, RANK, menus: kept locally only, not in the repo).
- Official patcher payload (Visual Patch 2.0, appended after PE sections at 0x13000, ~1.9 MB) is entropy 7.99-8.0: compressed/obfuscated, no zlib streams. Reading it directly = real reverse-engineering job; not done.
- So a first-run patcher can be small: 3 images + tk text + exe string table, applied as an overlay (non-destructive) over the player's Japanese files. Licence of redistributing that delta = open question for the user.

## Event data (first look) and where the logic lives
- ev*.dat line = kind, flagA, flagB, x(tile), y(tile), sprite spec (e.g. 0025-A-0000 / 0030-M-0-0192--4 / 0014-*), params. Kinds seen: 0 (statue/save?), 1 (enemies + doors/lines: '0000-00-0007-0007-0005-0000-0000' look like enemy stat fields; '0000-03-000N' door/warp), 5 (items, ids 4000+), 7, 9 (signs: id 1xxx = sign/tk line, plus invisible triggers).
- NOT scripted: akuji.exe is Delphi 5/6 (VCL + Quadruple D DirectDraw lib, TFrm_main, TMYBGANIME/TMYEFF/TMYWIN) with the game logic compiled in; only FormKeyDown/FormDestroy/OnInit published names. TFrm_main VMT ~0x4650f0 -> game unit sits at the end of CODE (0x44xxxx-0x465xxx). re/akuji.asm = objdump intel disassembly (151k lines, ignored by git).
- Method: data formats from files, behaviour from disassembly of the game unit, Wine (wine/shoot.sh) as pixel oracle (like Castle of Demon), HCL's platform layer for output/audio/input.

## Decompiler pipeline (2026-12-22)
- Tools downloaded to ~/handhelds/sf3000-work/_dl/: ghidra/ghidra_12.2_PUBLIC (needs JDK 25: ghidra/jdk), retdec/x (RetDec 5.0; output poor on Delphi, not used).
- tools/ghidra/DumpC2.java: headless: creates functions at starts.txt (RetDec boundary list; Ghidra alone misses vtable/callback targets), decompiles 0x44f000-0x467000
  -> re/ghidra/game_en.c (603 functions, 560 KB). Run: JAVA_HOME=.../_dl/ghidra/jdk analyzeHeadless re/ghidra/proj akuji -process akuji_en.exe -noanalysis -scriptPath tools/ghidra -postScript DumpC2.java 0x44f000 0x467000 re/ghidra/game_en.c re/ghidra/starts.txt (~1 min).
- Game unit = file 0x4f000-0x66600 (VA 0x44f000-0x467000). Loaders: FUN_00465b50 (ev/tk), 0x4660b8 (surf), 0x466340 (spr), 0x4665bb.. (map), stage.dat at 0x466a35. ev record = 36 bytes at *0x46cce0: [0]=kind [0x1c]=f1 [0x20]=f2 [0x10]=x [0x14]=y [0xc]=sprite str [0x18]=param str.
- FUN_004585a8 = player update (object array param: [8]=state 0 walk,1 dash,2 jump,6 cloud,7 bat,8 ?,9 death,10 game over; [0x20]=dx, [0x21]=dy, [0x22]=facing 0/0x20; input struct at *0x46cc58: [0]=dir x,[4]=dir y,[8]/[0x18]=dash tap timer(0x1e); powers flags at *0x46cff0 +4..+7 etc.; game mode var *0x46d06c == 0x3c playing, 100 = ...). Frame counter at 0x46cff0+0x11c0 (wraps at 60 -> seconds at +0x11bc).

## 2026-12-23: game architecture (from decompile; re/ghidra/game_en.c, rebuild with tools/ghidra/DumpC3.java + re/ghidra/starts3.txt, ~1.5 min)
- Seeds matter: Delphi string literals sit between functions and Ghidra mis-decodes them; starts3.txt = call targets + immediates + raw '55 8b ec' prologues; DumpC3 clears the listing first. tools/fn.py <addr> prints one function.
- OBJECT POOL: array at *0x46cb68, 0x121 slots x 0x104 bytes (65 ints). Slot 0 = player, 1..0x20 = enemies ("type 1"), 0x21..0x120 = effects/shots (FUN_004610c4(kind 0/1/2, type, x, y) = spawn: finds a free slot in that range, copies type-table row *0x46d364 + type*0x48 into the object).
  Fields (int index): [0]=slot [2](byte)=active [3]=TYPE (1..0x50) [4]=sprite slot (DDDD sprite) [5]=image id [7],[0x12]=anim counters [8]=state [0x1c],[0x1d]=timers [0x1e],[0x1f]=x,y in 1/32 px + 0x10000 bias [0x20],[0x21]=dx,dy [0x22]=facing(0/0x20) [0x23]=z/draw order [0x24]... [0x26],[0x27]=sprite w,h [0x32..0x40] copied from type table (hitbox etc.), [0x18]/[0x1c]/[0xb8>>2] misc params.
- Per-frame dispatcher FUN_004608bc: for each active slot, switch(TYPE) -> update function (type 1 = FUN_004585a8 player; 0x2..0x50 = 79 more FUN_0045xxxx update functions), then syncs the DDDD sprite (visible, image, x,y = (pos>>5)-0x800 - w/2, z), then timers--, off-screen cull FUN_004580bc.
- Game MODE var *0x46d06c: 10 title init, 0x14, 0x1e, 0x28, 0x3c(60)=playing, 100 = clear/ending?, 0x82 pause menu (ESC), 0x8c, 0x96, 999 quit. FormKeyDown: ESC -> 0x82, Ctrl+R -> mode 10.
- Loaders: spr*.dat -> each line (surf, cellw, cellh, cols, rows, x0, y0) enumerates cells row-major into the sprite image list (counter = image id) with rect from surface 'surf'; map loader FUN_00466340 builds a DDDD tile layer (w,h,tw,th + u16 ids), layer info at *0x46d144 + layer*0x20 (+0x10 tw,+0x14 th,+0x18 w,+0x1c h). Item pickups record flags at *0x46cff0 + 10 + n (power n collected).
- PLAN: faithful transliteration of these functions to C (object = int[65], same offsets), replacing DDDD/Delphi RTL calls with our platform layer; verify pixel-exact vs Wine (wine/shoot.sh). Need also the DDDD library part (0x44c000-0x44f000: sprite store FUN_0044cfb8, draw, tile layer) = decompile next.

## 2026-12-23: first verified render
- Wine reference runs at 16-bit depth -> frames are RGB565 expanded (r5<<3|r5>>2). Engine works in RGB565 natively.
- DDDD tile layer: wraps (modulo map size), tile id -> sheet cell (id%cols, id/cols) of the layer's surface, colorkey = BLACK (0) for tile layers and sprites (BltFast flags 1/0x11 = source colorkey), 0xFFFF = empty.
- src/gfx.c (QDA open, BMP24->565, blit with key) + src/view.c: map 001 / bg001.bmp at camera (0,437) = Wine's first gameplay frame (wine/shots/t4/a4.png) with 2842 differing px = only HUD (life/hearts, mana 0/20, TIME), player and sign sprites. So the tile-layer renderer is pixel-exact.
- Camera for that frame found by brute-force matching (98.6% -> 100% after the fix); player-follow camera logic still to read.
- Draw order (frame function ~0x464d2c): layers 0..2 with 'before sprites' (flag [+0x2c]==0) drawn, then sprite buckets z=1..7 (FUN_0044d31c), z=8 later, then layers with flag==1; sprites sorted by z=[obj+0x34] via counting sort (FUN_0044d1e0). Mode 0x3c update = FUN_00454790 (input/game), draw via 0x44d758 (tile layer), HUD in 0x461ba8.
- Stage record (stage.dat row -> 0x4c-byte struct *0x46cfb4 + n*0x4c): [0]=surf file, [1]=spr file, [2..4]=maps for layers 0..2 (-1 none), [5..7]=tile surface per layer, [0x12]=area group 1..9 (selects BG animation setup in FUN_004645b0). Loader: FUN_00465a1c.

## 2026-12-23 (later): memory model + event script
- The original reaches every global through a pointer slot (Ghidra 'PTR_DAT_0046xxxx' = slot at 0x46c... holding the address of the real variable, e.g. mode var slot 0x46d06c -> 0x47ef98). The tables/state live in ONE data segment VA 0x468000..0x485000 (DATA initialised 0x468000-0x46d368, BSS above).
- DECISION: engine keeps a VM mirror of that segment (src/vm.[ch]): vm_load_exe() maps the DATA section from the PLAYER'S akuji.exe (so the game's tables are never in the repo/package; same JP and EN exe -> identical table, md5 verified), the BSS is zero, heap arrays go at VA >= 0x500000. Translated code uses vm_i32(vm_slot(0x46xxxx)+off) with the original addresses; easy to diff against the decompile. tools: src/dump_types.c prints the type table (0x48-byte rows at 0x46909c: [2]=z layer, [0]=-1 means no sprite, most rows sparse).
- Strings (Delphi) will use a host string pool, handle in the VM.
- Global state block *0x46cff0 -> 0x483cc4, 0x11e4 bytes = the SAVE FILE (data\save.dat is this block verbatim): [10+n]=power/flag n, +0x11a0 stage, +0x11a4/+0x11a8 player start px (x,y), +0x11ac/+0x11b0 camera start, +0x11b4 life, +0x11b8 max life, +0x11bc/+0x11c0 seconds/frames timer, +0x11c4 mana, +0x11c8 mana goal 300?, +0x11d4 ... New-game defaults in FUN_00462f40 (start 0x60,0x73; cam 0,0x1c0; life 3; stage 1).
- EVENT SCRIPT interpreter: FUN_00455210 (mode 0x8c). ev param string = commands separated by '/'; each 'AAAA-CC-...' with CC the 2-digit opcode at chars 6-7: 00 start/fade-in (sets 0x1e), 01 enter stage (start pos), 03 show text (tk line), 04 set flag, 05 clear flag, 06 mana compare, 07 hide object, 08 delete object, 09 play sound, 0a (10) wait text, 0b mana+=, 0c music/bgm, 0d save game, 0e set map tile, 0f flag condition, 10 set facing, 11 wait N, 0x50 goto next stage w/ fade, 0x63 end. The script cursor FUN_0045509c advances. Text box display FUN_00454ef4.
- Stage/menu/title flow functions: 0x462330 (title menu, mode 0x14), 0x462f40 (new game init, 0x1e), 0x462210 (0x1e->enter stage), 0x463624 (mode 100: stage clear/game over?), 0x4645b0 (area bg animation set-up), 0x465a1c (load stage record n).

## 2026-12-23: engine state
- Architecture: tools/gen.py translates the Ghidra decompile of the player's-version akuji.exe (functions 457000-461f00 + helpers, 124 of them) into
  C (gen/objs.c) that runs on a VM memory mirror (src/vm.[ch]: the exe's CODE/DATA sections are loaded from the player's own akuji.exe at start-up,
  so no table is shipped). Hand-written: world/data/hud/input/script/ui/flow/font/music/audio/gfx + platform layer.
- Verified: stage 1 frames pixel-identical to Wine; title 0 differing pixels; intro/sign/ending visually equal (font anti-aliasing only);
  QEMU (MIPS) output byte-identical to host; random-key fuzz (stages 1-64, up to 20000 frames) never crashed.
- English: tools/mkoverlay.py builds english.ovl from the Japanese and English (Do-jin Nyuu) folders: 39 exe CODE patches (834 bytes), 65 tkNNN.dat,
  3 image pixel diffs (title/option/ed005, keyed on a CRC of the decoded Japanese RGB565). Applied in memory (src/overlay.c); a folder that is already
  English is detected (exe bytes) and left alone. Japanese+overlay == English folder, frame for frame, on 21 fuzz runs.
- Files: src/fs.c opens case-insensitively and reads the game out of a zip (also the caiman akuji.zip, a zip of two zips). Saves go to <port>/save/.
- Only akuji.exe of 502784 (JP) / 502788 (EN) bytes is accepted.
- OPEN (decision for the user): gen/objs.c is machine-translated from the original program's code. Fine for a private build; for publishing it is a
  derivative of the game's code, which has no redistribution grant. Options in the handoff.

## 2026-12-23 (night): Wine reference comparison of all 64 stages, doors, statue save
- Method: tools mksave hook (AKUJI_MKSAVE) writes a save.dat per stage (wine/refsaves/sNN.dat: the stage's first entry point; dNN.dat: player at a door);
  wine/refshots.sh / refdoors.sh / refstatue.sh run the ORIGINAL under Wine (Continue, idle 1.5/4/7 s shots, or Up at the door), tools/refcompare.py finds the
  best matching engine frame (all frames, both blink parities) and counts differing RGB565 pixels; tools/refdiff.py shows Wine | engine | diff.
- Result: 62 of 64 stages pixel-identical at all three shots (the rest: a one-heart blink, a 1 px boss bob, a clock digit = timing); door arrivals identical
  in all 63 stages; the statue save.dat equals Wine's byte for byte except the play-time fields; run/jump/left-run on stage 1 give the same x/y tracks.
- BUG FOUND by this: tools/gen.py scaled `*p = *p + k` as pointer arithmetic (k*4) for int* locals/params. Hit FUN_00461738 (homing steering timer of the type-51
  ghost in stages 21/22: it turned 4x too fast), FUN_0045117c (velocity damping helper, used by types 67/68/77 and FUN_00459624). Fixed with a lookbehind in the
  scaling regex; regen gives exactly those 3 lines. The ghost trajectory (loops out right, comes back) now follows Wine's recording.
- Objects that blink every other frame (the final orb: orange/purple; the ghost) are 50% invisible in a single shot: compare with all frame parities.
