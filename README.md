# ZeroM Workshop 93 · Modded Minecraft on PS Vita

**Workshop 93 adds five Survival mods to your copy of Minecraft: PlayStation Vita Edition.** Build a factory that turns one iron ore into two ingots and runs on fuel from your farm. Take a rocket to the Moon and Mars, then bring home a Star Core to finish a MekaSuit that lets you fly in Survival.

[![Watch 2 minutes and 38 seconds of Workshop gameplay. An Enrichment Chamber doubles iron, a garden grows 16 crops, and a player takes off in a MekaSuit.](website/images/watch.jpg)](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4)

**[Gameplay tour · 2:38 · MP4 · 41 MB](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4)** · [Transcript](website/Transcript.txt) · [Project website](https://psvita.xyz/projects/psvita/workshop/) · [Player handbook](ZeroM/docs/WORKSHOP.md) · [Recipe finder](https://psvita.xyz/projects/psvita/workshop/planner.html#recipes) · [Survival planner](https://psvita.xyz/projects/psvita/workshop/planner.html)

**[Download Beta 1](https://github.com/devingDev/ZeroM-Workshop/releases/tag/v93.0.0-beta.1)** · Local play on **EU 1.84 only** (`PCSB00560`). You need a Vita with taiHEN, ioPlus and your own game. The ZIP contains the ZeroM loader and five Vita plugins. Back up saves, plugins and `ur0:tai/config.txt` before installing. Use a fresh world for the beta.

## What changes in Survival?

| Mod | What you can do | In the video |
| --- | --- | --- |
| **Mekanism** | Make steel in a Coke Oven. Turn one iron ore into two piles of dust, smelt both and build a powered factory. Later, run a quarry and a fission reactor. | [Machines · 0:27](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=27.167) |
| **Pipez** | Pull gold from a chest into a machine. Connect storage to search it from one Grid. Quick Craft can spend stored parts within eight blocks of the Controller. | [Pipes and storage · 0:48](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=48.050) |
| **Kitchen** | Grow 16 crops and four kinds of fruit. Try [41 recipes](https://psvita.xyz/projects/psvita/workshop/guide.html#kitchen-crops-and-cooking), from tomato sauce to pizza. Combine a tool head and handle for two useful effects. | [Food · 1:06](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=66.667) · [Tools · 1:22](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=82.833) |
| **Extras** | Mine a whole vein, bring up the item wheel or turn on the minimap. Choose your shortcuts in **Select + L → Extras**. | [Shortcuts · 1:32](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=92.983) |
| **Beyond** | Mine Titanium on the Moon. Use it for a heat shield, head to Mars and challenge the Warden for a Star Core. | [Space · 1:57](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=117.950) |

**How do they fit together?** A Garden Cloche grows crops. A Crusher turns them into Bio Fuel for a generator. Pipes carry the surplus to storage. Later, [Decay Cores from fission](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=105.967) and the Star Core from Mars go into the [flight unit for your MekaSuit](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=140.383).

## Try a wall you can undo

After [installation](#install-the-beta), gather **9 cobblestone and 2 sticks**.

1. Stand somewhere safe. Press **Square**, then **Triangle** for **Ideas**. Pick **Raise a wall** and press **Triangle** for the Stone Wand recipe.
2. Press **Square** to spend three cobblestone and the two sticks. Hold the button shown for Back to return to play. Follow the icons if Cross and Circle are swapped.
3. Lay three cobblestone side by side and keep the last three in your bag. Aim the wand at the **top of the middle block** and tap **L**. To undo, sneak and tap **L** at the sky while the new blocks are still unchanged.

Press **Select + R** for the journal. It has **28 main goals and 31 optional projects**, with recipes and machine diagrams. The world keeps running while you read. [See the menus in action](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=15.567) or [start making steel](ZeroM/docs/WORKSHOP.md#1--heat-and-steel).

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

The [project website files](website/) are self-contained. Serve the contents of that folder together so the video, captions, handbook and planner work at the same path. No build step is required.

## Videos

The [gameplay tour](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4) shows Workshop 93 in a prepared local Survival world on Vita3K. It uses a development build, supplied materials and gear, synthetic narration and in-game sound. If your browser downloads the video, use the timestamps in the table to skip to a topic. [English captions](website/workshop-gameplay.en.vtt) · [Mekanism sound license](website/LICENSE-Mekanism.txt).

<details>
<summary>Earlier cinematic trailer and credits</summary>

[Watch on YouTube](https://www.youtube.com/watch?v=Cq7ReO9WIxc) · [Trailer MP4](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-93.mp4) · 1:12. The trailer uses staged scenes with Vita screens at the end and synthetic narration.

Trailer music by [Scott Buckley](https://www.scottbuckley.com.au/) · “Born of the Sky” (shortened and edited), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

</details>

## Credits

ZeroM was started by devingDev. Thanks from the original project to くりあ, Hibiscus, isage, Princess-of-Sleeping and CreepNT, and to m9kvita for the cheat menu and frame counter sources. The font renderer is by Rinnegatamante. `ZeroM/vita-rss-libdl` has its own license.

Not connected with Mojang, Microsoft, Sony or the authors of the Java mods whose ideas these machines follow.

## License

The project author's original software in this repository is dedicated to the public domain under [The Unlicense](LICENSE). Use it, change it, port it or build your own modpack with it.

This dedication applies only to software the author owns. Third-party contributions and dependencies retain their own terms, including [Mekanism sounds](ZeroM/MekanismMod/sounds/LICENSE.txt) and [vita-rss-libdl](ZeroM/vita-rss-libdl/LICENSE.md). It does not cover Minecraft or Sony content, trademarks, artwork, screenshots, either video or the trailer soundtrack.
