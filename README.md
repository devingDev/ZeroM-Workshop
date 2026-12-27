# ZeroM Workshop 93 tester source

Based on Workshop 93 (bdc79c0) for Minecraft PS Vita EU 1.84 PCSB00560.
This standalone snapshot omits the original Git history. Keep it private.
The Vita build and hardware testing are pending.

Run Build-Tester.cmd from Windows with Python 3.10+, Pillow, g++, Node.js 18+
and WSL Ubuntu with VitaSDK in /usr/local/vitasdk. Only use the output after
the script exits successfully and prints the verified path and SHA-256.
The script runs the host tests and builds the six components. It never deploys.
The loader accepts the five expected filenames. It does not authenticate files.
The package checks for known development strings and verifies the archive.

Use ZeroM/Workshop-93-Tester.zip for offline testing after review.
Read ZeroM/docs/WORKSHOP_README.txt first. On a disposable world verify
startup, journal navigation, crafting, pipes, storage, save and reload.
Restore the original setup before opening any personal worlds.
Check third-party redistribution rights before sharing.

## Credits

ZeroM was started by devingDev. Thanks from the original project to くりあ, Hibiscus, isage, Princess-of-Sleeping and CreepNT, and to m9kvita for the cheat menu and frame counter sources. The font renderer is by Rinnegatamante. `ZeroM/vita-rss-libdl` has its own license.

Not connected with Mojang, Microsoft, Sony or the authors of the Java mods whose ideas these machines follow.

## License

**No license has been chosen yet.** Until there is one, the usual copyright rules apply to everything without its own license file.
