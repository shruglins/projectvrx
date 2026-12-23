/* The saved records on the PC (D-REC-1). See pc_records.h. Windows only. */

#include "pc_records.h"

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

int pc_records_load(vrx_records *records)
{
    uint8_t bytes[VRX_RECORDS_SAVE_BYTES];
    char path[MAX_PATH + 32];
    size_t got;
    FILE *f;

    if (!save_path("\\records.sav", path, sizeof path)) {
        return 0;
    }
    f = fopen(path, "rb");
    if (f == NULL) {
        return 0;
    }
    got = fread(bytes, 1, sizeof bytes, f);
    fclose(f);
    return vrx_records_load(records, bytes, got);
}

int pc_records_store(const vrx_records *records)
{
    uint8_t bytes[VRX_RECORDS_SAVE_BYTES];
    char dir[MAX_PATH + 32], path[MAX_PATH + 32], temp[MAX_PATH + 32];
    FILE *f;
    int ok;

    if (!save_path("", dir, sizeof dir) ||
        !save_path("\\records.sav", path, sizeof path) ||
        !save_path("\\records.tmp", temp, sizeof temp)) {
        return 0;
    }
    CreateDirectoryA(dir, NULL); /* fails when it is there: fine */
    vrx_records_save(records, bytes);
    f = fopen(temp, "wb");
    if (f == NULL) {
        return 0;
    }
    ok = fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;
    ok = fclose(f) == 0 && ok;
    return ok && MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING |
                                             MOVEFILE_WRITE_THROUGH) != 0;
}
