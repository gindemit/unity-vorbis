#ifndef _OPEN_FILE_H_
#define _OPEN_FILE_H_

#include <stdio.h>

/* File paths are passed to the plugin in UTF-8. fopen accepts that everywhere except on
   Windows, where it expects the system code page and garbles other characters. */
#ifdef _WIN32

#include <stdlib.h>
#include <wchar.h>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

static FILE* open_file_utf8(const char* file_path, const char* mode) {
    wchar_t wide_mode[8];
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, mode, -1, wide_mode, 8) == 0) {
        return NULL;
    }
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, file_path, -1, NULL, 0);
    if (length == 0) {
        return NULL;
    }
    wchar_t* wide_path = (wchar_t*)malloc(sizeof(wchar_t) * length);
    if (wide_path == NULL) {
        return NULL;
    }
    FILE* file = NULL;
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, file_path, -1, wide_path, length) != 0) {
        file = _wfopen(wide_path, wide_mode);
    }
    free(wide_path);
    return file;
}

#else

#define open_file_utf8 fopen

#endif

#endif // !_OPEN_FILE_H_
