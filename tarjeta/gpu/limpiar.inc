// La misma cola y la misma firma que en luz.inc. El binario de Windows se
// produce con generar.sh; sin él se conserva el camino del procesador.
#if defined(_WIN32) && __has_include("programas-video.inc")
#include "programas-video.inc"
#define HAY_VIDEO_DX 1
#endif

// Un número distinto para cada escena preparada: así dos con los mismos datos de imagen no se confunden.
uint64_t ft_video_serie(void) { static uint64_t van; return ++van; }

#if HAY_TARJETA || defined(HAY_VIDEO_DX)
typedef struct {
    uint32_t w, h, fase, b, medias, filas, pose, piezas;
    uint32_t desde, hasta, inicio, alto, otra, fin, base, cantidad;
    float muestras, borroso, fuerza;
    uint32_t salto, directo;
    float ruido;
    uint32_t guardar, orilla, relleno[24];
} AjustesVideo;
_Static_assert(sizeof(AjustesVideo) == AJUSTES, "uniforme de video");
static struct {
    Paso paso;
    Caja poses, trabajo, rgb;
    AjustesVideo a;
    uint64_t bytes;
    uint32_t siguiente, van;
    bool listo, compensado;
    // Cuadros ya trazados. Los lugares 0 y 1 son el centro y la vecina de `trabajo`, los demás son copias aparte.
    // Se guardan preparados (después de `preparar`): las fases 6, 7 y 8 solo los leen y el centro y la vecina
    // se preparan igual, así que sirven en cualquiera de los dos papeles sin repetir tampoco esa cuenta.
    // `quien` lleva la clave de cada uno y 0 si no hay nada que valga. Quien llama arma la clave y decide qué mover.
    Caja copias[VECINOS];
    uint64_t quien[2 + VECINOS], serie;
    uint32_t cupo;
    // `sucio`: la unidad de rayos cayó a medio cuadro y ese no se guarda.
    bool apretada, sucio;
} V;

static void soltar_vecino(uint32_t i) {
    L.reserva_vecinos -= V.copias[i].bytes;
    g_soltar(&V.copias[i]);
    V.quien[2 + i] = 0;
}
// Suelta la última copia y ya no la vuelve a pedir en esta serie. Falso si no quedaba ninguna.
static bool ceder_vecino(void) {
    while (V.cupo) {
        bool habia = V.copias[--V.cupo].r != NULL;
        soltar_vecino(V.cupo);
        V.apretada = true;
        if (habia) return true;
    }
    return false;
}
static __attribute__((unused)) void olvidar_vecinos(void) {
    memset(V.quien, 0, sizeof V.quien);
    V.sucio = true;
}
static uint64_t medida_vecinos(uint32_t cual) {
    if (cual == 84) return V.cupo;
    if (cual == 85) return V.apretada;
    if (cual == 86) return L.vecinos;
    return V.quien[cual - 80];
}
static void soltar_video(void) {
    for (uint32_t i = 0; i < VECINOS; i++) soltar_vecino(i);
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
// Cuánto se regresa a la imagen sin limpiar. 0, como antes: según las mitades de ese punto. 1: según el ruido de su
// vecindad. 2: nunca. 3: nunca, y con muchas muestras pesa lo medido, como en el procesador.
static uint32_t orilla_video(void) {
    const char *v = getenv("FORMIR_ORILLA");
    return v && v[0] >= '0' && v[0] <= '3' && !v[1] ? (uint32_t)(v[0] - '0') : 0u;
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
    bool iniciar_vulkan = false;
#if defined(HAY_VULKAN) && defined(_WIN32)
    iniciar_vulkan = directo == 2 && !V.listo;
#endif
    if (directo && !abrir_luz(0, iniciar_vulkan)) return 0;
    if (!directo && !V.listo) atomic_store(&parada, 0);
    nuevo_revelado(w, h, true);
    if (bytes_revelado()) g_limitar_lectura(12u*w*h);
    if (!V.listo) {
        if (!abrir_dispositivo()) return error_video(NULL);
        uint64_t inicio = ahora();
        if (!g_paso(&V.paso, "limpiar_video", CODIGO(limpiar_video, VIDEO))) return error_video(NULL);
        contar_programa(inicio);
        V.listo = true;
    }
    AjustesVideo a = {.w=w, .h=h, .directo=directo, .fuerza=fuerza, .piezas=piezas, .pose=13+12*piezas, .orilla=orilla_video()};
#if !defined(_WIN32) || defined(ESPACIAL_VIDEO)
    a.guardar = directo && L.vecinos && activo("FORMIR_ESPACIAL");
#endif
    // Las copias incluyen el resultado espacial, que depende de la fuerza.
    if (a.guardar != V.a.guardar || (a.guardar && fuerza != V.a.fuerza))
        memset(V.quien, 0, sizeof V.quien);
    // Núcleo de 64 filas, 18 de margen por lado. El margen adaptativo
    // se descarta en origen, una vez decidido el número de muestras.
    // Al trazar aquí, una sola pasada por cuadro, sin márgenes.
    a.b = 25*w*(directo || h < 100 ? h : 100);
    a.medias = 2*a.b;
    a.filas = a.medias + 10*w*(directo || h < 64 ? h : 64);
    uint64_t poses = 8*a.pose, trabajo = 4*(a.filas + 2*h), rgb = 16*w*h;
    // wgpu puede encolar las dos escrituras y el uniforme juntos. En
    // Direct3D comparten la misma subida. Reservamos el mayor de los dos casos.
    uint64_t subida = (directo && !EN_VULKAN ? 0 : 4*a.b) + 4*a.pose + 256;
    V.bytes = poses + trabajo + rgb + 12*w*h + subida + 256;
    if (V.bytes > (directo ? tope_video() : 140000000)) return error_video("memoria de vídeo insuficiente");
    L.reserva_video = directo ? V.bytes : 0;
    L.pico_video = V.bytes;
    if (!cabe_video(0, 0)) return error_video(NULL);
    if (poses != V.poses.bytes || trabajo != V.trabajo.bytes || rgb != V.rgb.bytes) {
        g_soltar(&V.poses); g_soltar(&V.trabajo); g_soltar(&V.rgb);
        memset(V.quien, 0, sizeof V.quien);
        if (!g_caja(&V.poses, poses) || !g_caja(&V.trabajo, trabajo) || !g_caja(&V.rgb, rgb)) return error_video(NULL);
    }
    V.a = a;
    V.van = 0;
    empezar_cuentas();
    L.tope = 0;
    V.siguiente = 0;
    V.compensado = false;
    return 1;
}
static bool fase_video(uint32_t fase, uint32_t w, uint32_t h) {
    Caja *cajas[8] = {&V.poses, NULL, NULL, NULL, NULL, NULL, &V.rgb, &V.trabajo};
    V.a.fase = fase;
    // El paso espacial puede comparar 120 parches por punto.
    uint32_t lote = fase == 6 || fase == 7 || fase >= 14 ? 32 : h;
    for (uint32_t y = 0; y < h; y += lote) {
        V.a.salto = y;
        uint32_t filas = lote < h-y ? lote : h-y;
        if (detenido()) { snprintf(motivo, sizeof motivo, "trazado interrumpido"); return false; }
        if (L.calor.activo && !enfriar((Lote){.fase=(int)fase})) { snprintf(motivo, sizeof motivo, "trazado interrumpido"); return false; }
        uint64_t antes = ahora();
        if (costo.activo) { reloj.n = 0; envios.medir = reloj.pedir; }
        bool bien = g_correr(&V.paso, cajas, &V.a, 0, (w+7)/8, (filas+7)/8);
        if (costo.activo) {
            envios.medir = false;
            bool traza = fase == 12 || fase == 13;
            if (traza) costo.trazar += ahora() - antes;
            else costo.limpiar += ahora() - antes;
            if (bien && reloj.n) {
                double previo = reloj.activo;
                g_tiempos();
                if (!traza) {
                    costo.limpieza_gpu += (uint64_t)(reloj.activo - previo);
                    reloj.activo = previo;
                }
            }
        }
        if (!bien) return false;
        if (!enfriar((Lote){(int)fase, filas, ahora() - antes})) { snprintf(motivo, sizeof motivo, "trazado interrumpido"); return false; }
    }
    return true;
}
// Con `lista` las guías ya están preparadas en su lugar.
static uint32_t recibir_franja(const float *v, size_t n, const float *pose, size_t p, float muestras, float borroso,
                               uint32_t desde, uint32_t hasta, uint32_t inicio, uint32_t central, bool lista) {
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
    if (!lista) V.quien[!central] = 0;
    for (uint32_t k = 0; !lista && k < 3; k++)
        if (!fase_video((central ? 0 : 3)+k, a->w, alto)) return error_video(NULL);
    if (!lista && a->guardar && !fase_video(central ? 14 : 15, a->w, alto)) return error_video(NULL);
    if (!fase_video(central ? 6 : 7, a->w, a->hasta-a->desde)) return error_video(NULL);
    return 1;
}
uint32_t ft_video_franja(const float *v, size_t n, const float *pose, size_t p, float muestras, float borroso,
                         uint32_t desde, uint32_t hasta, uint32_t inicio, uint32_t central) {
    return recibir_franja(v, n, pose, p, muestras, borroso, desde, hasta, inicio, central, false);
}
// El destino de exponer es la misma caja que leerá mitades. No hay
// descarga ni copia. El centro preparado permanece vivo para cada vecina.
uint32_t ft_video_trazar(const void *ajustes, size_t n) {
    uint32_t a[AJUSTES / 4];
    if (n != 1 || !V.a.directo || V.siguiente) return error_video("trazado de vídeo fuera de orden");
    memcpy(a, ajustes, sizeof a);
    if (a[16] != V.a.w || a[17] != V.a.h || a[18] != V.van || !a[19] || a[19] > UINT32_MAX - V.van)
        return error_video("tanda de vídeo incompleta");
    // Desde la primera muestra lo que había se pierde. Solo vuelve a valer si `ft_video_cuadro` termina.
    V.quien[V.a.alto != 0] = 0;
    Caja *destino = &V.trabajo;
    uint32_t zona = V.a.alto ? 2 : 1;
#ifdef HAY_VULKAN
    // Vulkan traza una sola vista. El filtro de Windows conserva el centro y las vecinas.
    if (K.d) {
        if (!V.van && !vk_suma(4ull * V.a.b)) return error_video(NULL);
        destino = &L.suma;
        zona = 1;
    }
#endif
    if (!trazar_en(a, n, destino, zona)) {
        olvidar_listas();
        // Falta el árbol: la suma sigue arriba y la misma tanda se repite cuando lo suban.
        return L.faltan_ramas ? 0 : error_video(NULL);
    }
    V.van += a[19];
    return 1;
}
static bool copiar_guias_video(void) {
#ifdef HAY_VULKAN
    if (K.d) {
        size_t bytes = 4ull * V.a.b;
        return vk_bajar() && g_poner(&V.trabajo, V.a.alto ? bytes : 0, L.suma.r, bytes);
    }
#endif
    return true;
}
uint32_t ft_video_zonas(float ruido) {
    if (!V.a.directo || !V.van || !(ruido > 0)) return error_video("faltan muestras para las zonas");
    if (!copiar_guias_video()) return error_video(NULL);
    V.a.ruido = ruido;
    if (!fase_video(12, V.a.w, V.a.h) || !fase_video(13, V.a.w, V.a.h)) return error_video(NULL);
#ifdef HAY_VULKAN
    if (K.d) {
        size_t bytes = 4ull * V.a.b;
        VkCaja *c = &K.cajas[LISTAS];
        void *mapa = vk_destino(c, 0, bytes);
        if (!mapa || !g_leer_desde(&V.trabajo, V.a.alto ? bytes : 0, mapa, bytes) ||
            !vk_subir(c, 0, bytes)) return error_video(NULL);
    }
#endif
    return 1;
}
// `clave` nombra el cuadro para reutilizarlo después; con 0 no se guarda.
uint32_t ft_video_cuadro(const float *pose, size_t p, float borroso, uint64_t clave) {
    if (!V.a.directo || !V.van) return error_video("faltan muestras de vídeo");
    if (!copiar_guias_video()) return error_video(NULL);
    uint32_t van = V.van, central = !V.a.alto;
    V.van = 0;
    if (!recibir_franja(NULL, V.a.b, pose, p, (float)van, borroso, 0, V.a.h, 0, central, false)) return 0;
    V.quien[!central] = V.sucio ? 0 : clave;
    V.sucio = false;
    return 1;
}
// Lo mismo con un cuadro que ya está preparado en su lugar. Las muestras y lo borroso ya se usaron al prepararlo.
uint32_t ft_video_guiar(const float *pose, size_t p) {
    uint32_t central = !V.a.alto;
    if (!V.a.directo || V.van || !V.quien[!central]) return error_video("falta el cuadro guardado");
    return recibir_franja(NULL, V.a.b, pose, p, 1, 0, 0, V.a.h, 0, central, true);
}
// Al empezar cada cuadro. Con otra serie no queda nada de la anterior. Devuelve cuántas copias aparte se pueden usar.
uint32_t ft_video_copias(uint64_t serie, uint32_t pide) {
    if (!V.a.directo || V.van || V.a.alto) return 0;
    V.sucio = false;
    if (serie != V.serie) {
        memset(V.quien, 0, sizeof V.quien);
        V.serie = serie;
        V.cupo = L.vecinos;
        V.apretada = false;
    }
    while (V.cupo > pide) soltar_vecino(--V.cupo);
    return V.cupo;
}
static bool lugar_video(uint32_t i, Caja **c, uint64_t *desde) {
    *c = i < 2 ? &V.trabajo : &V.copias[i - 2];
    *desde = i < 2 ? 4 * (uint64_t)V.a.b * i : 0;
    return i < 2 + V.cupo;
}
// Copia un cuadro guardado de un lugar a otro o, con `cambiar`, los intercambia. 1 bien, 0 falló, 2 no cupo la copia y todo sigue igual.
// La imagen final está libre hasta mezclar, y sirve de paso para no reservar más.
uint32_t ft_video_mover(uint32_t a, uint32_t de, uint32_t cambiar) {
    Caja *x, *y;
    uint64_t en, desde, bytes = 4 * (uint64_t)V.a.b;
    if (!V.a.directo || V.van || a == de || (V.a.alto && (!a || (cambiar && !de))))
        return error_video("copia de vídeo fuera de orden");
    if (!lugar_video(de, &y, &desde) || !V.quien[de]) return error_video("falta el cuadro guardado");
    if (!lugar_video(a, &x, &en)) return 2;
    if (!x->r) {
        if (!cabe_vecino(bytes) || !g_caja_opcional(x, bytes)) {
            V.cupo = a - 2;
            V.apretada = true;
            return 2;
        }
        L.reserva_vecinos += bytes;
        uint64_t n = uso_video(0, 0) + L.reserva_vecinos;
        if (n > L.pico_video) L.pico_video = n;
    }
    uint64_t sale = V.quien[a], entra = V.quien[de];
    V.quien[a] = 0;
    if (cambiar) V.quien[de] = 0;
    // Una misma caja no puede ser origen y destino a la vez.
    bool paso = cambiar || x == y;
    uint64_t tramo = paso ? V.rgb.bytes : bytes;
    for (uint64_t i = 0; i < bytes; i += tramo) {
        uint64_t n = tramo < bytes - i ? tramo : bytes - i;
        if (detenido()) return error_video("trazado interrumpido");
        bool bien;
        if (!paso) bien = g_copiar(x, en, y, desde, n);
        else if (!cambiar) bien = g_copiar(&V.rgb, 0, y, desde + i, n) && g_copiar(x, en + i, &V.rgb, 0, n);
        else if (x != y) bien = g_copiar(&V.rgb, 0, x, en + i, n) && g_copiar(x, en + i, y, desde + i, n) && g_copiar(y, desde + i, &V.rgb, 0, n);
        else bien = false;
        if (!bien) return error_video(NULL);
    }
    V.quien[a] = entra;
    if (cambiar) V.quien[de] = sale;
    return 1;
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
    if (!V.listo || n != 3*V.a.w*V.a.h) return error_video("cuadro de video incompleto");
    if (!video_compensar()) return 0;
    uint64_t t0 = ahora();
    // La reserva de vídeo cubre una lectura RGB o dos búferes RGBA, no los tres.
    if (bytes_revelado()) soltar_revelar();
    if (!g_leer(&V.rgb, out, 4*n)) return error_video(NULL);
    L.bajar_us += ahora() - t0;
    L.bajada_bytes += 4 * (uint64_t)n;
    V.compensado = false;
#ifdef _WIN32
    dejar_de_vigilar();
#endif
    cerrar_linea();
    return L.pico_video;
}
#else
#ifdef _WIN32
static void soltar_video(void) {}
static bool ceder_vecino(void) { return false; }
static void olvidar_vecinos(void) {}
static uint64_t medida_vecinos(uint32_t cual) { (void)cual; return 0; }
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
uint32_t ft_video_cuadro(const float *pose, size_t p, float b, uint64_t clave) { (void)pose; (void)p; (void)b; (void)clave; return 0; }
uint32_t ft_video_guiar(const float *pose, size_t p) { (void)pose; (void)p; return 0; }
uint32_t ft_video_copias(uint64_t serie, uint32_t pide) { (void)serie; (void)pide; return 0; }
uint32_t ft_video_mover(uint32_t a, uint32_t de, uint32_t cambiar) { (void)a; (void)de; (void)cambiar; return 0; }
uint32_t ft_video_mezclar(void) { return 0; }
uint64_t ft_video_bajar(float *out, size_t n) { (void)out; (void)n; return 0; }
#endif
