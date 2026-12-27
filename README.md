# Save Slot

Keeps saves loadable: scripts are saved in the right file, and the game does not save during a mission.

An add-on for GTA San Andreas. It is part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game. That repository lists all the parts.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). Other versions have other addresses, and Steam and Rockstar copies must be downgraded first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [CLEO](https://github.com/cleolibrary/CLEO4) 4.4.4.
- Useful with an autosave mod.

## Install

1. Install everything under "What you need".
2. Build the add-on, see "Build". There are no ready builds here yet.
3. Close the game and put the `.asi` file into a new folder in `modloader`, for example `modloader/Save Slot/`.
4. Start the game. The `.log` file next to the add-on says whether it works. To remove the add-on, delete the file again.

I install my own setup with [App Recipes](https://github.com/Jorl17/app-recipes), my personal tool that puts a whole modded game together from a recipe. You do not need it for this add-on.

## How it works

AppRecipes.SaveSlot.asi 1.1.0: keep the saves of GTA San Andreas 1.0 US loadable.

CLEO keeps the variables of its scripts in cleo_saves\cs<slot>.sav, and takes the slot from the last choice in the
save or load menu. An autosave is written without that menu, so its variables would go to the file of another save.
We set the slot from the name of the file that is being saved, and put the old value back after the save.

We refuse a save while a mission script is running. The save contains the state of that script but not its code, so
the game crashes when it is loaded. The file is only opened inside GenericSave, so the old save stays as it was.

## Addresses

What we read, call or change in `gta_sa.exe` 1.0 US, with the names from the source:

| Address | Name | |
|---|---|---|
| `0x5D13E0` | `GENERIC_SAVE` | CGenericGameStorage::GenericSave(int), cdecl, returns bool |
| `0xA8B42C` | `ACTIVE_SCRIPTS` | CTheScripts::pActiveScripts, first CRunningScript of a linked list |
| `0xA8B430` | `SCRIPT_POOL` | CTheScripts::ScriptsArray, 96 scripts of 0xE0 bytes. CLEO scripts are elsewhere. |
| `0xBA68A7` | `SELECTED_SLOT` | FrontEndMenuManager.m_nSelectedSaveGame, 0 to 7 (char) |
| `0xC16DB8` | `VALID_SAVE_NAME` | CGenericGameStorage::ms_ValidSaveName, "...\GTASAsf<1-8>.b" |

## Build

`sh build.sh`, with the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (i686) in `PATH`.

Tests: `test_slot.c`. The comment at the top of each one says how to run it.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods to their authors. This project has no connection to them.
