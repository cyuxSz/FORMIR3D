// Las decisiones y la lista viven en la tarjeta. Solo vuelven cinco enteros por
// ronda y, al terminar, la cuenta y el error de cada zona.
static struct {
    Paso mano, unidad, estimar, compactar;
    Caja orden;
    uint32_t ancho, alto, total, activas, candidatas;
    uint64_t elegir_us, preparar_us, pruebas, indirectos;
} Z;

static void z_cerrar(void) {
    g_soltar_paso(&Z.mano); g_soltar_paso(&Z.unidad);
    g_soltar_paso(&Z.estimar); g_soltar_paso(&Z.compactar);
    g_soltar(&Z.orden);
    memset(&Z, 0, sizeof Z);
}

#if HAY_ZONAS
static bool z_preparar(void) {
    if (!Z.mano.paso && !g_paso(&Z.mano, "por_zonas", CODIGO(por_zonas, RAYOS, MATERIA, CAMINO, POR_ZONAS))) return false;
    if (!Z.estimar.paso && !g_paso(&Z.estimar, "estimar", CODIGO(estimar, ELEGIR))) return false;
    if (!Z.compactar.paso && !g_paso(&Z.compactar, "compactar", CODIGO(compactar, ELEGIR))) return false;
#ifdef _WIN32
    if (R.disp && !Z.unidad.paso && !g_paso(&Z.unidad, "por_zonas_tarjeta", CODIGO(por_zonas_tarjeta))) return false;
    if (!Z.orden.r && !g_caja(&Z.orden, 20)) return false;
#else
    if (!Z.orden.r) {
        Z.orden.r = caja(G, 20, WGPUBufferUsage_Storage | WGPUBufferUsage_Indirect | WGPUBufferUsage_CopyDst | WGPUBufferUsage_CopySrc);
        if (!Z.orden.r || fallo) return false;
        Z.orden.bytes = 20;
    }
#endif
    return true;
}

uint32_t ft_luz_adaptar(uint32_t ancho, uint32_t alto, const float *previo, size_t n) {
    uint64_t t = ahora(), puntos = (uint64_t)ancho * alto;
    if (!L.abierta || !puntos || puntos > UINT32_MAX / 16 || n != ((ancho + 15) / 16) * ((alto + 15) / 16)) return 0;
    if (!z_preparar()) { z_cerrar(); return 0; }
    if (!empezar_cuadro((15 * puntos + 5 * n) * 4)) return 0;
    Z.ancho = ancho; Z.alto = alto; Z.total = (uint32_t)n;
    if (!g_poner(&L.suma, (15 * puntos + 3 * n) * 4, previo, n * 4)) return 0;
    Z.preparar_us = ahora() - t;
    return 1;
}

uint32_t ft_luz_elegir(uint32_t van, float ruido, float ganancia, float contraste, float blanco) {
    if (!Z.total || !van || (van & 1) || !(ruido > 0)) return 0;
    uint64_t t = ahora();
    struct {
        uint32_t ancho, alto, van, zonas;
        float ruido, ganancia, contraste, blanco;
        uint32_t resto[40];
    } c = {Z.ancho, Z.alto, van, Z.total, ruido, ganancia, contraste, blanco, {0}};
    uint32_t nx = (Z.ancho + 15) / 16, ny = (Z.alto + 15) / 16;
    uint32_t orden[5] = {0, 4 * ((Z.total + 65534) / 65535), 1, 0, 0};
    Caja *cajas[8] = {[7] = &L.suma};
    if (!g_correr(&Z.estimar, cajas, &c, 0, nx, ny)) return 0;
    cajas[6] = &Z.orden;
    if (!g_poner(&Z.orden, 0, orden, sizeof orden) ||
        !g_correr(&Z.compactar, cajas, &c, 0, (nx + 7) / 8, (ny + 7) / 8) ||
        !g_leer(&Z.orden, orden, sizeof orden) || orden[3] > Z.total) return 0;
    Z.activas = orden[3]; Z.candidatas = orden[4];
    Z.pruebas++; Z.elegir_us += ahora() - t;
    return 1;
}

uint32_t ft_luz_mapa(float *out, size_t n) {
    uint64_t t = ahora();
    bool bien = Z.total && n == 3 * Z.total &&
        g_leer_desde(&L.suma, out, n * 4, (uint64_t)60 * Z.ancho * Z.alto);
    Z.elegir_us += ahora() - t;
    return bien;
}
#else
#include "sin-zonas.inc"
#endif
