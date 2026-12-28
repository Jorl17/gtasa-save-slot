# Save Slot

Protects your save files. The data of [CLEO](https://github.com/cleolibrary/CLEO4) scripts is always saved with the right save, and the game does not save during a mission, because such a save crashes when you load it. If you use [Enterable Hidden Interiors Repatched](https://libertycity.net/files/gta-san-andreas/222241-enterable-hidden-interiors-repatched.html), you also no longer pay several times when you buy one of the houses. This add-on is mostly useful with an autosave mod.

This is one part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). If you have the Steam or the Rockstar version, downgrade it to 1.0 US first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [CLEO](https://github.com/cleolibrary/CLEO4) 4.4.4.
- Optional: an autosave mod.
- Optional: [Enterable Hidden Interiors Repatched](https://libertycity.net/files/gta-san-andreas/222241-enterable-hidden-interiors-repatched.html) 4.0.
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), to build the add-on. There is no finished file to download yet.

## Install

1. Install everything under "What you need".
2. Download this repository and build the add-on, see [Build and tests](#build-and-tests). You get the file `AppRecipes.SaveSlot.asi`.
3. Close the game. Make a new folder in `modloader`, for example `modloader/Save Slot`, and copy `AppRecipes.SaveSlot.asi` into it.
4. Start the game. Then open `AppRecipes.SaveSlot.log`, which is in the same folder. The line `App Recipes Save Slot 1.2.0: on.` means that the add-on works.

To remove the add-on, delete that folder.

I normally install my whole game with [App Recipes](https://github.com/Jorl17/app-recipes), my personal installer. You do not need it here.

## How it works

**The data of scripts.** [CLEO](https://github.com/cleolibrary/CLEO4) stores the variables of scripts in `cleo_saves\cs<slot>.sav`. The number of the slot is the last choice in the save or load menu. An autosave is written without that menu, so the variables would go into the file of another save. During a save, we set the slot from the name of the save file, and put the old value back afterwards.

**Saves during a mission.** In a save is the state of a running mission script, but not the code, so the game crashes when it is loaded. We refuse a save while a mission script is running. The save file is opened only later in the same function, so your old save stays as it was.

**The houses of [Enterable Hidden Interiors](https://libertycity.net/files/gta-san-andreas/222241-enterable-hidden-interiors-repatched.html).** That mod sells three houses, in Mulholland, Richman and Bayside. Its script removes the icons of these houses before a save from the menu and makes new ones after loading. A save without the menu, such as an autosave, contains the icons, so each load adds more of them at the same place. When you walk into them, you pay for every one, and you do not get the house, because the script works only with the last icon. We leave these icons out of every save, and after loading we remove those that are in an older save. Without that mod, there is nothing to remove.

In the log, there is a line for each save with the slot, one when we refused a save, and one when we removed old icons. To allow saves during a mission, add `-DREFUSE_DURING_MISSION=0` to the command in `build.sh`.

### Addresses in gta_sa.exe 1.0 US

We read, call or change these addresses:

| Address | Name in the source | What it is |
|---|---|---|
| `0x4573D0` | `REMOVE_PICKUP` | CPickups::RemovePickUp(int handle), cdecl |
| `0x5D13E0` | `GENERIC_SAVE` | CGenericGameStorage::GenericSave(int), cdecl, returns bool |
| `0x5D150C` | `SAVE_PICKUPS_CALL` | the call in GenericSave that writes the list of pickups |
| `0x5D1934` | `LOAD_PICKUPS_CALL` | the call in GenericLoad that reads the list of pickups |
| `0x9788C0` | `PICKUPS` | CPickups::aPickUps, the list of the 620 pickups, which contains the icons of houses |
| `0xA8B42C` | `ACTIVE_SCRIPTS` | CTheScripts::pActiveScripts, first CRunningScript of a linked list |
| `0xA8B430` | `SCRIPT_POOL` | CTheScripts::ScriptsArray, 96 scripts of 0xE0 bytes. [CLEO](https://github.com/cleolibrary/CLEO4) scripts are elsewhere. |
| `0xBA68A7` | `SELECTED_SLOT` | FrontEndMenuManager.m_nSelectedSaveGame, 0 to 7 (char) |
| `0xC16DB8` | `VALID_SAVE_NAME` | CGenericGameStorage::ms_ValidSaveName, "...\GTASAsf<1-8>.b" |

## Build and tests

Put the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in `PATH` and run this in a shell such as [Git Bash](https://git-scm.com/downloads):

    sh build.sh

The test runs the start of the save function of your own `gta_sa.exe`, with a stand-in for the rest of it. It does not start the game and writes no save:

    test_slot.exe <gta_sa.exe>

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods belong to their authors. This project has no connection to them.
