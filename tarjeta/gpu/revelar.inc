// Revelado en la tarjeta (derrame, color y 8 bits). En Windows usa programas-revelar.inc de generar.sh.
#if defined(_WIN32) && __has_include("programas-revelar.inc")
#include "programas-revelar.inc"
#define HAY_REVELAR_DX 1
#endif

#if HAY_TARJETA || defined(HAY_REVELAR_DX)
typedef struct {
    uint32_t ancho, alto, semilla_baja, semilla_alta;
    float muestras, umbral, resplandor, vineta;
    float calor[3], saturacion;
    float oscuro[3], contraste;
    float claro[3], pivote;
    float grano;
    uint32_t solo_halo, n0, n1;
} ReveladoPedido;
_Static_assert(sizeof(ReveladoPedido) == 96, "pedido de revelado");

typedef struct {
    uint32_t w, h, fase, modo;
    uint32_t src_w, src_h, dst_w, dst_h;
    uint32_t src_off, dst_off, salto, n0;
    float inv_n, umbral, fuerza_halo, vineta;
    float calor_r, calor_g, calor_b, saturacion;
    float oscuro_r, oscuro_g, oscuro_b, contraste;
    float claro_r, claro_g, claro_b, pivote;
    float grano;
    uint32_t semilla_lo, semilla_hi, solo_halo;
    uint32_t relleno[16];
} AjustesRevelar;
_Static_assert(sizeof(AjustesRevelar) == AJUSTES, "uniforme de revelar");

typedef struct { uint32_t w, h, off; } NivelHalo;

static struct {
    Paso paso;
    Caja salida, halo, entrada;
    Caja *ultimo_halo;
    uint32_t halo_w, halo_h, inicio_halo;
    bool listo, halo_valido;
} Rev;

static void soltar_revelar(void) {
    g_soltar(&Rev.salida);
    g_soltar(&Rev.halo);
    g_soltar(&Rev.entrada);
    g_soltar_paso(&Rev.paso);
    memset(&Rev, 0, sizeof Rev);
}

static uint64_t bytes_revelado(void) {
    return Rev.salida.bytes + Rev.entrada.bytes + Rev.halo.bytes;
}

static void nuevo_revelado(uint32_t w, uint32_t h, bool video) {
    Rev.halo_valido = false;
    Rev.ultimo_halo = NULL;
    g_soltar(&Rev.entrada);
    if (video || Rev.salida.bytes != (uint64_t)w*h*4u) g_soltar(&Rev.halo);
    if (Rev.salida.bytes != (uint64_t)w*h*4u) g_soltar(&Rev.salida);
}

static uint32_t armar_niveles_halo(uint32_t w, uint32_t h, NivelHalo niv[7], uint32_t *total_floats) {
    uint32_t n = 0, off = 0, cw = w, ch = h;
    do {
        cw = cw > 1u ? cw / 2u : 1u;
        ch = ch > 1u ? ch / 2u : 1u;
        niv[n].w = cw;
        niv[n].h = ch;
        niv[n].off = off;
        off += cw * ch * 3u;
        n++;
    } while (n < 7u && cw > 8u && ch > 8u);
    *total_floats = off;
    return n;
}

static bool asegurar_caja_revelar(Caja *c, uint64_t bytes) {
    if (c->r && c->bytes == bytes) return true;
    g_soltar(c);
    if (g_caja(c, bytes)) return true;
    g_soltar(c);
    return false;
}

static bool iniciar_paso_revelar(void) {
    if (EN_VULKAN) {
        snprintf(motivo, sizeof motivo, "Vulkan no revela en la tarjeta, se revela en el procesador");
        return false;
    }
    if (Rev.listo) return true;
    if (!abrir_dispositivo()) return false;
    uint64_t inicio = ahora();
    if (!g_paso(&Rev.paso, "revelar_imagen", CODIGO(revelar_imagen, REVELAR))) {
        g_soltar_paso(&Rev.paso);
        return false;
    }
    contar_programa(inicio);
    Rev.listo = true;
    return true;
}

static bool paso_revelar(Caja **cajas, AjustesRevelar *a, uint32_t x, uint32_t y) {
    if (detenido() || (L.calor.activo && !enfriar((Lote){.fase=-1}))) return false;
    uint64_t antes = ahora();
    if (!g_correr(&Rev.paso, cajas, a, 0, x, y)) return false;
    return enfriar((Lote){-1, y * 8, ahora() - antes});
}

static void terminar_lectura(void) {
    cerrar_linea();
#ifdef _WIN32
    dejar_de_vigilar();
#endif
}

static bool revelar_desde(Caja *entrada, Caja *halo_reuso, uint32_t inicio_halo, uint32_t modo, const ReveladoPedido *p, uint8_t *out, size_t n) {
    if (!out || !p || !p->ancho || !p->alto || p->ancho > 3840u || p->alto > 3840u ||
        (uint64_t)p->ancho * p->alto * 4u != (uint64_t)n || (modo && !(p->muestras > 0.0f))) {
        snprintf(motivo, sizeof motivo, "parámetros de revelado fuera de rango");
        return false;
    }
    if (!entrada || !entrada->r || entrada->bytes < (uint64_t)n * (modo ? 13u : 3u)) return false;
    motivo[0] = 0;
    if (!iniciar_paso_revelar()) {
        if (!motivo[0]) snprintf(motivo, sizeof motivo, "no se pudo preparar el programa de revelado");
        return false;
    }
    uint64_t t0 = ahora();
    uint64_t out_bytes = (uint64_t)p->ancho * p->alto * 4u;
    g_limitar_lectura(out_bytes);
    if (!asegurar_caja_revelar(&Rev.salida, out_bytes)) return false;

    NivelHalo niv[7];
    uint32_t total_floats = 0;
    uint32_t n_niv = armar_niveles_halo(p->ancho, p->alto, niv, &total_floats);
    bool con_halo = p->resplandor > 0.0f;
    if (p->solo_halo && !con_halo) return false;
    uint64_t halo_bytes = con_halo ? (uint64_t)total_floats * 4u : 16u;
    Caja *caja_halo = NULL;
    if (halo_reuso) {
        // El centro y la vecina siguen vivos para FORMIR_VECINOS. Solo las medias ya son descartables.
        if (!halo_reuso->r || halo_reuso == entrada || 4ull * inicio_halo + halo_bytes > halo_reuso->bytes) {
            snprintf(motivo, sizeof motivo, "no cabe el halo sin pisar las guías");
            return false;
        }
        for (uint32_t i = 0; i < n_niv; i++) niv[i].off += inicio_halo;
        caja_halo = halo_reuso;
    } else {
        if (!asegurar_caja_revelar(&Rev.halo, halo_bytes)) return false;
        caja_halo = &Rev.halo;
    }

    AjustesRevelar a = {
        .w = p->ancho, .h = p->alto, .modo = modo,
        .inv_n = modo ? 1.0f / p->muestras : 1.0f,
        .umbral = p->umbral, .fuerza_halo = p->resplandor, .vineta = p->vineta,
        .calor_r = p->calor[0], .calor_g = p->calor[1], .calor_b = p->calor[2], .saturacion = p->saturacion,
        .oscuro_r = p->oscuro[0], .oscuro_g = p->oscuro[1], .oscuro_b = p->oscuro[2], .contraste = p->contraste,
        .claro_r = p->claro[0], .claro_g = p->claro[1], .claro_b = p->claro[2], .pivote = p->pivote,
        .grano = p->grano, .semilla_lo = p->semilla_baja, .semilla_hi = p->semilla_alta, .solo_halo = p->solo_halo
    };
    Caja *cajas[8] = {entrada, NULL, NULL, NULL, NULL, NULL, &Rev.salida, caja_halo};

    if (con_halo) {
        a.fase = 0u;
        a.dst_w = niv[0].w; a.dst_h = niv[0].h; a.dst_off = niv[0].off;
        if (!paso_revelar(cajas, &a, (a.dst_w + 7u) / 8u, (a.dst_h + 7u) / 8u)) return false;
        for (uint32_t i = 1u; i < n_niv; i++) {
            a.fase = 1u;
            a.src_w = niv[i - 1u].w; a.src_h = niv[i - 1u].h; a.src_off = niv[i - 1u].off;
            a.dst_w = niv[i].w; a.dst_h = niv[i].h; a.dst_off = niv[i].off;
            if (!paso_revelar(cajas, &a, (a.dst_w + 7u) / 8u, (a.dst_h + 7u) / 8u)) return false;
        }
        for (uint32_t i = n_niv - 1u; i > 0u; i--) {
            a.fase = 2u;
            a.src_w = niv[i].w; a.src_h = niv[i].h; a.src_off = niv[i].off;
            a.dst_w = niv[i - 1u].w; a.dst_h = niv[i - 1u].h; a.dst_off = niv[i - 1u].off;
            if (!paso_revelar(cajas, &a, (a.dst_w + 7u) / 8u, (a.dst_h + 7u) / 8u)) return false;
        }
        Rev.ultimo_halo = caja_halo;
        Rev.inicio_halo = inicio_halo;
        Rev.halo_w = niv[0].w;
        Rev.halo_h = niv[0].h;
    }

    a.fase = 3u;
    a.src_w = niv[0].w; a.src_h = niv[0].h; a.src_off = inicio_halo;
    if (!paso_revelar(cajas, &a, (p->ancho + 7u) / 8u, (p->alto + 7u) / 8u)) return false;
    L.revelar_us += ahora() - t0;

    uint64_t t1 = ahora();
    if (!g_leer(&Rev.salida, out, out_bytes)) return false;
    uint64_t duracion = ahora() - t1;
    L.bajar_us += duracion;
    if (etapas.activa) etapas.bajar += duracion;
    L.bajada_bytes += out_bytes;

    uint32_t alfa = 0xff000000u;
    size_t pixeles = (size_t)p->ancho * p->alto;
    for (size_t i = 0; i < pixeles; i++) {
        uint32_t px;
        memcpy(&px, out + i * 4u, 4u);
        alfa &= px;
    }
    if (alfa != 0xff000000u) {
        snprintf(motivo, sizeof motivo, "%s", alfa ? "color fuera de precisión" : "luz no finita");
        return false;
    }
    Rev.halo_valido = con_halo;
    return true;
}

uint64_t ft_revelar_video(const void *r, size_t rn, uint8_t *out, size_t n) {
#if HAY_TARJETA || defined(HAY_VIDEO_DX)
    Rev.halo_valido = false;
    if (!r || rn != 1u || !V.listo) {
        snprintf(motivo, sizeof motivo, "cuadro de video incompleto");
        return 0;
    }
    ReveladoPedido p;
    memcpy(&p, r, sizeof p);
    if (p.ancho != V.a.w || p.alto != V.a.h) {
        snprintf(motivo, sizeof motivo, "tamaño de revelado distinto al de video");
        return 0;
    }
    if (!video_compensar()) return 0;
    L.revelar_us = 0;
    L.bajada_bytes = 0;
    if (!revelar_desde(&V.rgb, &V.trabajo, V.a.directo ? V.a.medias : 0u, 0u, &p, out, n)) {
        g_soltar(&Rev.salida);
        return 0;
    }
    terminar_lectura();
    if (detenido()) return 0;
    // Conservar RGB hasta la lectura opcional del halo. El cuadro siguiente reinicia la compensación.
    return L.pico_video ? L.pico_video : V.bytes;
#else
    (void)r; (void)rn; (void)out; (void)n;
    snprintf(motivo, sizeof motivo, "falta el limpiador de vídeo");
    return 0;
#endif
}

uint32_t ft_revelar_foto(const void *r, size_t rn, uint8_t *out, size_t n) {
    Rev.halo_valido = false;
    if (!r || rn != 1u || !L.abierta || !L.suma.r) {
        snprintf(motivo, sizeof motivo, "no hay cuadro trazado para revelar");
        return 0;
    }
    ReveladoPedido p;
    memcpy(&p, r, sizeof p);
    if (p.ancho != L.ancho || p.alto != L.alto || (uint64_t)p.ancho * p.alto * 52u != L.suma.bytes) {
        snprintf(motivo, sizeof motivo, "tamaño de revelado distinto al trazado");
        return 0;
    }
    L.revelar_us = 0;
    L.bajada_bytes = 0;
    if (!revelar_desde(&L.suma, NULL, 0u, 1u, &p, out, n)) {
        g_soltar(&Rev.salida);
        g_soltar(&Rev.halo);
        return 0;
    }
    terminar_lectura();
    return !detenido();
}

uint32_t ft_revelar_halo(float *out, size_t n) {
    if (EN_VULKAN || !out || !Rev.halo_valido || !Rev.ultimo_halo || !Rev.ultimo_halo->r ||
        (uint64_t)Rev.halo_w * Rev.halo_h * 3u != (uint64_t)n) {
        snprintf(motivo, sizeof motivo, "no hay halo disponible para bajar");
        return 0;
    }
    uint64_t bytes = (uint64_t)n * 4u;
    uint64_t t0 = ahora();
    Caja *origen = Rev.ultimo_halo;
    if (Rev.inicio_halo) {
        // El RGBA ya se descargó. Usarlo para leer el halo sin pisar el RGB compensado.
        if (bytes > Rev.salida.bytes || !g_copiar(&Rev.salida, 0, origen, 4ull * Rev.inicio_halo, bytes)) return 0;
        origen = &Rev.salida;
    }
    bool bien = g_leer(origen, out, bytes);
    L.bajar_us += ahora() - t0;
    if (bien) L.bajada_bytes += bytes;
    return bien ? 1u : 0u;
}

uint32_t ft_revelar_rgb(const void *r, size_t rn, const float *luz, size_t m, uint8_t *out, size_t n) {
    Rev.halo_valido = false;
    if (!r || rn != 1u) return 0;
    ReveladoPedido p;
    memcpy(&p, r, sizeof p);
    if (!luz || !out || !p.ancho || !p.alto || p.ancho > 3840u || p.alto > 3840u ||
        (uint64_t)p.ancho * p.alto * 4u != n || (uint64_t)p.ancho * p.alto * 3u != m) {
        snprintf(motivo, sizeof motivo, "tamaño de luz lineal incorrecto");
        return 0;
    }
    if (!iniciar_paso_revelar()) return 0;
    uint64_t in_bytes = (uint64_t)m * 4u;
    if (!asegurar_caja_revelar(&Rev.entrada, in_bytes)) return 0;
    if (!g_poner(&Rev.entrada, 0, luz, in_bytes)) return 0;
    L.revelar_us = 0;
    L.bajada_bytes = 0;
    return revelar_desde(&Rev.entrada, NULL, 0u, 0u, &p, out, n) ? 1u : 0u;
}

uint32_t ft_revelar_bajar_rgb(uint32_t w, uint32_t h, float muestras, float *out, size_t n) {
    Rev.halo_valido = false;
    if (!out || !L.abierta || !L.suma.r || !w || !h || w > 3840u || h > 3840u || !(muestras > 0.0f)) return 0;
    uint64_t pix = (uint64_t)w * h;
    if (w != L.ancho || h != L.alto || pix * 3u != (uint64_t)n || pix * 52u != L.suma.bytes) return 0;
    if (!iniciar_paso_revelar()) return 0;
    uint64_t rgb_bytes = (uint64_t)n * 4u;
    if (!asegurar_caja_revelar(&Rev.halo, rgb_bytes) || !asegurar_caja_revelar(&Rev.salida, 16u)) return 0;
    AjustesRevelar a = {.w = w, .h = h, .fase = 5u, .modo = 1u, .inv_n = 1.0f / muestras};
    Caja *cajas[8] = {&L.suma, NULL, NULL, NULL, NULL, NULL, &Rev.salida, &Rev.halo};
    uint64_t t0 = ahora();
    if (!paso_revelar(cajas, &a, (w + 7u) / 8u, (h + 7u) / 8u)) return 0;
    L.revelar_us = ahora() - t0;
    uint64_t t1 = ahora();
    bool bien = g_leer(&Rev.halo, out, rgb_bytes);
    uint64_t duracion = ahora() - t1;
    L.bajar_us += duracion;
    if (etapas.activa) etapas.bajar += duracion;
    if (!bien) return 0;
    L.bajada_bytes = rgb_bytes;
    for (size_t i = 0; i < n; i++) {
        uint32_t bits;
        memcpy(&bits, &out[i], 4u);
        if ((bits & 0x7f800000u) == 0x7f800000u) {
            snprintf(motivo, sizeof motivo, "luz no finita");
            return 0;
        }
    }
    return 1u;
}
#else
#ifdef _WIN32
static void soltar_revelar(void) {}
static void nuevo_revelado(uint32_t w, uint32_t h, bool video) { (void)w; (void)h; (void)video; }
static uint64_t bytes_revelado(void) { return 0; }
#endif
uint64_t ft_revelar_video(const void *r, size_t rn, uint8_t *out, size_t n) {
    (void)r; (void)rn; (void)out; (void)n;
#ifdef _WIN32
    snprintf(motivo, sizeof motivo, "falta programas-revelar.inc, ejecutar tarjeta/gpu/generar.sh");
#endif
    return 0;
}
uint32_t ft_revelar_foto(const void *r, size_t rn, uint8_t *out, size_t n) {
    (void)r; (void)rn; (void)out; (void)n;
#ifdef _WIN32
    snprintf(motivo, sizeof motivo, "falta programas-revelar.inc, ejecutar tarjeta/gpu/generar.sh");
#endif
    return 0;
}
uint32_t ft_revelar_halo(float *out, size_t n) { (void)out; (void)n; return 0; }
uint32_t ft_revelar_rgb(const void *r, size_t rn, const float *luz, size_t m, uint8_t *out, size_t n) {
    (void)r; (void)rn; (void)luz; (void)m; (void)out; (void)n;
#ifdef _WIN32
    snprintf(motivo, sizeof motivo, "falta programas-revelar.inc, ejecutar tarjeta/gpu/generar.sh");
#endif
    return 0;
}
uint32_t ft_revelar_bajar_rgb(uint32_t w, uint32_t h, float muestras, float *out, size_t n) {
    (void)w; (void)h; (void)muestras; (void)out; (void)n;
    return 0;
}
#endif
