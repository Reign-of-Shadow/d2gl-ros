# Audit: d2gl-ros (2026-12-08)

Review of the Reign of Shadow changes in this fork of bayaraa/d2gl, at commit `6ce78b0`. Only the changes since
upstream `919df35` were reviewed (24 files, about 1,000 lines). Upstream code was not reviewed. Severity:
**Medium** can affect players or the project. **Low** means hygiene.

Related audits: `AUDIT.md` in RoS_Game, ros-dll, ros-mod and RoS-Launcher.

## Medium

### M1. With no video switch, D2GL and `RoS_Game.exe` disagree on the renderer
`dllAttach` (`d2gl/src/app.cpp`) uses the registry value `VideoConfig\Render` when the command line has no video
switch, and a missing value means Glide. `RoS_Game.exe` (RoS_Game `Game.cpp`) uses DirectDraw in that case. So
when the exe is started directly or from a shortcut on a machine without the registry value, D2GL hooks Glide
while the game draws with DirectDraw. This is the bug that `3f40c1c` fixed for the cases with a switch. The
launcher always passes a switch.
**Fix:** use the same default on both sides. See RoS_Game `AUDIT.md` M1.

### M2. The binaries in ros-mod cannot be traced to a commit, and no GPL text ships with them
This repository has no CI. The `glide3x.dll` and `ddraw.dll` committed to ros-mod are built by hand ("Update
glide3x.dll with the command line reader changes"), so nothing ties a binary to a commit. D2GL is GPLv3. Conveying
the binaries requires the license text and access to the matching source. The fork is public, but ros-mod ships
no license file for these DLLs.
**Fix:** add a workflow that builds `glide3x.dll`/`ddraw.dll` and records the commit, for example in the version
resource or the artifact name. Ship `LICENSE.md` and a source link with the mod (see ros-mod `AUDIT.md` M2).

## Low

### L1. Undocumented interface with RoS.dll
`hookForeignFramedText` and `hookForeignAutomapEnd` (`d2gl/src/d2/common.cpp`) depend on two things in RoS.dll:
- that it patches a `JMP`/`CALL` at fixed spots in D2Win/D2Client;
- that it exports `RoS_FramedTextPosition` and `RoS_WindowCoversArea` (`__cdecl`).

The signatures match ros-dll today. But the contract has no version and is described only in comments.
**Fix:** document it in the README next to the matching section in ros-dll `Docs/`.
