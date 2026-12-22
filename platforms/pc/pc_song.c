/* Songs through Media Foundation (D-CRR-12). See pc_song.h. */

#ifdef _WIN32

#define COBJMACROS
#define INITGUID

#include "pc_song.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#define STREAM ((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM)

/* Loaded by hand: Windows N comes without them, and the game has to start
 * there too. */
typedef HRESULT(WINAPI *startup_fn)(ULONG, DWORD);
typedef HRESULT(WINAPI *shutdown_fn)(void);
typedef HRESULT(WINAPI *media_type_fn)(IMFMediaType **);
typedef HRESULT(WINAPI *reader_fn)(LPCWSTR, IMFAttributes *,
                                   IMFSourceReader **);

static FARPROC entry(HMODULE dll, const char *name)
{
    return dll != NULL ? GetProcAddress(dll, name) : NULL;
}

/* Ask for 44.1 kHz stereo 16 bit; 1 when that is what comes out. */
static int set_format(IMFSourceReader *reader, media_type_fn create)
{
    IMFMediaType *type = NULL;
    UINT32 hz = 0, channels = 0, bits = 0;
    HRESULT hr = create(&type);

    if (FAILED(hr)) {
        return 0;
    }
    IMFMediaType_SetGUID(type, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio);
    IMFMediaType_SetGUID(type, &MF_MT_SUBTYPE, &MFAudioFormat_PCM);
    IMFMediaType_SetUINT32(type, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    IMFMediaType_SetUINT32(type, &MF_MT_AUDIO_NUM_CHANNELS, 2);
    IMFMediaType_SetUINT32(type, &MF_MT_AUDIO_SAMPLES_PER_SECOND, PC_SONG_HZ);
    hr = IMFSourceReader_SetCurrentMediaType(reader, STREAM, NULL, type);
    IMFMediaType_Release(type);
    type = NULL;
    if (FAILED(hr) ||
        FAILED(IMFSourceReader_GetCurrentMediaType(reader, STREAM, &type))) {
        return 0;
    }
    IMFMediaType_GetUINT32(type, &MF_MT_AUDIO_SAMPLES_PER_SECOND, &hz);
    IMFMediaType_GetUINT32(type, &MF_MT_AUDIO_NUM_CHANNELS, &channels);
    IMFMediaType_GetUINT32(type, &MF_MT_AUDIO_BITS_PER_SAMPLE, &bits);
    IMFMediaType_Release(type);
    return hz == PC_SONG_HZ && channels == 2 && bits == 16;
}

/* Everything the reader has, appended; the size in bytes, 0 on an error. */
static size_t read_all(IMFSourceReader *reader, uint8_t **data)
{
    size_t size = 0, room = 0;

    for (;;) {
        IMFSample *sample = NULL;
        IMFMediaBuffer *buffer = NULL;
        BYTE *bytes = NULL;
        DWORD flags = 0, length = 0;
        int ok = 1;

        if (FAILED(IMFSourceReader_ReadSample(reader, STREAM, 0, NULL, &flags,
                                              NULL, &sample)) ||
            (flags & MF_SOURCE_READERF_ERROR) != 0) {
            return 0;
        }
        if (sample != NULL) {
            ok = SUCCEEDED(IMFSample_ConvertToContiguousBuffer(sample,
                                                               &buffer)) &&
                 SUCCEEDED(IMFMediaBuffer_Lock(buffer, &bytes, NULL, &length));
            if (ok && size + length > room) {
                uint8_t *more;

                room = (size + length) * 2;
                more = realloc(*data, room);
                ok = more != NULL;
                *data = ok ? more : *data;
            }
            if (ok) {
                memcpy(*data + size, bytes, length);
                size += length;
            }
            if (bytes != NULL) {
                IMFMediaBuffer_Unlock(buffer);
            }
            if (buffer != NULL) {
                IMFMediaBuffer_Release(buffer);
            }
            IMFSample_Release(sample);
        }
        if (!ok) {
            return 0;
        }
        if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0) {
            return size;
        }
    }
}

size_t pc_song_decode(const char *path, int16_t **samples)
{
    HMODULE plat = LoadLibraryA("mfplat.dll");
    HMODULE readwrite = LoadLibraryA("mfreadwrite.dll");
    startup_fn startup = (startup_fn)(void *)entry(plat, "MFStartup");
    shutdown_fn shutdown = (shutdown_fn)(void *)entry(plat, "MFShutdown");
    media_type_fn create =
        (media_type_fn)(void *)entry(plat, "MFCreateMediaType");
    reader_fn open =
        (reader_fn)(void *)entry(readwrite, "MFCreateSourceReaderFromURL");
    IMFSourceReader *reader = NULL;
    WCHAR wide[1024];
    uint8_t *data = NULL;
    size_t size = 0;
    HRESULT com;

    *samples = NULL;
    if (startup == NULL || shutdown == NULL || create == NULL ||
        open == NULL ||
        MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, 1024) == 0) {
        return 0;
    }
    com = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (SUCCEEDED(startup(MF_VERSION, MFSTARTUP_LITE))) {
        if (SUCCEEDED(open(wide, NULL, &reader))) {
            if (set_format(reader, create)) {
                size = read_all(reader, &data);
            }
            IMFSourceReader_Release(reader);
        }
        shutdown();
    }
    if (SUCCEEDED(com)) {
        CoUninitialize();
    }
    if (size < 4) {
        free(data);
        return 0;
    }
    *samples = (int16_t *)(void *)data;
    return size / 4;
}

#endif /* _WIN32 */
