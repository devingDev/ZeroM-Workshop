# ZeroM Workshop 93 · Modded Minecraft on PS Vita

**What would you build if your wheat farm could fuel a rocket?** Workshop 93 brings seven mods to local play in *Minecraft: PlayStation Vita Edition*. Pick your first tomato, build machines that turn two gold ore into four ingots, then take a trip to the Moon. The last part of your flying suit is waiting on Mars.

[![Watch 2 minutes and 38 seconds of gameplay. An Enrichment Chamber doubles iron, a garden grows 16 crops, and a player flies over the workshop.](website/images/watch.jpg)](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4)

**[Watch the tour · 2:38 · MP4](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4)** · [Read the transcript](website/Transcript.txt) · [Project website](https://psvita.xyz/projects/psvita/workshop/) · [Player handbook](ZeroM/docs/WORKSHOP.md) · [Recipe finder](https://psvita.xyz/projects/psvita/workshop/planner.html#recipes) · [Discord](https://discord.gg/s3TM6kWaQp)

> [!IMPORTANT]
> **ioPlus is required and comes in the full ZIP.** [Enable it under `*KERNEL`](#2-enable-both-plugins) and restart your Vita. Without ioPlus, ZeroM can show **0 mods**.
>
> You need a Vita running taiHEN and your own **EU 1.84** copy of Minecraft (`PCSB00560`). For a first install, back up your saves and start a fresh local world.

**[Download Workshop 93 + ioPlus](https://psvita.xyz/projects/psvita/workshop/downloads/Workshop-93-with-ioPlus.zip?v=93b7)** · [Three-step install guide](#install-the-beta) · [ioPlus only](https://psvita.xyz/projects/psvita/workshop/downloads/ioplus.skprx) · [Release notes](https://github.com/devingDev/ZeroM-Workshop/releases/tag/v93.0.0-beta.7)

### Updating to Beta 7

**Use a new solo world for Beta 7.** Older worlds are not converted. Preserve both pairs of key files if present.

1. Close Minecraft. Back up your worlds, plugins and the entire `ux0:zerom/` folder. Keep a copy of each save with the mods that made it.
2. [Download the Workshop 93 update · 1.4 MB](https://psvita.xyz/projects/psvita/workshop/downloads/Workshop-93-Addons-Update.zip?v=93b7). Replace `ZeroM.suprx` where you installed it, usually `ur0:tai/ZeroM.suprx`. Copy **all eight** files from `ux0/zerom/` into `ux0:zerom/`. These are the seven gameplay mods and `zeromkit.suprx`, the shared reader. Keep your working ioPlus and `config.txt`.
3. Move older copies and unrelated plugins to your backup. Restart Minecraft. Hold **Select**, tap **L**, release both, then tap **R**. Check for **ModKit Studio**, **Netherite** and **Game Mode Switcher** before starting a **new local world**.

### Adding another ZeroM mod

**Grow your own crop.** In [Crop Studio](https://psvita.xyz/projects/psvita/workshop/modkit/Crops.html), choose **Ruby Radish → Ripe**. Paint a stripe and download the ZIP. Close Minecraft. Copy the `ruby_radish_crop` folder from `ux0/zerom/packs/` in the ZIP to `ux0:zerom/packs/`. Restart and check **Mods → ModKit Studio**. Take a radish from **Square → Items → Food** in Creative. Use a hoe on dirt beside water, then press **L** with the radish. Add bone meal until your stripe appears. [Follow the pictures](https://psvita.xyz/projects/psvita/workshop/modkit/#crop) or [use separate seeds](https://psvita.xyz/projects/psvita/workshop/modkit/Handbook.html#crop-studio).

**Try a working fridge.** Open [Block Studio](https://psvita.xyz/projects/psvita/workshop/modkit/Blocks.html), choose **Icebox**, then choose **New block key**. Give it a permanent name like `fern_fridge` and keep **Auto**. Choose **Download mod ZIP**. [Follow the one-page guide](ZeroM/docs/QUICK-START.txt) or [make a tool](https://psvita.xyz/projects/psvita/workshop/modkit/Start.html).

1. Close Minecraft. Extract the ZIP. Copy the folder or `.zmp` inside `ux0/zerom/packs/` to `ux0:zerom/packs/`. Create `packs` if needed. Keep one copy of each design. Trusted native ZeroM plugins (`.suprx`) go directly in `ux0:zerom/`. Leave `config.txt` alone when adding mods.
2. Restart and check **Mods → ModKit Studio** for missing or skipped projects. Try **Square → Items → Building** in a fresh Creative world. Place the fridge with **L**. Empty your hand and tap **L** to open it.
3. Use **Check my pack** in any of the three editors before sharing. Keep each key when you update. Keep `nativekeys.a`, `nativekeys.b`, `blockkeys.a` and `blockkeys.b` in your private backup whenever present. [Combine packs and unpack projects](ZeroM/docs/MIXED-PACKS.md).

**Making your own C++ blocks?** [Place two connected worktables](https://psvita.xyz/projects/psvita/workshop/modkit/Handbook.html#native) or [get the Oakworks example](https://psvita.xyz/projects/psvita/workshop/modkit/samples/oakworks.zip). One plugin supplies the models. Workshop assigns the IDs before it starts.

## What changes in Survival?

| Mod | Try this | Tour or guide |
| --- | --- | --- |
| **Mekanism** | Build a Coke Oven for steel. Double an ore in an Enrichment Chamber, grow fuel in a little greenhouse and power a quarry. Save the waste from your reactor for your suit. | [Machines · 0:27](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=27.167) · [Fission · 1:45](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=105.967) |
| **Pipez** | Teach a pipe which chest to empty. Join other chests to one Grid and use their contents in Quick Craft within eight blocks of the Controller. | [Pipes and storage · 0:48](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=48.050) |
| **Kitchen** | Grow 16 crops and four kinds of fruit. Cook [41 recipes](ZeroM/docs/WORKSHOP.md#kitchen-crops-and-cooking) or make a pickaxe that smelts the ore it mines and pulls the drops towards you. | [Cooking · 1:06](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=66.667) · [Tool Forge · 1:22](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=82.833) |
| **Extras** | Put a minimap on the screen, fell a tree or mine a whole vein. Pick your settings under **Select + L → Extras**. | [Shortcuts · 1:32](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=92.983) |
| **Beyond** | Look for Titanium in lunar craters. Make a heat shield, head to Mars and challenge the Warden for the Star Core that powers your flight unit. | [Space · 1:57](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=117.950) · [Flight · 2:20](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-gameplay.mp4#t=140.383) |
| **Netherite** | Smelt Ancient Debris from new Nether terrain. Combine four Scrap with four gold ingots, then upgrade a diamond tool or armor piece at a crafting table. | [Find Scrap and craft gear](ZeroM/docs/WORKSHOP.md#choose-a-world-and-plan-a-trip) |
| **Game Mode Switcher** | Try a build in Creative, then see how it works in Survival. Adventure and Spectator are available too. Try a spare world first. | **Select + L → R → Mods → Game Mode Switcher** |

The video tours show the original five mods. The current download also includes Netherite and Game Mode Switcher. Hold **Select** and tap **L**, then tap **R** to see all seven. Open **Netherite** for a recipe reminder.

## Play along

| [![Your First Factory. A chest feeds a gold processing line.](website/images/lessons/factory.jpg)](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-guide.mp4) | [![From Wheat to the Moon. A garden and a lunar landing.](website/images/lessons/moon.jpg)](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-beyond.mp4) |
| --- | --- |
| **[Your First Factory · 9:59](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-guide.mp4)** | **[From Wheat to the Moon · 13:08](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-beyond.mp4)** |
| Pick a tomato, make steel and set the arrows on a pipe. By the end you can put two gold ore in a chest and collect four ingots. | Bake a pizza. Turn more wheat into rocket fuel. Learn what goes inside a reactor, where to find Titanium and how to fly home. |
| [Transcript](website/workshop-guide.txt) · [Captions](website/workshop-guide.en.vtt) | [Transcript](website/workshop-beyond.txt) · [Captions](website/workshop-beyond.en.vtt) |

Have a minute? [Grow a tomato · 0:43](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/shorts/01-tomato.mp4) · [Stack an oven · 0:58](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/shorts/04-coke-oven.mp4) · [Fix a pipe · 0:59](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/shorts/07-pipez.mp4) · **[All ten Shorts and the illustrated build](FIRST-FACTORY.md)**

**[Download the interactive guidebook](https://psvita.xyz/projects/psvita/workshop/downloads/Workshop-93-Guidebook.zip?v=93b7)** · [See the six layouts](website/images/lessons/factory-plan.png) · [Print seven pages](ZeroM/docs/Workshop-93-Field-Guide.pdf)

Extract the guidebook on your computer and open **Start.html**. It has a six-step checklist, a recipe finder and a player that can pause after each chapter or repeat it. Choose **Zoom** to pause on a clear picture and magnify a slot or button. The pages work offline. Videos stream from GitHub when you play them. The MP4 links above may download the files directly.

## Try a wall you can undo

Gather **9 cobblestone and 2 sticks**. Work somewhere safe. The game keeps running while you read.

1. Press **Square**, then **Triangle** for **Ideas**. Choose **Raise a wall**. **Cross** shows a guide and **Triangle** opens the recipe.
2. Press **Square** on the recipe to spend three cobblestone and both sticks. Hold **Circle** to return to the world.
3. Lay three blocks side by side. Keep the last three in your bag. Aim the Stone Wand at the **top of the middle block** and tap **L**. To undo, sneak and tap **L** at the sky before changing the new blocks.

| I want to… | On the Vita |
| --- | --- |
| Pick my next project | Hold **Select** and tap **R** for the Journal. It has 28 main goals and 31 optional projects. |
| Craft away from a table | Hold **Select** and tap **Triangle**. **L / R** switches groups. Press **Start** on the list to find an item. |
| Make a missing part | Highlight it on a recipe and press **Cross**. A lightning bolt opens a diagram of the machine slots. |
| Go back | Tap **Circle**. Hold **Circle** to leave the Journal or Quick Craft. Follow your system’s icons if it swaps Cross and Circle. |

## Can you spot the problem?

The chest on the left has gold in it. The powered machine on the right is hungry. **Which end would you change?**

![Pipez menu. The left chest is on Push, with a blue arrow pointing back into it. The right arrow points into the machine.](website/images/lessons/pipe-push.png)

<details>
<summary>Show the fix</summary>

**Change the chest.** Hold the Configurator and tap **L** on the pipe. Pick the chest with the D-pad. If it says **Push**, press **Cross** once. Stop on **Pull**. Leave the machine on **Push** and press **Circle** to close.

![The yellow arrow now leads out of the chest and the blue one leads into the machine.](website/images/lessons/pipe-pull.png)

[Watch both ends · 6:11](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-guide.mp4#t=371.783) · [Send the dust up to a smelter · 7:23](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-guide.mp4#t=443.867)

</details>

## Install the beta

**[Download Workshop 93 with ioPlus · 1.6 MB](https://psvita.xyz/projects/psvita/workshop/downloads/Workshop-93-with-ioPlus.zip?v=93b7)** · [GitHub download](https://github.com/devingDev/ZeroM-Workshop/releases/download/v93.0.0-beta.7/Workshop-93-with-ioPlus.zip)

You’ll need your own **Minecraft PS Vita EU 1.84** (`PCSB00560`), taiHEN and VitaShell. Close Minecraft and back up your saves, plugins and `config.txt`. ioPlus gives apps wider file access so ZeroM can read your mods.

### 1. Copy the files

Extract the ZIP on your computer. Use [VitaShell](https://psvita.xyz/projects/psvita/workshop/#transfer) to copy the files. Keep your existing `tai` folder and move any older ZeroM mods into your backup first.

| From the ZIP | Copy to your Vita |
| --- | --- |
| `ur0/tai/ioplus.skprx` | `ur0:tai/` · Skip this file if ioPlus is working |
| `ur0/tai/ZeroM.suprx` | `ur0:tai/` |
| All eight files inside `ux0/zerom/` | `ux0:zerom/` · Create this folder if needed |

### 2. Enable both plugins

In VitaShell, open `ur0:tai/config.txt`. If `ux0:tai/config.txt` exists, use that one instead. Add the entries below. For an existing heading, add just the path at the end of that section. Keep your other lines. [How to add a line in VitaShell](https://psvita.xyz/projects/psvita/workshop/#config-help).

```text
*KERNEL
ur0:tai/ioplus.skprx

*PCSB00560
ur0:tai/ZeroM.suprx
```

Load each plugin once. If ioPlus already works, keep its existing entry. If PluginReload loads ZeroM, skip the `*PCSB00560` entry above.

<details>
<summary>How can I check for ioPlus or download it on its own?</summary>

Look under `*KERNEL` for a line ending in `ioplus.skprx`. A leading `#` disables it. Check that the file exists at the listed path.

[ioPlus 0.1 only](https://psvita.xyz/projects/psvita/workshop/downloads/ioplus.skprx) · [Workshop only](https://psvita.xyz/projects/psvita/workshop/downloads/Workshop-93-Tester.zip?v=93b7) · [ioPlus source](https://psvita.xyz/projects/psvita/workshop/downloads/ioPlus-0.1-source.zip) · [GPLv3](https://psvita.xyz/projects/psvita/workshop/downloads/LICENSE-ioPlus.txt) · [Original ioPlus release](https://github.com/TeamFAPS/PSVita-RE-tools/tree/master/ioPlus/ioPlus-0.1/release)

</details>

### 3. Restart and play

Save `config.txt`. **Turn the Vita fully off and back on.** Sleep mode won’t load ioPlus. Start a new local Survival world, hold **Select** and tap **R**. The Workshop Journal should open.

**ZeroM shows 0 mods?** [Check ioPlus](https://psvita.xyz/projects/psvita/workshop/#io-check) and confirm that all eight `.suprx` files sit directly inside `ux0:zerom/`. [More help](https://psvita.xyz/projects/psvita/workshop/#zero-mods).

**To uninstall**, close the game, restore your original configuration, plugins and matching pre-mod saves, then restart. Never load a Workshop world with older or missing plugins.

## Community and beta testing

[Join the ZeroM Workshop Discord](https://discord.gg/s3TM6kWaQp) to share builds, ask questions and meet other players.

In **Quick Craft → Beyond → Big Torch**, four regular torches now count as [4/4](website/images/big-torch-ready.png) instead of [0/4](website/images/big-torch-before.png). Add 1 Coal Coke and 2 Steel Ingots, then press Square. Redstone torches don’t count.

Beta 7 moves the sixteen Kitchen plants to the shared crop service. Ruby Radish and Sun Berry were planted and harvested on a physical Vita. The bundled content and C++ add-ons still share automatic IDs. Five content mods publish 365 entries, with 96 placeable states. Extras and Game Mode Switcher add controls. In a separate earlier test, a Vita running EU 1.84 loaded 2,500 extra Studio blocks and 2,500 extra items together. Every additional recipe title matched. On Vita3K one compiled add-on submitted 5,008 Studio designs. Studio has 5,008 saved slots. A crop uses four slots for its stages plus one for each new item. Models, icons and other plugins still need memory. The standard set in Vita3K registered all 454 recipes.

[Report a bug](https://github.com/devingDev/ZeroM-Workshop/issues) with your firmware, game and Workshop versions, ioPlus version, active plugins, error code and steps to reproduce. Say whether a fresh world is affected if you know. Please leave account details, saves and game files out of public reports.

## Verify the download

Workshop-93-with-ioPlus.zip SHA-256 (full download)

`60dd9f67b0c6eed882324d25ac00de9a4fa0fc3d594c4ec5c5d424c1593634af`

Workshop-93-Tester.zip SHA-256 (Workshop only)

`1e613848e477b2953263836e667774a1f0e23549552a8634d4feba823ce51c0f`

Workshop-93-Addons-Update.zip SHA-256 (updating an earlier Workshop 93)

`02bf4a844bb09c7e20d025f2e3388c8bf60002c9c6eaf83134ca0f03fdd386fa`

## Build from source

On Windows, install Python 3.10+ with Pillow, g++, Node.js 18+ and Ubuntu under WSL with VitaSDK in `/usr/local/vitasdk`. Check out [ZeroM-ModKit 1.6.0](https://github.com/devingDev/ZeroM-ModKit/tree/v1.6.0) in a sibling folder named `ZeroM-ModKit` and run its `Setup.cmd`. In the Workshop repository root, run `Build-Tester.cmd`. It tests the journal and machines, builds the loader, seven mods and Studio reader, then verifies `ZeroM/Workshop-93-Tester.zip` without installing it.

Writing a mod? Follow the [ModKit tutorial](https://psvita.xyz/projects/psvita/workshop/modkit/) or browse the [ZeroM API](ZeroM/GameMod/include/gamemod.h). Give your plugin a unique embedded module name and export `getGameMod`. Use `kit::pack::submit` for Studio projects and resolve the key once content is ready. Keep the returned number and variant together. [How it works](ZeroM/docs/MIXED-PACKS.md).

Only install trusted native ZeroM mods for this version. A plugin can run code as soon as it opens. Regular taiHEN plugins belong in their own setup. This build omits the remote command processor and controller automation.

**Development note** · Vibecoded ✅

## Website and videos

The [website](website/) includes a [handbook](https://psvita.xyz/projects/psvita/workshop/guide.html), a [Survival planner](https://psvita.xyz/projects/psvita/workshop/planner.html), a recipe finder and a video player. Serve the folder as static files, keeping its subfolders together. The player uses standard MP4 byte ranges for seeking and English WebVTT captions. The [separate ModKit site](https://psvita.xyz/projects/psvita/workshop/modkit/) comes from the ModKit release.

The tour, both guides and the ten Shorts show real Workshop gameplay in prepared local Survival worlds on Vita3K. A development build supplied materials and gear for the demonstrations. The videos use synthetic narration and game sounds. The guides and Shorts also use quiet, original music. The first guide has a short ad for our own game, [Felzi on Steam](https://store.steampowered.com/app/4922110/Felzi/), between storage and the Moon.

[Tour captions](website/workshop-gameplay.en.vtt) · [Mekanism sound license](website/LICENSE-Mekanism.txt)

<details>
<summary>Earlier cinematic trailer and credits</summary>

[Watch on YouTube](https://www.youtube.com/watch?v=Cq7ReO9WIxc) · [Trailer MP4](https://raw.githubusercontent.com/devingDev/ZeroM-Workshop/main/website/workshop-93.mp4) · 1:12. The trailer uses staged scenes with Vita screens at the end and synthetic narration.

Trailer music by [Scott Buckley](https://www.scottbuckley.com.au/) · “Born of the Sky” (shortened and edited), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

</details>

## Credits

Thanks to **calicokat** for testing Workshop, suggesting features and sharing feedback.

Special thanks to [TeamFAPS](https://github.com/TeamFAPS/PSVita-RE-tools/tree/master/ioPlus) and [dots_tb](https://github.com/dots-tb) for ioPlus. The 0.1 source also credits SonicMastrYT. [Source and build files](https://psvita.xyz/projects/psvita/workshop/downloads/ioPlus-0.1-source.zip) · [GPLv3](https://psvita.xyz/projects/psvita/workshop/downloads/LICENSE-ioPlus.txt).

ZeroM was started by devingDev. Thanks from the original project to くりあ, Hibiscus, isage, Princess-of-Sleeping and CreepNT, and to m9kvita for the cheat menu and frame counter sources. The font renderer is by Rinnegatamante. `ZeroM/vita-rss-libdl` has its own license.

Not connected with Mojang, Microsoft, Sony or the authors of the Java mods whose ideas these machines follow.

## License

The project author's original software in this repository is dedicated to the public domain under [The Unlicense](LICENSE). Use it, change it, port it or build your own modpack with it.

This dedication applies only to software the author owns. Third-party contributions and dependencies retain their own terms, including [Mekanism sounds](ZeroM/MekanismMod/sounds/LICENSE.txt) and [vita-rss-libdl](ZeroM/vita-rss-libdl/LICENSE.md). It does not cover Minecraft or Sony content, trademarks, artwork, screenshots, videos or soundtracks.
