/* AppRecipes.SaveSlot.asi 1.2.0: keep the saves of GTA San Andreas 1.0 US loadable.
 *
 * CLEO keeps the variables of its scripts in cleo_saves\cs<slot>.sav, and takes the slot from the last choice in the
 * save or load menu. An autosave is written without that menu, so its variables would go to the file of another save.
 * We set the slot from the name of the file that is being saved, and put the old value back after the save.
 *
 * We refuse a save while a mission script is running. The save contains the state of that script but not its code, so
 * the game crashes when it is loaded. The file is only opened inside GenericSave, so the old save stays as it was.
 *
 * Enterable Hidden Interiors sells three houses. Its script removes the icons of these houses before a save from the menu, and
 * makes new ones after loading. A save without the menu contains the icons, so each load adds more of them at the same place.
 * Whoever walks into them pays for every one, and the script does not notice, because it knows only its own. We leave these
 * icons out of every save, and remove the ones that are in older saves after loading. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "plugin_log.h"
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* GTA SA 1.0 US. */
#define GENERIC_SAVE 0x5D13E0u   /* CGenericGameStorage::GenericSave(int), cdecl, returns bool */
#define VALID_SAVE_NAME 0xC16DB8u /* CGenericGameStorage::ms_ValidSaveName, "...\GTASAsf<1-8>.b" */
#define SELECTED_SLOT 0xBA68A7u  /* FrontEndMenuManager.m_nSelectedSaveGame, 0 to 7 (char) */
#define SAVE_NAME_SIZE 260
#define ACTIVE_SCRIPTS 0xA8B42Cu /* CTheScripts::pActiveScripts, first CRunningScript of a linked list */
#define SCRIPT_POOL 0xA8B430u    /* CTheScripts::ScriptsArray, 96 scripts of 0xE0 bytes. CLEO scripts are elsewhere. */
#define SCRIPT_SIZE 0xE0u
#define SCRIPT_COUNT 96u
#define SCRIPT_NAME 0x08
#define SCRIPT_IS_EXTERNAL 0xC7  /* scripts with this flag, or an attach type other than -1, are not saved */
#define SCRIPT_ATTACH_TYPE 0xC9
#define SCRIPT_IS_MISSION 0xDC

/* The list of pickups, and the calls in GenericSave and GenericLoad that write and read it. */
#define PICKUPS 0x9788C0u        /* CPickups::aPickUps */
#define PICKUP_COUNT 620u
#define SAVE_PICKUPS_CALL 0x5D150Cu
#define LOAD_PICKUPS_CALL 0x5D1934u
#define REMOVE_PICKUP 0x4573D0u  /* CPickups::RemovePickUp(int handle), cdecl */
enum { TYPE_NONE = 0, TYPE_LOCKED_PROPERTY = 17, TYPE_PROPERTY_FOR_SALE = 18 };

/* Build with -DREFUSE_DURING_MISSION=0 for the version that allows saving during a mission. */
#ifndef REFUSE_DURING_MISSION
#define REFUSE_DURING_MISSION 1
#endif
#if REFUSE_DURING_MISSION
#define VERSION "1.2.0"
#else
#define VERSION "1.0.1"
#endif

typedef unsigned char (*GenericSave)(int);

/* sub esp, 138h: the first instruction of GenericSave, which we replace with a jump. */
static const unsigned char g_expected[6] = {0x81, 0xEC, 0x38, 0x01, 0x00, 0x00};
static GenericSave g_generic_save;
static char g_log[MAX_PATH];

static void log_line(const char *format, ...) {
    va_list args;
    va_start(args, format);
    plugin_log_v(g_log, format, args);
    va_end(args);
}

/* CPickup. The position is in eighths of a metre. */
typedef struct {
    float revenue;
    void *object;
    uint32_t ammo, regeneration_time;
    int16_t x, y, z;
    uint16_t money_per_day, model, reference;
    uint8_t type, flags, unused[2];
} Pickup;
_Static_assert(sizeof(Pickup) == 32, "the size of CPickup in the game");
typedef unsigned char(__cdecl *PickupFile)(void);
static PickupFile g_save_pickups, g_load_pickups;

/* The houses of Enterable Hidden Interiors: Mulholland, Richman and Bayside. */
static const struct { int16_t x, y; } g_houses[] = {{11977, -5554}, {2045, -9809}, {-18798, 19369}};

static int is_house_icon(const Pickup *p) {
    if (p->type != TYPE_LOCKED_PROPERTY && p->type != TYPE_PROPERTY_FOR_SALE) return 0;
    for (size_t i = 0; i < sizeof g_houses / sizeof *g_houses; i++)
        if (p->x == g_houses[i].x && p->y == g_houses[i].y) return 1;
    return 0;
}

/* The icons stay in the game. They only are not in the list while it is written. */
static unsigned char __cdecl save_pickups_hook(void) {
    static uint8_t type[PICKUP_COUNT];
    Pickup *list = (Pickup *)PICKUPS;
    for (unsigned i = 0; i < PICKUP_COUNT; i++) {
        type[i] = is_house_icon(&list[i]) ? list[i].type : TYPE_NONE;
        if (type[i]) list[i].type = TYPE_NONE;
    }
    unsigned char result = g_save_pickups();
    for (unsigned i = 0; i < PICKUP_COUNT; i++)
        if (type[i]) list[i].type = type[i];
    return result;
}

static unsigned char __cdecl load_pickups_hook(void) {
    unsigned char result = g_load_pickups();
    const Pickup *list = (const Pickup *)PICKUPS;
    int removed = 0;
    for (unsigned i = 0; i < PICKUP_COUNT; i++) {
        if (!is_house_icon(&list[i])) continue;
        ((void(__cdecl *)(int))REMOVE_PICKUP)((int)((unsigned)list[i].reference << 16 | i));
        removed++;
    }
    if (removed) log_line("Removed %d old icons of the houses of Enterable Hidden Interiors from this game.", removed);
    return result;
}

/* Returns the function that was called there, or NULL when there is no call. */
static void *replace_call(uintptr_t at, void *ours) {
    unsigned char *code = (unsigned char *)at;
    DWORD protection;
    if (code[0] != 0xE8 || !VirtualProtect(code, 5, PAGE_EXECUTE_READWRITE, &protection)) return NULL;
    int32_t offset;
    memcpy(&offset, code + 1, sizeof offset);
    void *before = code + 5 + offset;
    offset = (int32_t)((unsigned char *)ours - (code + 5));
    memcpy(code + 1, &offset, sizeof offset);
    VirtualProtect(code, 5, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), code, 5);
    return before;
}

static int hook_pickups(void) {
    if (*(const unsigned char *)SAVE_PICKUPS_CALL != 0xE8 || *(const unsigned char *)LOAD_PICKUPS_CALL != 0xE8) return 0;
    g_save_pickups = (PickupFile)replace_call(SAVE_PICKUPS_CALL, (void *)save_pickups_hook);
    g_load_pickups = (PickupFile)replace_call(LOAD_PICKUPS_CALL, (void *)load_pickups_hook);
    return g_save_pickups && g_load_pickups;
}

/* Returns the slot, 0 to 7, of a path that ends with "<1-8>.b", or -1. */
static int slot_of(const char *path) {
    size_t n = strnlen(path, SAVE_NAME_SIZE);
    if (n < 3 || n == SAVE_NAME_SIZE || _stricmp(path + n - 2, ".b")) return -1;
    char digit = path[n - 3];
    return digit >= '1' && digit <= '8' ? digit - '1' : -1;
}

/* Returns the game's running mission script that would go into a save, or NULL. */
static const unsigned char *running_mission(void) {
    const unsigned char *script = *(const unsigned char **)ACTIVE_SCRIPTS;
    for (int i = 0; script && i < 1024; i++, script = *(const unsigned char **)script) {
        if ((uintptr_t)script - SCRIPT_POOL >= SCRIPT_SIZE * SCRIPT_COUNT) continue;
        if (script[SCRIPT_IS_MISSION] && !script[SCRIPT_IS_EXTERNAL] && script[SCRIPT_ATTACH_TYPE] == 0xFF) return script;
    }
    return NULL;
}

static unsigned char generic_save_hook(int unused) {
    /* The autosave mod tries again on every frame, so we log a refusal once until the next save. */
    static int refused;
    const unsigned char *mission = REFUSE_DURING_MISSION ? running_mission() : NULL;
    if (mission) {
        if (!refused) log_line("Save refused: the mission %.8s is running.", (const char *)mission + SCRIPT_NAME);
        refused = 1;
        return 0;
    }
    refused = 0;
    volatile signed char *selected = (volatile signed char *)SELECTED_SLOT;
    signed char before = *selected;
    int slot = slot_of((const char *)VALID_SAVE_NAME);
    if (slot >= 0) *selected = (signed char)slot;
    unsigned char result = g_generic_save(unused);
    *selected = before;
    if (slot < 0) log_line("Save with an unexpected file name, slot left at %d.", before + 1);
    else log_line("Save %d: %s, the slot in the menu was %d.", slot + 1, result ? "written" : "failed", before + 1);
    return result;
}

/* Returns whether GenericSave had the code we expect and is now replaced. */
static int hook_generic_save(void) {
    unsigned char *code = (unsigned char *)GENERIC_SAVE;
    if (memcmp(code, g_expected, sizeof g_expected)) return 0;
    unsigned char *original = VirtualAlloc(NULL, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    DWORD protection;
    if (!original || !VirtualProtect(code, 6, PAGE_EXECUTE_READWRITE, &protection)) return 0;
    memcpy(original, code, 6);
    original[6] = 0xE9;
    *(int32_t *)(original + 7) = (int32_t)((code + 6) - (original + 11));
    g_generic_save = (GenericSave)(void *)original;
    code[0] = 0xE9;
    *(int32_t *)(code + 1) = (int32_t)((unsigned char *)generic_save_hook - (code + 5));
    code[5] = 0x90;
    VirtualProtect(code, 6, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), code, 6);
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        char path[MAX_PATH];
        DWORD n = GetModuleFileNameA(self, path, MAX_PATH);
        while (n > 0 && path[n - 1] != '\\') n--;
        path[n] = 0;
        snprintf(g_log, sizeof g_log, "%sAppRecipes.SaveSlot.log", path);
        log_line(hook_generic_save() ? "App Recipes Save Slot " VERSION ": on." : "The save function is not what we expect: off.");
        if (!hook_pickups()) log_line("The functions for pickups are not what we expect, so the icons of houses stay as they are.");
    }
    return TRUE;
}
