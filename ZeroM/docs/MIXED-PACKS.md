# Mixed packs on PCSB00560 1.84

**Workshop 93 Beta 7 and ModKit 1.6** · First time here? Open `QUICK-START.txt` or follow the [illustrated tutorial](https://psvita.xyz/projects/psvita/workshop/modkit/).

## Give someone your mod

1. Give every design its own permanent key, for example `fern_fridge`. Leave the number on **Auto**. Recipes can refer to `@fern_fridge` or `@mekanism_steel_ingot`. Replacing a texture keeps the same key.
2. Choose **Check my pack** in any Studio. Select all the saved `.zmb`, `.zmi` and `.zmc` projects you want to share. Resolve conflicts and check the required ingredients.
3. **Download checked pack** keeps projects separate. **Combine into one file** produces one compact `.zmp` in the ZIP. Check a `.zmp` here and choose **Download checked pack** to get the editable files again.
4. Close Minecraft and extract the ZIP. Copy only the included folder or `.zmp` to `ux0:zerom/packs/`. Use one copy of each project. Keep executable `.suprx` files directly in `ux0:zerom/`. Install native plugins only from authors you trust.
5. Restart. Hold Select, tap L, release both, tap R and open **ModKit Studio**. Check for missing and skipped projects. Try a new solo world first.

## Add a crop

[Crop Studio](https://psvita.xyz/projects/psvita/workshop/modkit/Crops.html) makes one `.zmc` with four pictures for growth and the icons for any new items. For the first harvest, try Ruby Radish. Use `@ruby_radish` in a recipe. The separate key `ruby_radish_crop` identifies the plant in the world. For Sun Berry, plant `@sun_berry_seed` and eat `@sun_berry`. Keep each original key for updates. A linked project must be installed too.

For an individual file, check `ux0:zerom/packs/ruby_radish_crop/crops/ruby_radish_crop.zmc`. For a compact pack, use **Combine into one file**. Do not install the same project twice. When checking a used setup include copies of both `blockkeys` files, where present. Keep those maps private. [Check drops, food value and Cloche support](https://psvita.xyz/projects/psvita/workshop/modkit/Handbook.html#crop-studio).

The loader exposes [zerom.crops.v1](https://psvita.xyz/projects/psvita/workshop/modkit/source/sdk/common/include/zerom_crops.h.txt). Kitchen registers sixteen crops. The Studio reader registers your projects even on a clean setup without Kitchen. Do not remove Kitchen or any other owner from a used world. The [Plot Watch example](https://psvita.xyz/projects/psvita/workshop/modkit/samples/plotwatch.zip) counts both kinds at the player's request.

## Build a collection from a script

In the [full ModKit](https://psvita.xyz/projects/psvita/workshop/modkit/ZeroM-ModKit.zip) folder, with Python 3.10 or later, try the eight example blocks and one item. Use new output paths each time.

**Windows PowerShell**

```powershell
.\Build.cmd pack furniture.zmp examples\maple editor\starshard.zmi
.\Build.cmd unpack furniture.zmp editable
```

**Linux**

```bash
bash build.sh pack furniture.zmp examples/maple editor/starshard.zmi
bash build.sh unpack furniture.zmp editable
```

Replace the inputs with your own project folder. The binary format keeps the project bytes and restores filenames from their keys. It excludes code, saves and assignments.

## Following a project through the code

1. The loader reads the embedded module name. Changing an add-on filename has no effect on its identity. The boot plugin still has to match its configured path.
2. `ZeroM-base/src/native_directory.inc` gathers all native manifests before module startup and persists the assignments in `nativekeys.a` and `nativekeys.b`. `ZeroM-base/src/pack_directory.inc` provides `zerom.packs.v1`. Five of the seven built-in modules publish their inventory and placed identities here. GameMode and Extras have no projects to publish. The ModKit catalog generates the Workshop keys. Keep the generated headers in sync with both trees.
3. Use `sdk/kit/pack.hpp` in ModKit to submit a project during startup, look up a key or identify an inventory stack or placed state. Keep keys stable across versions. Resolve by name and variant. Some blocks use an unrelated item number in the hotbar.
4. One `zeromkit.suprx` assigns available slots to Studio files and native contributions. Both `ux0:zerom/blockkeys.a` and `blockkeys.b` belong with the player's saves. A removed project reserves its place until restored. Avoid modifying any save if both maps have been lost.
5. For your own C++ models try [Oakworks](https://psvita.xyz/projects/psvita/workshop/modkit/Handbook.html#native). Declare `kit::native::block`, `item` or named variants and use `ZEROM_NATIVE_MOD`. Native mods that hardcode their own item indices or alter engine tables outside the shared API still need a conflict review. `zerom.packs.v1` cannot arbitrate direct writes made by unrelated code.

## Test boundaries

The loader checks the EU build and the registry before expanding it. There are 313 groups of 16 designs. Studio has 5,008 saved slots. A block or an item uses one. A crop reserves four consecutive stages and one slot for each new item. Every group of up to four plants needs its own family. Texture space and alignment can limit the mix before all slots are filled. A block's inventory item is included. Missing projects keep their places. The 365 Workshop entries and 15 family declarations use a separate automatic native pool. That leaves 388 native records and 42 whole families on a fresh installation. Keys must be unique across both systems. Native plugins that submit designs through `kit::pack::submit` use the same automatic allocation as file-based projects.

In earlier separate load tests a physical Vita loaded 5,008 small item designs and 5,008 small block designs in separate runs. A mixed run loaded 2,500 of each. A single C++ plugin submitted 5,008 projects on Vita3K. Additional mods, complex art and memory pressure affect practical capacity. [Test details](https://psvita.xyz/projects/psvita/workshop/modkit/Handbook.html#verify).

Use the matching ModKit checkout to build the seven modules with `Build.cmd workshop ../ZeroM-Workshop`. See the kit's `docs/BUILD.md` and `docs/PACKS.md` for examples, validation and recovery. Keep projects, code and checksums together. Never distribute the key maps or a player's settings.

## Before updating

Use a fresh world for Beta 7. No world conversion is included. Preserve both native files as well as any Studio maps, the matching plugins and worlds. Keep the entire `ux0:zerom/` folder in a private backup. Never hand out your installation's assignment files.
