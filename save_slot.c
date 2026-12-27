/* AppRecipes.SaveSlot.asi 1.1.0: keep the saves of GTA San Andreas 1.0 US loadable.
 *
 * CLEO keeps the variables of its scripts in cleo_saves\cs<slot>.sav, and takes the slot from the last choice in the
 * save or load menu. An autosave is written without that menu, so its variables would go to the file of another save.
 * We set the slot from the name of the file that is being saved, and put the old value back after the save.
 *
 * We refuse a save while a mission script is running. The save contains the state of that script but not its code, so
 * the game crashes when it is loaded. The file is only opened inside GenericSave, so the old save stays as it was. */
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

/* Build with -DREFUSE_DURING_MISSION=0 for the version that allows saving during a mission. */
#ifndef REFUSE_DURING_MISSION
#define REFUSE_DURING_MISSION 1
#endif
#if REFUSE_DURING_MISSION
#define VERSION "1.1.0"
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
    }
    return TRUE;
}
