# ZeroM Workshop 93

**A Survival modpack for Minecraft: PlayStation Vita Edition.** Build a wall with one tap, turn your first iron into a steel mill, connect a storage network and fuel a rocket to the Moon and Mars.

[Download Beta 1](https://github.com/devingDev/ZeroM-Workshop/releases/tag/v93.0.0-beta.1) · [Project website](https://psvita.xyz/projects/psvita/workshop/) · [Interactive recipe planner](https://psvita.xyz/projects/psvita/workshop/planner.html) · [Player handbook](ZeroM/docs/WORKSHOP.md)

**Compatibility** · EU version 1.84 only (`PCSB00560`). You need your own game, a Vita running taiHEN and ioPlus. Start in local Survival on a disposable world. Back up your saves, plugins and `ur0:tai/config.txt` first.

![Workshop’s in-game Ideas menu showing Raise a wall, Fire an oven and Grow lunch](ZeroM/docs/ideas.png)

[Watch the cinematic trailer on YouTube](https://www.youtube.com/watch?v=Cq7ReO9WIxc) · [Download MP4](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-93.mp4) · 1 min 12 sec. The trailer uses staged scenes with real Vita screens at the end. The gallery shows in-game captures.

Music by [Scott Buckley](https://www.scottbuckley.com.au/) · “Born of the Sky” (shortened and edited), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The narration is AI-generated.

## What can I build?

| Mod | Try this |
| --- | --- |
| Mekanism | Assemble a Coke Oven, automate ore processing and power a flight suit. |
| Pipez | Move items between machines and search connected storage from one Grid. |
| Kitchen | Grow 16 crops, pick fruit and cook meals on a stove. |
| Extras | Open Select + L, then Extras, to customize gameplay across worlds. |
| Beyond | Visit the Moon and Mars and bring home a Star Core. |

## Install the beta

1. Close Minecraft. [Open the release](https://github.com/devingDev/ZeroM-Workshop/releases/tag/v93.0.0-beta.1) and download **Workshop-93-Tester.zip** under Assets. The automatic source archives do not contain the compiled plugins.
2. Extract the ZIP and open the folder containing `ur0` and `ux0`. Back up any existing mods and start with an empty `ux0:zerom/` folder.
3. Copy `ZeroM.suprx` to `ur0:tai/` and all five files from `ux0/zerom/` to `ux0:zerom/`. Keep the six plugins together.
4. For a fresh install, put the loader under the game’s section in `ur0:tai/config.txt`. Add the section if missing. Avoid duplicate entries or loading ZeroM twice through PluginReload.

   ```text
   *PCSB00560
   ur0:tai/ZeroM.suprx
   ```

5. Restart the Vita and create a new local Survival world. Existing terrain keeps its old ores.

**To uninstall**, close the game, restore your original configuration, plugins and matching pre-mod saves, then restart. Never load a Workshop world with missing or older plugins.

## Your first minute

Stand somewhere safe. Press **Square**, then **Triangle**, and choose **Raise a wall**. Press **Cross** for the guide or **Triangle** for the Stone Wand recipe. Spend three cobblestone and two sticks with **Square**. Hold **Circle** to return.

Lay three cobblestone in a row and carry three spare. Aim at the middle block and tap **L**. Sneak and tap **L** at the sky to undo. Open the journal with **Select + R**. The world keeps running while you read.

## Community and beta testing

[Join the ZeroM Workshop Discord](https://discord.gg/s3TM6kWaQp) to share builds, ask questions and meet other players.

The six plugins were read back from a Vita and matched the build. Startup through PluginReload registered the journal and all 86 requested hooks. A fresh direct installation and a full in-world playthrough of this tester build remain unverified.

[Report a bug](https://github.com/devingDev/ZeroM-Workshop/issues) with your game version, installed plugins, whether the world was new, what you did and what happened. Please leave account details, saves and game files out of public reports.

## Verify the download

Workshop-93-Tester.zip SHA-256

`387574b2973b504ab7522ec22f7a083faf6db5a6e89cfdbd5ccf8e906da42119`

## Build from source

On Windows, install Python 3.10+ with Pillow, g++, Node.js 18+ and Ubuntu under WSL with VitaSDK in `/usr/local/vitasdk`. Run `Build-Tester.cmd` from the repository root. It runs offline tests, builds the six plugins and verifies `ZeroM/Workshop-93-Tester.zip` without deploying it.

This snapshot omits the remote command processor and controller automation. The loader filters plugin filenames but does not authenticate their contents. Only install files you trust.

**Development note** · Vibecoded ✅

## Website

The [project website files](website/) are self-contained. Serve the contents of that folder together so the handbook, screenshots and planner work at the same path. No build step is required.

## Credits

ZeroM was started by devingDev. Thanks from the original project to くりあ, Hibiscus, isage, Princess-of-Sleeping and CreepNT, and to m9kvita for the cheat menu and frame counter sources. The font renderer is by Rinnegatamante. `ZeroM/vita-rss-libdl` has its own license.

Not connected with Mojang, Microsoft, Sony or the authors of the Java mods whose ideas these machines follow.

## License

The project author's original software in this repository is dedicated to the public domain under [The Unlicense](LICENSE). Use it, change it, port it or build your own modpack with it.

This dedication applies only to software the author owns. Third-party contributions and dependencies retain their own terms, including [Mekanism sounds](ZeroM/MekanismMod/sounds/LICENSE.txt) and [vita-rss-libdl](ZeroM/vita-rss-libdl/LICENSE.md). It does not cover Minecraft or Sony content, trademarks, artwork, screenshots, the cinematic trailer or its soundtrack.
