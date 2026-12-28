// La misma cola y la misma firma que en luz.inc. El binario de Windows se
// produce con generar.sh; sin él se conserva el camino del procesador.
#if defined(_WIN32) && __has_include("programas-video.inc")
#include "programas-video.inc"
#define HAY_VIDEO_DX 1
#endif

#if HAY_TARJETA || defined(HAY_VIDEO_DX)
typedef struct {
    uint32_t w, h, fase, b, medias, filas, pose, piezas;
    uint32_t desde, hasta, inicio, alto, otra, fin, base, cantidad;
    float muestras, borroso, fuerza;
    uint32_t salto, directo;
    float ruido;
    uint32_t relleno[26];
} AjustesVideo;
_Static_assert(sizeof(AjustesVideo) == AJUSTES, "uniforme de video");
static struct {
    Paso paso;
    Caja poses, trabajo, rgb;
    AjustesVideo a;
    uint64_t bytes;
    uint32_t siguiente, van;
    bool listo, compensado;
} V;

static void soltar_video(void) {
    g_soltar(&V.poses); g_soltar(&V.trabajo); g_soltar(&V.rgb);
    g_soltar_paso(&V.paso);
    memset(&V, 0, sizeof V);
    L.reserva_video = L.pico_video = 0;
}
static uint32_t error_video(const char *razon) {
    if (razon) snprintf(motivo, sizeof motivo, "%s", razon);
    ft_luz_cerrar();
    return 0;
}
uint32_t ft_video_iniciar(uint32_t w, uint32_t h, uint32_t piezas, float fuerza, uint32_t directo) {
    if (!w || w > 1920 || !h || h > 1080 || piezas > 16384 || !(fuerza > 0))
        return error_video("dimensiones o piezas fuera de rango");
    // Libera también las copias de subida y bajada al cambiar de tamaño.
#if defined(_WIN32) && (!defined(GUIAS_25_exponer) || !defined(GUIAS_25_exponer_tarjeta) || !defined(GUIAS_25_limpiar_video))
    return error_video("regenerar los programas de luz y vídeo con generar.sh");
#endif
    if ((L.abierta && !V.listo) || (V.listo && (V.a.w != w || V.a.h != h ||
        V.a.piezas != piezas || V.a.directo != directo))) ft_luz_cerrar();
    nuevo_revelado(w, h, true);
    g_limitar_lectura(12u*w*h);
    if (directo && !ft_luz_abrir()) return 0;
    if (!V.listo) {
        if (!g_abrir() || !g_paso(&V.paso, "limpiar_video", CODIGO(limpiar_video, VIDEO))) return error_video(NULL);
        V.listo = true;
    }
    AjustesVideo a = {.w=w, .h=h, .directo=directo, .fuerza=fuerza, .piezas=piezas, .pose=13+12*piezas};
    // Núcleo de 64 filas, 18 de margen por lado. El margen adaptativo
    // se descarta en origen, una vez decidido el número de muestras.
    // Al trazar aquí, una sola pasada por cuadro, sin márgenes.
    a.b = 25*w*(directo || h < 100 ? h : 100);
    a.medias = 2*a.b;
    a.filas = a.medias + 10*w*(directo || h < 64 ? h : 64);
    uint64_t poses = 8*a.pose, trabajo = 4*(a.filas + 2*h), rgb = 16*w*h;
    // wgpu puede encolar las dos escrituras y el uniforme juntos. En
    // Direct3D comparten la misma subida. Reservamos el mayor de los dos casos.
    uint64_t subida = (directo ? 0 : 4*a.b) + 4*a.pose + 256;
    V.bytes = poses + trabajo + rgb + 12*w*h + subida + 256;
    if (V.bytes > (directo ? 1000000000 : 140000000)) return error_video("memoria de vídeo insuficiente");
    L.reserva_video = directo ? V.bytes : 0;
    L.pico_video = V.bytes;
    if (!cabe_video(0, 0)) return error_video(NULL);
    if (poses != V.poses.bytes || trabajo != V.trabajo.bytes || rgb != V.rgb.bytes) {
        g_soltar(&V.poses); g_soltar(&V.trabajo); g_soltar(&V.rgb);
        if (!g_caja(&V.poses, poses) || !g_caja(&V.trabajo, trabajo) || !g_caja(&V.rgb, rgb)) return error_video(NULL);
    }
    V.a = a;
    V.van = 0;
    L.subir_us = L.trazar_us = L.bajar_us = L.envios = L.descanso_us = 0;
#ifdef _WIN32
    R.armar_us = 0;
    R.uso_unidad = false;
#endif
    V.siguiente = 0;
    V.compensado = false;
    L.revelar_us = L.bajada_bytes = 0;
    return 1;
}
static bool fase_video(uint32_t fase, uint32_t w, uint32_t h) {
    Caja *cajas[8] = {&V.poses, NULL, NULL, NULL, NULL, NULL, &V.rgb, &V.trabajo};
    V.a.fase = fase;
    // El paso espacial puede comparar 120 parches por punto.
    uint32_t lote = fase == 6 || fase == 7 ? 32 : h;
    for (uint32_t y = 0; y < h; y += lote) {
        V.a.salto = y;
        uint32_t filas = lote < h-y ? lote : h-y;
        uint64_t antes = ahora();
        if (!g_correr(&V.paso, cajas, &V.a, 0, (w+7)/8, (filas+7)/8)) return false;
        enfriar(ahora() - antes);
    }
    return true;
}
uint32_t ft_video_franja(const float *v, size_t n, const float *pose, size_t p, float muestras, float borroso,
                         uint32_t desde, uint32_t hasta, uint32_t inicio, uint32_t central) {
    AjustesVideo *a = &V.a;
    if (!V.listo || (!v != !!a->directo) || !a->w || p != a->pose || n > a->b || n % (25*a->w) || !(muestras > 0))
        return error_video("guías de video incompletas");
    uint32_t alto = (uint32_t)n / (25*a->w);
    if (inicio > desde || desde >= hasta || (!a->directo && hasta-desde > 64) || hasta > a->h || alto < hasta-inicio || alto > a->h-inicio)
        return error_video("franja fuera del cuadro");
    if (!central && !a->alto) return error_video("falta el centro de video");
    if (central) {
        if (a->alto || desde != V.siguiente) return error_video("franja repetida o faltante");
        a->desde = desde; a->hasta = hasta; a->inicio = inicio; a->alto = alto;
    } else {
        a->otra = desde; a->fin = hasta; a->base = inicio; a->cantidad = alto;
    }
    a->muestras = muestras; a->borroso = borroso;
    if (!g_poner(&V.poses, central ? 0 : 4*p, pose, 4*p) ||
        (v && !g_poner(&V.trabajo, central ? 0 : 4*a->b, v, 4*n))) return error_video(NULL);
    for (uint32_t k = 0; k < 3; k++)
        if (!fase_video((central ? 0 : 3)+k, a->w, alto)) return error_video(NULL);
    if (!fase_video(central ? 6 : 7, a->w, a->hasta-a->desde)) return error_video(NULL);
    return 1;
}
// El destino de exponer es la misma caja que leerá mitades. No hay
// descarga ni copia. El centro preparado permanece vivo para cada vecina.
uint32_t ft_video_trazar(const void *ajustes, size_t n) {
    uint32_t a[AJUSTES / 4];
    if (n != 1 || !V.a.directo || V.siguiente) return error_video("trazado de vídeo fuera de orden");
    memcpy(a, ajustes, sizeof a);
    if (a[16] != V.a.w || a[17] != V.a.h || a[18] != V.van || !a[19] || a[19] > UINT32_MAX - V.van)
        return error_video("tanda de vídeo incompleta");
    if (!trazar_en(a, n, &V.trabajo, V.a.alto ? 2 : 1)) return error_video(NULL);
    V.van += a[19];
    return 1;
}
uint32_t ft_video_zonas(float ruido) {
    if (!V.a.directo || !V.van || !(ruido > 0)) return error_video("faltan muestras para las zonas");
    V.a.ruido = ruido;
    if (!fase_video(12, V.a.w, V.a.h) || !fase_video(13, V.a.w, V.a.h)) return error_video(NULL);
    return 1;
}
uint32_t ft_video_cuadro(const float *pose, size_t p, float borroso) {
    if (!V.a.directo || !V.van) return error_video("faltan muestras de vídeo");
    uint32_t van = V.van;
    V.van = 0;
    return ft_video_franja(NULL, V.a.b, pose, p, (float)van, borroso, 0, V.a.h, 0, !V.a.alto);
}
uint32_t ft_video_mezclar(void) {
    if (!V.listo || V.van || !V.a.alto) return error_video("falta la franja que mezclar");
    if (!fase_video(8, V.a.w, V.a.hasta-V.a.desde)) return error_video(NULL);
    V.siguiente = V.a.hasta;
    V.a.alto = 0;
    V.compensado = false;
    return 1;
}
static bool video_compensar(void) {
    if (!V.listo) return error_video("cuadro de video incompleto") != 0;
    if (V.compensado) return true;
    if (V.siguiente != V.a.h) return error_video("cuadro de video incompleto") != 0;
    V.siguiente = 0;
    if (!fase_video(9, 1, V.a.h) || !fase_video(10, 1, 1) || !fase_video(11, V.a.w, V.a.h)) return error_video(NULL) != 0;
    V.compensado = true;
    return true;
}
uint64_t ft_video_bajar(float *out, size_t n) {
    if (!V.listo || n != 3*V.a.w*V.a.h || !video_compensar()) return 0;
    uint64_t t0 = ahora();
    // La reserva de vídeo cubre una lectura RGB o dos búferes RGBA, no los tres.
    if (bytes_revelado()) soltar_revelar();
    if (!g_leer(&V.rgb, out, 4*n)) return error_video(NULL);
    L.bajar_us += ahora() - t0;
    L.bajada_bytes += 4 * (uint64_t)n;
    V.compensado = false;
    return L.pico_video;
}
#else
#ifdef _WIN32
static void soltar_video(void) {}
#endif
uint32_t ft_video_iniciar(uint32_t w, uint32_t h, uint32_t piezas, float fuerza, uint32_t directo) {
    (void)w; (void)h; (void)piezas; (void)fuerza; (void)directo;
#ifdef _WIN32
    snprintf(motivo, sizeof motivo, "falta programas-video.inc, ejecutar tarjeta/gpu/generar.sh");
#endif
    return 0;
}
uint32_t ft_video_franja(const float *v, size_t n, const float *pose, size_t p, float muestras, float borroso,
                         uint32_t desde, uint32_t hasta, uint32_t inicio, uint32_t central) {
    (void)v; (void)n; (void)pose; (void)p; (void)muestras; (void)borroso;
    (void)desde; (void)hasta; (void)inicio; (void)central; return 0;
}
uint32_t ft_video_trazar(const void *a, size_t n) { (void)a; (void)n; return 0; }
uint32_t ft_video_zonas(float ruido) { (void)ruido; return 0; }
uint32_t ft_video_cuadro(const float *pose, size_t p, float b) { (void)pose; (void)p; (void)b; return 0; }
uint32_t ft_video_mezclar(void) { return 0; }
uint64_t ft_video_bajar(float *out, size_t n) { (void)out; (void)n; return 0; }
#endif
