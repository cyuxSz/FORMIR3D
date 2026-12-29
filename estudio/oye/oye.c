// Toca un WAV por la salida normal de Windows sin detener la ventana. En otro sistema no suena y lo dice.
#include <stddef.h>
#include <stdint.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>

// `ruta` en UTF-8. Lo anterior se calla. Devuelve 1 si empezó a sonar.
uint32_t fs_toca(const uint8_t *ruta, size_t n) {
    wchar_t w[1024];
    PlaySoundW(NULL, NULL, 0);
    if (n == 0 || n > 3000) return 0;
    int k = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)ruta, (int)n, w, 1023);
    if (k <= 0) return 0;
    w[k] = 0;
    return PlaySoundW(w, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT) ? 1 : 0;
}

void fs_calla(void) { PlaySoundW(NULL, NULL, 0); }
#else
uint32_t fs_toca(const uint8_t *ruta, size_t n) { (void)ruta; (void)n; return 0; }
void fs_calla(void) {}
#endif
