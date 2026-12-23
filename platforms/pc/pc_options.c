/* The saved options on the PC (D-TRN-1). See pc_options.h. Windows only. */

#include "pc_options.h"

#include <stdio.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* "<APPDATA>\\ProjectVRX<tail>"; 0 without APPDATA or when too long. */
static int save_path(const char *tail, char *out, size_t cap)
{
    char base[MAX_PATH];
    DWORD len = GetEnvironmentVariableA("APPDATA", base, sizeof base);
    int n;

    if (len == 0 || len >= sizeof base) {
        return 0;
    }
    n = snprintf(out, cap, "%s\\ProjectVRX%s", base, tail);
    return n > 0 && (size_t)n < cap;
}

int pc_options_load(vrx_options *options)
{
    uint8_t bytes[VRX_OPTIONS_SAVE_BYTES];
    char path[MAX_PATH + 32];
    size_t got;
    FILE *f;

    if (!save_path("\\options.sav", path, sizeof path)) {
        return 0;
    }
    f = fopen(path, "rb");
    if (f == NULL) {
        return 0;
    }
    got = fread(bytes, 1, sizeof bytes, f);
    fclose(f);
    return got == sizeof bytes && vrx_options_load(options, bytes);
}

int pc_options_store(const vrx_options *options)
{
    uint8_t bytes[VRX_OPTIONS_SAVE_BYTES];
    char dir[MAX_PATH + 32], path[MAX_PATH + 32], temp[MAX_PATH + 32];
    FILE *f;
    int ok;

    if (!save_path("", dir, sizeof dir) ||
        !save_path("\\options.sav", path, sizeof path) ||
        !save_path("\\options.tmp", temp, sizeof temp)) {
        return 0;
    }
    CreateDirectoryA(dir, NULL); /* fails when it is there: fine */
    vrx_options_save(options, bytes);
    f = fopen(temp, "wb");
    if (f == NULL) {
        return 0;
    }
    ok = fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;
    ok = fclose(f) == 0 && ok;
    return ok && MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING |
                                             MOVEFILE_WRITE_THROUGH) != 0;
}
