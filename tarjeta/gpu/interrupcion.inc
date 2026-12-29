// Solo la entrada de la línea de órdenes instala el manejador. El productor
// consulta la marca entre cuadros. Nunca se escribe ni se toca la GPU aquí.
#ifdef _WIN32
static volatile LONG detener_serie;
static BOOL WINAPI recibir_corte(DWORD evento) {
    if (evento != CTRL_C_EVENT && evento != CTRL_BREAK_EVENT) return FALSE;
    InterlockedExchange(&detener_serie, 1);
    return TRUE;
}
uint32_t ft_observar_corte(uint32_t activar) {
    if (activar) InterlockedExchange(&detener_serie, 0);
    if (!GetConsoleCP()) return 1; // Proceso sin consola.
    return SetConsoleCtrlHandler(recibir_corte, activar != 0) != 0;
}
uint32_t ft_hay_corte(void) { return InterlockedCompareExchange(&detener_serie, 0, 0) != 0; }
#else
#include <signal.h>
static volatile sig_atomic_t detener_serie;
static struct sigaction anterior_int;
static void recibir_corte(int signo) { (void)signo; detener_serie = 1; }
uint32_t ft_observar_corte(uint32_t activar) {
    if (!activar) return sigaction(SIGINT, &anterior_int, NULL) == 0;
    detener_serie = 0;
    struct sigaction accion = {.sa_handler = recibir_corte, .sa_flags = SA_RESTART};
    sigemptyset(&accion.sa_mask);
    return sigaction(SIGINT, &accion, &anterior_int) == 0;
}
uint32_t ft_hay_corte(void) { return detener_serie != 0; }
#endif
