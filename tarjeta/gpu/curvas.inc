// Mide en la tarjeta lo que tapan las letras y los trazos. En Windows usa programas-curvas.inc de generar.sh.
#if HAY_TARJETA
#include "curvas_gpu.inc"
#elif defined(_WIN32) && __has_include("programas-curvas.inc")
#include "programas-curvas.inc"
#define HAY_CURVAS_DX 1
#endif

#if HAY_TARJETA || defined(HAY_CURVAS_DX)
typedef struct { uint32_t ancho, alto, fila, figuras; float x, y, filtro; uint32_t n0, relleno[40]; } AjustesCurvas;
_Static_assert(sizeof(AjustesCurvas) == AJUSTES, "uniforme de curvas");
static struct { Paso paso; Caja lista[3], salida; bool listo; } Cur;

static void soltar_curvas(void) {
    for (int i = 0; i < 3; i++) g_soltar(&Cur.lista[i]);
    g_soltar(&Cur.salida);
    g_soltar_paso(&Cur.paso);
    memset(&Cur, 0, sizeof Cur);
}
// Solo crece: el renglón de otro cuadro casi siempre cabe en la misma caja.
static bool caja_curvas(Caja *c, uint64_t bytes) {
    if (c->r && c->bytes >= bytes) return true;
    g_soltar(c);
    if (g_caja(c, bytes)) return true;
    g_soltar(c);
    return false;
}
static bool iniciar_curvas(void) {
    if (EN_VULKAN) {
        snprintf(motivo, sizeof motivo, "con FORMIR_VULKAN los textos se dibujan en el procesador");
        return false;
    }
    if (Cur.listo) return true;
    if (!abrir_dispositivo()) return false;
    uint64_t inicio = ahora();
    if (!g_paso(&Cur.paso, "tapar_curvas", CODIGO(tapar_curvas, CURVAS))) { g_soltar_paso(&Cur.paso); return false; }
    contar_programa(inicio);
    return Cur.listo = true;
}
// Cuántos renglones van en un envío. Con muchas figuras se manda menos, para no detener la pantalla.
#define PUNTOS_CURVAS 4000000u

// `pedido`: ancho, alto, esquina x, esquina y y filtro.
uint32_t ft_curvas_tapar(const void *curvas, size_t nc, const void *indices, size_t ni, const void *figuras, size_t nf, const float *pedido, size_t np, float *out, size_t n) {
    if (np != 5 || !nc || !ni || !nf || !out || !(pedido[0] >= 1 && pedido[0] <= 3840) || !(pedido[1] >= 1 && pedido[1] <= 3840) || !(pedido[4] > 0) ||
        nc > (1u << 22) || ni > (1u << 24) || nf > 65536u || (uint64_t)pedido[0] * (uint64_t)pedido[1] != n) {
        snprintf(motivo, sizeof motivo, "curvas fuera de rango");
        return 0;
    }
    motivo[0] = 0;
    if (!iniciar_curvas()) {
        if (!motivo[0]) snprintf(motivo, sizeof motivo, "no se pudo preparar el programa de curvas");
        return 0;
    }
    const void *datos[3] = {curvas, indices, figuras};
    uint64_t bytes[3] = {nc * 24u, ni * 4u, nf * 48u};
    for (int i = 0; i < 3; i++) if (!caja_curvas(&Cur.lista[i], bytes[i]) || !g_poner(&Cur.lista[i], 0, datos[i], bytes[i])) return 0;
    if (!caja_curvas(&Cur.salida, (uint64_t)n * 4u)) return 0;
    AjustesCurvas a = {.ancho = (uint32_t)pedido[0], .alto = (uint32_t)pedido[1], .figuras = (uint32_t)nf, .x = pedido[2], .y = pedido[3], .filtro = pedido[4]};
    Caja *cajas[8] = {&Cur.lista[0], &Cur.lista[1], NULL, &Cur.lista[2], NULL, NULL, &Cur.salida, NULL};
    uint32_t tanda = (uint32_t)(PUNTOS_CURVAS / ((uint64_t)a.ancho * nf)) / 8u * 8u;
    if (tanda < 8u) tanda = 8u;
    for (; a.fila < a.alto; a.fila += tanda) {
        uint32_t filas = a.alto - a.fila < tanda ? a.alto - a.fila : tanda;
        if (detenido() || !g_correr(&Cur.paso, cajas, &a, 0, (a.ancho + 7u) / 8u, (filas + 7u) / 8u)) return 0;
    }
    return g_leer(&Cur.salida, out, (uint64_t)n * 4u);
}
#else
#ifdef _WIN32
static void soltar_curvas(void) {}
#endif
uint32_t ft_curvas_tapar(const void *curvas, size_t nc, const void *indices, size_t ni, const void *figuras, size_t nf, const float *pedido, size_t np, float *out, size_t n) {
    (void)curvas; (void)nc; (void)indices; (void)ni; (void)figuras; (void)nf; (void)pedido; (void)np; (void)out; (void)n;
#ifdef _WIN32
    snprintf(motivo, sizeof motivo, "falta programas-curvas.inc, ejecutar tarjeta/gpu/generar.sh");
#endif
    return 0;
}
#endif
