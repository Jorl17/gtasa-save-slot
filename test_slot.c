/* Runs the add-on against the first bytes of the game's own save function, with a stand-in for the rest of it. Build
 * with the image base 0x400000. Argument: the path of gta_sa.exe. */
#include "save_slot.c"
static unsigned char g_space[0x900000];
static int g_seen = -1, g_argument, g_result, g_failures;
__attribute__((used)) static int body(int argument) { g_seen = *(signed char *)SELECTED_SLOT; g_argument = argument; return g_result; }
__attribute__((naked)) static void rest(void) {
    __asm__("addl $0x138, %esp\n pushl 4(%esp)\n call _body\n addl $4, %esp\n ret");
}
static void check(const char *what, int ok) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); g_failures += !ok; }
static int save(const char *name, int selected) {
    strcpy((char *)VALID_SAVE_NAME, name); *(signed char *)SELECTED_SLOT = (signed char)selected; g_seen = -9;
    return ((GenericSave)GENERIC_SAVE)(5);
}
static int g_written, g_removed, g_wrong;
static int count_list(void) {
    int n = 0;
    for (unsigned i = 0; i < PICKUP_COUNT; i++) n += ((Pickup *)PICKUPS)[i].type != TYPE_NONE;
    return n;
}
static unsigned char __cdecl write_list(void) { g_written = count_list(); return 1; }
static unsigned char __cdecl read_list(void) { return 1; }
static void __cdecl remove_one(int handle) {
    Pickup *p = &((Pickup *)PICKUPS)[handle & 0xFFFF];
    g_wrong += p->reference != (uint16_t)((unsigned)handle >> 16);
    p->type = TYPE_NONE;
    g_removed++;
}
static int call_at(const unsigned char *code) { return ((unsigned char(__cdecl *)(void))(code + 5 + *(const int32_t *)(code + 1)))(); }
int main(int argc, char **argv) {
    uintptr_t from = (uintptr_t)g_space;
    if (argc < 2 || from > GENERIC_SAVE || from + sizeof g_space < VALID_SAVE_NAME + 300) { printf("bad layout %p\n", (void *)from); return 2; }
    DWORD old; VirtualProtect(g_space, sizeof g_space, PAGE_EXECUTE_READWRITE, &old);
    check("other code there is left alone", !hook_generic_save() && !*(unsigned char *)GENERIC_SAVE);
    FILE *f = fopen(argv[1], "rb"); if (!f) return 2;
    fseek(f, (long)(GENERIC_SAVE - 0x400C00), SEEK_SET); if (fread((void *)GENERIC_SAVE, 1, 6, f) != 6) return 2; fclose(f);
    unsigned char *next = (unsigned char *)GENERIC_SAVE + 6; next[0] = 0xE9; *(int32_t *)(next + 1) = (int32_t)((unsigned char *)rest - (next + 5));
    snprintf(g_log, sizeof g_log, "%s.log", argv[0]);
    check("the game's own save function is the one we expect", hook_generic_save());
    g_result = 1;
    int r = save("C:\\User Files\\GTASAsf7.b", 0);
    check("an autosave in slot 7 uses slot 7", r == 1 && g_seen == 6 && g_argument == 5);
    check("the menu keeps its slot afterwards", *(signed char *)SELECTED_SLOT == 0);
    save("C:\\User Files\\GTASAsf8.b", 2); check("an autosave in slot 8 uses slot 8", g_seen == 7 && *(signed char *)SELECTED_SLOT == 2);
    save("C:\\User Files\\GTASAsf3.b", 2); check("a save from the menu is unchanged", g_seen == 2);
    save("GTASAsf1.B", 4); check("the extension can be in capitals", g_seen == 0);
    save("other.b", 4); check("an unknown name changes nothing", g_seen == 4);
    save("GTASAsf9.b", 4); check("slot 9 does not exist", g_seen == 4);
    save("", 4); check("an empty name changes nothing", g_seen == 4);
    g_result = 0; check("a failed save is reported as failed", save("GTASAsf7.b", 1) == 0 && *(signed char *)SELECTED_SLOT == 1);
    unsigned char *native = (unsigned char *)(uintptr_t)(SCRIPT_POOL + 74 * SCRIPT_SIZE), *thread = native + SCRIPT_SIZE;
    static unsigned char cleo[SCRIPT_SIZE];
    g_result = 1;
    *(unsigned char **)ACTIVE_SCRIPTS = thread; *(unsigned char **)thread = native;
    memcpy(native + SCRIPT_NAME, "drugs1", 7); native[SCRIPT_ATTACH_TYPE] = thread[SCRIPT_ATTACH_TYPE] = 0xFF;
    check("a save with only ordinary scripts is written", save("GTASAsf8.b", 0) == 1 && g_seen == 7);
    native[SCRIPT_IS_MISSION] = 1;
    check("an autosave during a mission is refused", save("GTASAsf8.b", 0) == 0 && g_seen == -9);
    check("a menu save during a mission is refused", save("GTASAsf1.b", 0) == 0 && g_seen == -9);
    check("the menu keeps its slot after a refusal", *(signed char *)SELECTED_SLOT == 0);
    native[SCRIPT_IS_EXTERNAL] = 1;
    check("a script the game leaves out of saves does not block one", save("GTASAsf8.b", 0) == 1);
    native[SCRIPT_IS_EXTERNAL] = 0; *(unsigned char **)thread = cleo; cleo[SCRIPT_IS_MISSION] = 1; cleo[SCRIPT_ATTACH_TYPE] = 0xFF;
    check("a CLEO script does not block a save", save("GTASAsf8.b", 0) == 1);
    *(unsigned char **)thread = NULL;
    check("saves work again after the mission", save("GTASAsf7.b", 0) == 1 && g_seen == 6);

    /* the icons of the houses that a mod sells */
    unsigned char *calls[] = {(unsigned char *)SAVE_PICKUPS_CALL, (unsigned char *)LOAD_PICKUPS_CALL}, *remove = (unsigned char *)REMOVE_PICKUP;
    void *functions[] = {(void *)write_list, (void *)read_list};
    check("without the calls of the game nothing changes", !hook_pickups());
    for (int i = 0; i < 2; i++) { calls[i][0] = 0xE8; *(int32_t *)(calls[i] + 1) = (int32_t)((unsigned char *)functions[i] - (calls[i] + 5)); }
    remove[0] = 0xE9; *(int32_t *)(remove + 1) = (int32_t)((unsigned char *)remove_one - (remove + 5));
    Pickup *list = (Pickup *)PICKUPS;
    for (int i = 0; i < 25; i++) list[500 + i] = (Pickup){.x = 2045, .y = -9809, .type = TYPE_PROPERTY_FOR_SALE, .reference = (uint16_t)(60000 + i)};
    list[7] = (Pickup){.x = 2528, .y = -14180, .type = TYPE_PROPERTY_FOR_SALE}; /* a house of the game */
    list[8] = (Pickup){.x = 2045, .y = -9809, .type = 3};                       /* another pickup at the same place */
    check("the calls are replaced", hook_pickups());
    check("a save has the other pickups and none of the 25 icons", call_at(calls[0]) == 1 && g_written == 2);
    check("the icons are still in the game after the save", count_list() == 27);
    check("loading an old save removes exactly the 25 icons", call_at(calls[1]) == 1 && count_list() == 2 && g_removed == 25 && !g_wrong);
    printf("%d failures\n", g_failures); return g_failures != 0;
}
