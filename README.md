# RBO - Vita

An unofficial, single-player PS Vita port for **Ragnarok Battle Offline Expansion 3, English v9**. Version 1.0.2 uses a newly generated launcher icon, LiveArea banner, launch tile and splash screen.

> **The Vita-specific porting work was 100% AI-generated.** The icon, banner and splash art were generated from text prompts. The publisher makes no claim of personal authorship. The game, upstream projects and third-party libraries belong to their respective creators.

Built on **[nightmoon-kill / RBO-Android-Ports](https://github.com/nightmoon-kill/RBO-Android-Ports)** and its predecessor [RBOios / RBOFFios](https://github.com/RBOios/RBOFFios). Thank you to both projects for the runtime and compatibility work that made this port possible.

## Install 1.0.2

You need a homebrew-enabled PS Vita with VitaShell and your own English v9 PC installation. No Windows game executable, game archives, music, movies or saves are distributed here.

1. Download [RBO-Vita-1.0.2.vpk](https://github.com/syah96-my/RBO-Vita/releases/download/v1.0.2/RBO-Vita-1.0.2.vpk) from the [release page](https://github.com/syah96-my/RBO-Vita/releases/tag/v1.0.2) and install it with VitaShell.
2. For a new installation, copy your own game files to `ux0:data/rbo/`. Keep the original folder structure. The executable must sit directly inside `rbo`.
3. Launch **RBO - Vita** from the Vita home screen. Use Cross to confirm and Circle to return.

**Updating an existing installation** — Back up `ux0:data/rbo/DATA/SaveData/` first. Install the VPK over the existing app. The title ID stays `RBOEX3001` and the existing files stay in place.

```text
ux0:data/rbo/
├── RBO_Ex3.exe
├── rbo_ex3.INI            (if present)
└── DATA/
    ├── BG01.PAC, BG02.PAC, BGM.PAC, CG.PAC
    ├── DATA01.PAC, DATA02.PAC, ETC.PAC
    ├── Ex1Disc.PAC, Ex2Disc.PAC, Ex3Disc.pac
    ├── SE.PAC, Update01.PAC
    ├── SaveData/
    └── ...remaining files from your installation
```

The supported `RBO_Ex3.exe` is 671,948 bytes with CRC32 `3DBFCC81`. Other versions can fail the startup check. Press Circle on a startup error to exit.

After extracting your game, rename the folder that directly contains both `RBO_Ex3.exe` and `DATA` to `rbo` and copy it under `ux0:data/`. Keep `DATA/Movie/opening.mpg` for the opening. Avoid an extra folder level such as `rbo/RAGNAROK BATTLE OFFLINE/`.

## Gameplay screenshots

The Thief in Stages 1, 2, 3, 4 and 10. These are unedited gameplay captures from the port’s desktop test build. The on-screen FPS counter reflects that test environment. Actual Vita performance may vary.

<p align="center">
  <img src="docs/gameplay/stage-01.png" width="640" alt="Stage 1 — Thief slashing through Porings outside the city walls">
</p>
<p align="center">
  <img src="docs/gameplay/stage-02.png" width="49%" alt="Stage 2 — Thief surrounded by desert monsters among palm trees">
  <img src="docs/gameplay/stage-03.png" width="49%" alt="Stage 3 — Skeletons closing in on the Thief in a cave">
  <br>
  <img src="docs/gameplay/stage-04.png" width="49%" alt="Stage 4 — Thief launching an orc into the air in the forest">
  <img src="docs/gameplay/stage-10.png" width="49%" alt="Stage 10 — Thief striking a bat in the sewer">
</p>

## Play

| Input | Action |
| --- | --- |
| D-pad or left stick | Move. Hold Down while grounded to sit. |
| Cross / Circle | Attack / strong attack, or confirm / back in menus |
| Square / Triangle | Guard / class action |
| L + face button | Class skill. Try L + Cross for Swordsman Bash or L + Cross for Thief Envenom. |
| R + D-pad | Additional skills for classes with more commands |
| R + face button | Extra Mage skills |
| Right stick up | Show the class guide |
| Right stick left / right | Change the displayed class while the guide is open |
| Right stick down | Close the guide or toggle the touch bar |
| Start / Select | Pause / Escape |

Release the second button between shortcuts. The game still checks class, skill level, SP and combat state. Novice has no preset. The guide does not pause gameplay. Download and open [the offline skill guide](docs/Skills.html) in a browser for the 40 mapped commands.

**Quick recovery** — Sit uninterrupted for one second to refill HP and SP to the character's current maximum. Stand up and sit again to repeat. Getting hit out of the pose resets the timer.

## Performance and support

The renderer reduces repeated work in crowded fights without changing enemy counts or enabling frame skipping. The port also reuses a large loading buffer and writes periodic diagnostics on a separate thread. Actual frame rate depends on the scene. Version 1.0.2 has passed desktop regression checks. On-device testing is still needed.

The 640×480 opening runs on a separate MPEG decoder thread with a four-picture buffer. The player follows the movie clock and can drop expired pictures to catch up. This applies only to video. The previous playback path is available if the buffer or worker cannot be created. During the opening, use `display_fps` in the log to judge playback. The game counter can stay at zero while the movie owns the display.

For a freeze or slowdown, note the stage, enemy, class and what happened immediately before it. Review `ux0:data/rbo/vita.log` and `vita-previous.log` before sharing relevant lines. Keep game files and character saves private.

## Build from source

Install Git, Python 3.10 or later, [VitaSDK](https://vitasdk.org/) and Capstone. Set `VITASDK` to the SDK root or add its bin directory to PATH. Linux and WSL also use GNU Make. Run from the repository root.

```sh
python -m pip install capstone==5.0.7
python build.py "/path/to/RBO_Ex3.exe"
```

The build checks the executable, fetches the required sources from [the pinned Android revision](https://github.com/nightmoon-kill/RBO-Android-Ports/tree/6a65d4264bc8560e0a2b41e1ba43126e5454e825), and generates optimized native blocks locally. The VPK includes compiled ARM acceleration routines for this version of the game. It still needs the original executable and data at runtime. Your PC game files are read locally and are never uploaded by the build.

The output is `source/RBO-Vita.vpk`. Use `--upstream PATH` with an existing checkout at the pinned revision or `--prepare-only` to stop before compilation. Keep `source/android/`, `source/core/` and `source/native/` out of commits.

## Credits

- [nightmoon-kill / RBO-Android-Ports](https://github.com/nightmoon-kill/RBO-Android-Ports) — Android runtime, compatibility code and native hooks
- [RBOios / RBOFFios](https://github.com/RBOios/RBOFFios) — earlier iOS port
- French-Bread — original Ragnarok Battle Offline game
- [VitaSDK](https://vitasdk.org/), [vita2d](https://github.com/xerpi/libvita2d), [PL_MPEG](https://github.com/phoboslab/pl_mpeg) and [minimp3](https://github.com/lieff/minimp3) — toolchain, graphics and media support

See [credits and notices](source/CREDITS.txt), [vita2d license](source/v2/LICENSE.txt) and [PL_MPEG license](source/plmpeg-LICENSE.txt). This is an independent fan project. No ownership of the original game or third-party work is claimed.
