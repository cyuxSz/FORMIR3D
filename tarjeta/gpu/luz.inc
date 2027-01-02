// La luz completa: un solo dispositivo para todo el proceso, listas que se vuelven a llenar y un buffer donde se suman las muestras.
#define LISTAS 7
// Lo que mide un elemento de cada lista: ramas, triángulos, normales, pintadas, marcos, lámparas y claros.
static const uint64_t MIDE[LISTAS] = {64, 48, 48, 112, 80, 64, 32};
#define AJUSTES 192u
#define MAPA_ENTORNO (1u << 22)
#define BUSCAR_ENTORNO (1u << 23)
#define BITS_ENTORNO (MAPA_ENTORNO | BUSCAR_ENTORNO)
// La toma lleva imágenes o capas de material: tiene su propio programa y sus listas van en el banco.
#define CON_IMAGEN (1u << 25)
#define CON_REPARTO (1u << 26)
// Lo que se deja libre de la memoria que concede Windows, igual que en `pantalla/textura.blood`.
#define MARGEN_IMAGEN UINT64_C(536870912)
// Lo que dura un envío, para no congelar la tarjeta.
#define ENVIO_US 80000u
// Cuántas veces se subió la escena completa: dice si lo que hay en la tarjeta sigue siendo de quien pregunta.
static uint64_t vuelta;
// Independiente de las subidas de geometría. El cero indica que no hay banco.
static uint64_t serie_banco;

static struct {
    struct {
        bool activa;
        unsigned siestas;
        uint64_t pedido, real;
    } linea;
    // El saldo y la media sobreviven al cambio de lote, etapa y cuadro.
    struct {
        bool activo;
        double saldo, media;
        uint64_t ultimo;
    } calor;
    bool abierta; Paso paso, dibujo, agua, completo, rapida, amplio, humo, con_imagen;
    bool hay_agua, pide_dibujo, pide_completo, pide_cielo, pide_lejos, pide_amplio, semilla_larga;
    uint32_t entorno, claros;
    // El banco de imágenes vale cuando ya no le falta ningún trozo.
    bool imagen, pide_imagen; uint64_t falta_imagen;
    int modo_anterior;
    // Los interruptores de los materiales (FORMIR_MATERIA_*) llevan su propio programa: así los demás no crecen.
    bool pide_rapida, pide_humo; Caja lista[LISTAS], suma; uint64_t por_envio;
    // `directa`: las piezas van por separado, en el orden del sólido (FORMIR_PIEZAS). `sin_arbol`: el mundo entero en ese orden (FORMIR_DIRECTA).
    // En los dos casos no hay ramas arriba: si la unidad de rayos falla, `faltan_ramas` pide que las suban.
    bool pide_unidad, conservo, directa, conservar, sin_arbol, faltan_ramas;
    bool breve, especializar, medir, pide_ser, sombras, contar;
    uint32_t muestra, fila;
    unsigned material, escena, objetivo, apartada;
    uint64_t cuentas[8], con_ser;
    // Las variantes del programa sencillo se crean una vez y solo si hacen falta: general, sin niebla, sin relieve y lisa.
    Paso especiales[4][2];
#if defined(FORMIR_PAREJA_GPU) && defined(FORMIR_PAREJA_DXR)
    Paso parejas[3][2];
    bool pide_pareja;
#endif
    // `reserva_vecinos`: lo que ocupan las copias de otros cuadros del vídeo. `vecinos`: cuántas se permiten (FORMIR_VECINOS).
    uint64_t reserva_video, reserva_vecinos, pico_video, subidos[LISTAS];
    uint32_t vecinos;
    uint64_t abrir_us, programas_us, subir_us, trazar_us, bajar_us, envios, descanso_us, azul_bytes; int tope;
    // Lo que duraron los envíos y cuáles coincidieron con el revelado del cuadro anterior.
    uint64_t ocupado_us, simultaneos, solapado_us;
    bool solo_final;
    uint32_t ancho, alto;
    uint64_t revelar_us, bajada_bytes;
} L;
#ifdef _WIN32
#define RESPALDO "Direct3D 12"
#else
#define RESPALDO "wgpu"
#endif
// Una sola lista para las dos tablas: `dato_vuelta` lee después de las 8192 palabras azules.
#define TABLAS_BYTES (sizeof AZUL_TABLA + sizeof VUELTA_TABLA)
static const void *tablas_luz(void) {
    static uint32_t t[TABLAS_BYTES / 4];
    memcpy(t, AZUL_TABLA, sizeof AZUL_TABLA); memcpy(t + AZUL_PALABRAS, VUELTA_TABLA, sizeof VUELTA_TABLA);
    return t;
}
#include "normales.inc"
#ifdef HAY_VULKAN
#define EN_VULKAN (K.d != VK_NULL_HANDLE)
static bool vk_cayo;
static bool abrir_normal(void);
#ifdef _WIN32
static void vigilar(void);
#endif
void ft_luz_cerrar(void);
static void contar_programa(uint64_t inicio);
#include "../vulkan/luz.inc"
#else
#define EN_VULKAN false
#endif
#include "residencia.inc"
// Copias aparte de los dos cuadros que ya caben en `V.trabajo`: ver limpiar.inc.
#define VECINOS 2u
static uint64_t medida_vecinos(uint32_t cual);
static bool activo(const char *nombre) {
    const char *valor = getenv(nombre);
    return valor && !strcmp(valor, "1");
}
static bool pide_piezas(void) {
#if defined(_WIN32) && defined(DXR_INDICE_POR_INSTANCIA)
    return activo("FORMIR_PIEZAS");
#else
    return false;
#endif
}

static bool normales_juntas(void) {
#ifdef NORMALES_SUELTAS
    return EN_VULKAN || L.hay_agua;
#else
    return true;
#endif
}

// Lo que se deja libre para los demás programas. El resto de lo que concede el sistema se puede usar.
#define MARGEN_VIDEO UINT64_C(512000000)
#define PISO_VIDEO UINT64_C(1000000000)
// Sin poder preguntar cuánta queda.
#define TOPE_PRUDENTE UINT64_C(1500000000)
static uint64_t tope_video(void) {
    uint64_t concedida = 0, libre = 0;
    if (!g_memoria(&concedida, &libre)) return TOPE_PRUDENTE;
    if (concedida < PISO_VIDEO + MARGEN_VIDEO) return PISO_VIDEO;
    return concedida - MARGEN_VIDEO;
}
// Incluye las siete listas y hasta otra escena en escrituras pendientes.
// Direct3D reutiliza una sola subida. Los 2 MiB cubren el redondeo de
// hasta 32 recursos a páginas de 64 KiB, incluido el temporal de DXR.
static uint64_t uso_video(uint64_t crecimiento, uint64_t extra) {
    uint64_t listas = crecimiento;
    for (int i = 0; i < LISTAS; i++) listas += L.lista[i].bytes;
    uint64_t n = L.reserva_video + 2 * listas + extra + (2u << 20);
    if (reloj.pedir) n += MAX_MARCAS * PASO_MARCA;
#ifdef _WIN32
    n += R.malla.bytes + R.mundo.bytes;
    for (size_t i = 0; i < P.n; i++) n += P.p[i].caja.bytes;
#endif
    return n;
}
static bool cabe_video(uint64_t crecimiento, uint64_t extra) {
    if (!L.reserva_video) return true;
    uint64_t n = uso_video(crecimiento, extra), tope = tope_video();
    while (n + L.reserva_vecinos > tope && ceder_vecino()) {}
    n += L.reserva_vecinos;
    if (n > tope) {
        snprintf(motivo, sizeof motivo, "la escena de vídeo superaría %.2f GB", tope / 1e9);
        return false;
    }
    if (n > L.pico_video) L.pico_video = n;
    return true;
}
// Una copia más solo si sobra memoria de verdad. Preguntar no quita nada a nadie.
static __attribute__((unused)) bool cabe_vecino(uint64_t bytes) {
    uint64_t concedida = 0, libre = 0;
    if (g_memoria(&concedida, &libre) && libre < bytes + MARGEN_VIDEO) return false;
    return uso_video(0, 0) + L.reserva_vecinos + bytes <= tope_video();
}

#ifdef _WIN32
#include "ritmo.inc"
#endif

static unsigned numero_cuadro;
static void cerrar_linea(void) {
    if (!L.linea.activa) return;
    fprintf(stderr, "linea cuadro=%u siestas=%u pedido_us=%llu real_us=%llu max_grados=%d\n",
            numero_cuadro, L.linea.siestas, (unsigned long long)L.linea.pedido,
            (unsigned long long)L.linea.real, L.tope);
    L.linea.activa = false;
}

void ft_luz_cerrar(void) {
    uint64_t inicio = instante();
    cerrar_linea();
    soltar_revelar();
    soltar_curvas();
    soltar_video();
    olvidar_listas();
    n_olvidar();
#ifdef HAY_VULKAN
    if (K.d) vk_olvidar();
    else if (K.por_cerrar) vk_cerrar();
#endif
#ifdef _WIN32
#ifdef HAY_SER
    ser_soltar();
#endif
    dxr_soltar();
    memset(&R, 0, sizeof R);
    memset(&P, 0, sizeof P);
#endif
    for (int i = 0; i < LISTAS; i++) g_soltar(&L.lista[i]);
    g_soltar(&L.suma);
    for (int i = 0; i < 4; i++) for (int j = 0; j < 2; j++) g_soltar_paso(&L.especiales[i][j]);
#if defined(FORMIR_PAREJA_GPU) && defined(FORMIR_PAREJA_DXR)
    for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++) g_soltar_paso(&L.parejas[i][j]);
#endif
    g_soltar_paso(&L.paso);
    g_soltar_paso(&L.dibujo);
    g_soltar_paso(&L.agua);
    g_soltar_paso(&L.completo);
    g_soltar_paso(&L.rapida);
    g_soltar_paso(&L.amplio);
    g_soltar_paso(&L.humo);
    g_soltar_paso(&L.con_imagen);
    g_cerrar();
    if (L.abierta) vuelta++; // Las poses de los platos anteriores ya no están arriba.
    memset(&reloj, 0, sizeof reloj);
    memset(&L, 0, sizeof L);
    if (etapas.activa) etapas.cerrar += ahora() - inicio;
}
static Codigo codigo_luz(unsigned escena, bool unidad) {
    unsigned i = L.contar ? 8u + L.breve : (L.breve ? 4u : 0u) + escena;
#ifdef _WIN32
#if __has_include("variantes.inc")
    return variantes[i][unidad];
#else
    (void)i;
    return unidad ? CODIGO(exponer_tarjeta) : CODIGO(exponer);
#endif
#else
    (void)unidad; (void)i;
    return CODIGO(exponer, RAYOS, VUELTA_GGX, MATERIA, caminos[i]);
#endif
}
#ifdef _WIN32
static void vigilar(void) {
    if ((vuelo.base || copia.cola || G.regular) && !vuelo.vigilando)
        vuelo.vigilando = SetConsoleCtrlHandler(interrumpir, TRUE);
}
#endif
void ft_luz_marcas(uint32_t pedir) {
    if (costo.activo == (pedir != 0)) return;
    // WebGPU negocia las marcas al abrir el dispositivo.
    if (L.abierta && !activo("FORMIR_RELOJ")) ft_luz_cerrar();
    costo.activo = pedir != 0;
}
static void empezar_cuentas(void) {
    if (costo.activo) costo.espera = costo.trazar = costo.limpiar = costo.limpieza_gpu = 0;
    cerrar_linea();
    bool continuo = activo("FORMIR_CALOR_CONTINUO");
    if (continuo != L.calor.activo) memset(&L.calor, 0, sizeof L.calor);
    L.calor.activo = continuo;
    memset(&L.linea, 0, sizeof L.linea);
    L.linea.activa = activo("FORMIR_LINEA");
    if (L.linea.activa) numero_cuadro++;
    L.revelar_us = L.bajada_bytes = 0;
    L.conservo = false;
    L.ocupado_us = L.simultaneos = L.solapado_us = 0;
    memset(L.subidos, 0, sizeof L.subidos);
    memset(L.cuentas, 0, sizeof L.cuentas);
    reloj.activo = reloj.huecos = 0;
    reloj.medidos = 0;
    reloj.parcial = false;
    L.con_ser = 0;
    L.faltan_ramas = false;
    L.muestra = L.fila = 0;
    if (L.apartada != 4) L.apartada = 0;
    memset(&envios, 0, sizeof envios);
    L.subir_us = L.trazar_us = L.bajar_us = L.envios = L.descanso_us = 0;
#ifdef _WIN32
    if (EN_VULKAN) return;
    G.maximo = 0;
    vigilar();
    copia.subidas = copia.bajadas = 0;
    vuelo.pico = 0;
    vuelo.cierres = vuelo.reciclados = vuelo.en_rango = 0;
    R.armar_us = P.subidos = 0;
    R.uso_unidad = false;
#endif
}
// Con el bloque lleno suma lo medido y empieza otro. Cada envío ya se esperó antes del siguiente.
static void vaciar_marcas(void) {
    bool medir = envios.medir;
    envios.medir = false;
    g_tiempos();
    envios.medir = medir;
    envios.fin = 0;
    reloj.n = 0;
}
static bool abrir_dispositivo(void) {
    uint64_t inicio = instante();
    bool bien = g_abrir();
    if (etapas.activa) etapas.dispositivo += ahora() - inicio;
    return bien;
}
static void contar_programa(uint64_t inicio) {
    uint64_t us = ahora() - inicio;
    L.programas_us += us;
    if (etapas.activa) { etapas.programas += us; etapas.creados++; }
}
// Los programas de luz leen además la tabla azul.
static bool paso_luz(Paso *p, const char *nombre, Codigo c) {
    uint64_t inicio = ahora();
    bool bien = g_paso(p, nombre, c);
    contar_programa(inicio);
    if (!bien) g_soltar_paso(p);
    p->azul = true;
    return bien;
}
static bool abrir_normal(void) {
    if (!abrir_dispositivo()) { ft_luz_cerrar(); return 0; }
#ifdef _WIN32
    // Ahí el trazado tarda minutos solo en prepararse y el procesador ya lo hace mejor. El limpiador sí se deja, para probarlo.
    if (G.programada && !activo("FORMIR_PROGRAMADA")) {
        ft_luz_cerrar();
        snprintf(motivo, sizeof motivo, "la tarjeta que da Windows es de programa, no real");
        return 0;
    }
#endif
    if (!g_azul(tablas_luz(), TABLAS_BYTES)) { ft_luz_cerrar(); return 0; }
    L.azul_bytes = TABLAS_BYTES;
#ifdef _WIN32
    const char *modo = getenv("FORMIR_RAYOS");
    bool a_mano = modo && !strcmp(modo, "mano");
    P.habilitada = pide_piezas();
    if (!a_mano && !dxr_abrir()) { ft_luz_cerrar(); return 0; }
    L.sin_arbol = activo("FORMIR_DIRECTA");
    if (activo("FORMIR_COPIA")) abrir_copia();
    bool ritmo = activo("FORMIR_RITMO"), continua = activo("FORMIR_CONTINUA");
    if (continua) abrir_vuelo();
    G.regular = ritmo || vuelo.base != NULL;
#endif
    g_reloj();
#ifdef _WIN32
    if (!G.regular) soltar_vuelo();
    if (G.regular && ritmo) L.objetivo = 140000u;
#endif
    return true;
}
static uint32_t abrir_luz(uint32_t medir, bool foto) {
    (void)medir;
    // El vídeo y el revelado dejan abierto el dispositivo habitual, incluso sin trazado directo.
    if (foto && (L.pico_video || bytes_revelado()) && activo("FORMIR_VULKAN")) ft_luz_cerrar();
    if (L.abierta) return 1;
#ifdef HAY_VULKAN
    vk_cayo = false;
#endif
    L.abrir_us = L.programas_us = 0;
    soltar_video();
    if (!en_vuelo) atomic_store(&parada, 0);
    (void)ft_tibia();
    uint64_t t0 = ahora();
    const char *envio = getenv("FORMIR_ENVIO");
    L.objetivo = envio && !strcmp(envio, "400") ? 400000u :
                 envio && !strcmp(envio, "100") ? 100000u : ENVIO_US;
    reloj.pedir = costo.activo || activo("FORMIR_RELOJ");
    L.medir = reloj.pedir || activo("FORMIR_MEDIR");
    L.sombras = activo("FORMIR_SOMBRAS");
    L.breve = L.sombras || activo("FORMIR_BREVE");
    L.contar = activo("FORMIR_CONTAR");
    L.especializar = !L.contar && activo("FORMIR_ESCENA");
#if defined(_WIN32) && !__has_include("variantes.inc")
    if (L.contar || L.breve || L.especializar) L.apartada = 4;
    L.contar = L.sombras = L.breve = L.especializar = false;
#endif
    L.pide_ser = activo("FORMIR_SER");
    const char *recorrido = getenv("FORMIR_RAYOS");
    L.pide_unidad = recorrido && !strcmp(recorrido, "tarjeta");
#ifdef _WIN32
    pedir_ser = L.pide_ser && !L.contar && (!recorrido || strcmp(recorrido, "mano"));
#endif
    L.conservar = activo("FORMIR_RESIDENTE");
    // Encendido salvo que se pida 0.
    const char *vecinos = getenv("FORMIR_VECINOS");
    L.vecinos = vecinos && !strcmp(vecinos, "0") ? 0 : VECINOS;
    if (foto && activo("FORMIR_VULKAN")) {
#ifdef HAY_VULKAN
        bool variante = L.contar || L.breve || L.especializar || (recorrido && !strcmp(recorrido, "mano"));
#ifdef _WIN32
        variante |= L.apartada == 4 || L.pide_ser || pide_piezas() || activo("FORMIR_DIRECTA");
#endif
        if (variante) {
            fprintf(stderr, "Vulkan: variante sin programa Vulkan. Se usa " RESPALDO ".\n");
        } else if (vk_luz()) {
            L.azul_bytes = TABLAS_BYTES;
            L.abierta = true;
            L.por_envio = 1u << 16;
            L.abrir_us = ahora() - t0;
            return 1;
        } else {
            bool perdido = K.perdido;
            vk_cerrar();
            if (perdido) return vk_descartar();
            fprintf(stderr, "Vulkan: %s. Se intenta " RESPALDO ".\n", motivo);
        }
#else
        fprintf(stderr, "Vulkan: se compiló sin cabeceras Vulkan 1.3 compatibles. Se intenta " RESPALDO ".\n");
#endif
    }
    if (!abrir_normal()) return 0;
    L.abierta = true; L.por_envio = 1u << 16; L.abrir_us = ahora() - t0;
    return 1;
}
uint32_t ft_luz_abrir(uint32_t medir) { return abrir_luz(medir, true); }
// Solo el productor duerme. Ni la pausa ni el descanso toman el cerrojo del
// laboratorio o publican una parada. El escritor y Ctrl+C pueden interrumpirlos.
// Fase -1 para los rayos, las demás son las de limpiar_video.
typedef struct { int fase; unsigned filas; uint64_t us; } Lote;
static int mirar_grados(void);
static bool descansar(uint64_t us, Lote lote, bool limite, int *g) {
    uint64_t pedido = us;
    unsigned tramos = 0;
    uint64_t inicio = ahora();
    while (us && !atomic_load(&parada)) {
        uint64_t tramo = us < 25000 ? us : 25000;
        dormir_us(tramo);
        tramos++;
        if (L.calor.activo) {
            uint64_t pasado = ahora() - inicio;
            us = pasado < pedido ? pedido - pasado : 0;
        } else us -= tramo;
    }
    uint64_t real = ahora() - inicio;
    L.descanso_us += real;
    if (etapas.activa) etapas.pausa += real;
    if (L.calor.activo) {
        L.calor.ultimo = inicio + real;
        L.calor.saldo -= real;
        // No guardar crédito indefinido por un despertar tardío.
        if (L.calor.saldo < -25000) L.calor.saldo = -25000;
    }
    int antes = *g;
    bool bien = !detenido();
    if (bien || L.linea.activa) *g = mirar_grados();
    if (L.linea.activa) {
        L.linea.pedido += pedido;
        L.linea.real += real;
        fprintf(stderr, "linea cuadro=%u siesta=%u etapa=%s fase=%d filas=%u lote_us=%llu "
                "limite=%d tramos=%u pedido_us=%llu real_us=%llu antes=%d despues=%d\n",
                numero_cuadro, ++L.linea.siestas, lote.fase < 0 ? "trazar" : "limpiar",
                lote.fase, lote.filas, (unsigned long long)lote.us, limite, tramos,
                (unsigned long long)pedido, (unsigned long long)real, antes, *g);
    }
    return bien;
}

static int mirar_grados(void) {
    uint64_t inicio = instante();
    int g = grados();
    if (etapas.activa) etapas.sensor += ahora() - inicio;
    if (g > L.tope) L.tope = g;
    return g;
}

// Una sola cuenta para todo el trabajo. No abonar como ocio el tiempo
// de la valla que ya está incluido en us, ni el de órdenes todavía en cola.
static uint64_t pausa_continua(int g, uint64_t us) {
    uint64_t fin = ahora(), lapso = fin - L.calor.ultimo;
    L.calor.ultimo = fin;
#ifdef _WIN32
    if (!EN_VULKAN && vuelo.pendientes) lapso = 0;
#endif
    uint64_t libre = lapso > us ? lapso - us : 0;
    if (libre >= 1000000) L.calor.media = L.calor.saldo = 0;
    if (L.calor.saldo > 0) {
        L.calor.saldo -= libre;
        if (L.calor.saldo < 0) L.calor.saldo = 0;
    }
    if (!us) return 0;
    // Media ponderada por tiempo de trabajo (constante de 200 ms).
    // Las lecturas al despertar no cuentan como trabajo a baja temperatura.
    if (!L.calor.media) L.calor.media = g;
    L.calor.media += (g - L.calor.media) * (us / (200000.0 + us));
    double inicio = ft_tibia() - 0.5;
    double proporcion = (L.calor.media - inicio) / (CALIENTE - 1 - inicio);
    if (proporcion > 0) L.calor.saldo += us * proporcion;
    if (L.calor.saldo > 1000000) L.calor.saldo = 1000000;
    // Aproximadamente un tic de Windows. El límite crudo no se aplaza.
    return L.calor.saldo >= 16000 ? (uint64_t)L.calor.saldo : 0;
}

static bool enfriar(Lote lote) {
    if (detenido()) return false;
    int g = mirar_grados();
#ifdef _WIN32
    // No dormir con trabajo pendiente ni perder una alarma al releer
    // el sensor después de esperar la valla.
    if (!EN_VULKAN && L.calor.activo && vuelo.pendientes &&
        (!g || g >= (int)ft_tibia() || L.calor.media > ft_tibia() - 0.5)) {
        uint64_t resto = 0;
        if (g >= CRITICA) detener(3);
        if (!terminar_vuelo(&resto) || detenido()) return false;
        L.ocupado_us += resto;
        lote.us += resto;
        int despues = mirar_grados();
        if (despues >= CRITICA || g < CALIENTE) g = despues;
    }
#endif
    if (g > 0 && g < CALIENTE) {
        uint64_t pausa = L.calor.activo ? pausa_continua(g, lote.us) :
                         lote.us ? ft_descanso_calor((uint32_t)g, ft_tibia(), lote.us) : 0;
        if (pausa && !descansar(pausa, lote, false, &g)) return false;
    }
    if (g < CALIENTE && (g > 0 || !L.calor.activo)) return !detenido();

    uint64_t inicio = ahora();
    for (;;) {
        if (g >= CRITICA) { detener(3); return false; }
        // Perder el sensor durante la pausa no confirma que ya se enfrió.
        if (g > 0 && g <= FRESCA) {
            L.calor.media = L.calor.saldo = 0;
            return !detenido();
        }
        uint64_t espera = ahora() - inicio;
        if (espera >= PLAZO_US) { detener(6); return false; }
        uint64_t falta = PLAZO_US - espera;
        if (!descansar(falta < 100000 ? falta : 100000, lote, true, &g)) return false;
    }
}

// Empieza un cuadro: borra lo que se midió y lo que se sumó.
uint32_t ft_luz_empezar(uint32_t ancho, uint32_t alto) {
    if (!L.abierta || !ancho || !alto || ancho > 3840u || alto > 3840u) return 0;
    soltar_video();
    nuevo_revelado(ancho, alto, false);
    L.ancho = ancho; L.alto = alto;
    uint64_t bytes = (uint64_t)ancho * alto * 52; // 13 números por punto: `CAMPOS` en trazador.blood
    if (L.contar) bytes += (uint64_t)ancho * alto * 8 * sizeof(float);
    empezar_cuentas();
    L.tope = 0;
    if (!enfriar((Lote){.fase=-1})) return 0;
    L.solo_final = false;
#ifdef HAY_VULKAN
    if (K.d) {
        K.armar_us = 0;
        K.tandas = K.franjas = 0;
        if (!ancho || !alto || (uint64_t)ancho * alto > SIZE_MAX / 52) return 0;
        if (vk_suma(bytes)) return 1;
        if (!vk_respaldo(false)) return 0;
    }
#endif
    if (bytes != L.suma.bytes) { g_soltar(&L.suma); if (!g_caja(&L.suma, bytes)) return 0; }
    return g_borrar(&L.suma);
}
static uint32_t llenar(uint32_t cual, const void *datos, size_t n) {
    if (detenido() || n > SIZE_MAX / MIDE[cual]) return 0;
    uint64_t t0 = ahora(), bytes = n * MIDE[cual], pide = bytes ? bytes : MIDE[cual];
#ifdef HAY_VULKAN
    if (K.d) {
        if (((L.lista[cual].r && pide <= L.lista[cual].bytes) || vk_reservar(cual, pide)) &&
            vk_escribir(cual, 0, datos, n, true)) {
            uint64_t us = ahora() - t0;
            L.subir_us += us;
            if (etapas.activa) etapas.subir += us;
            return 1;
        }
        if (!vk_respaldo(true)) return 0;
    }
#endif
    if (pide > L.lista[cual].bytes) {
        uint64_t crecimiento = pide - L.lista[cual].bytes;
        if (!cabe_video(crecimiento, 0)) {
#ifdef _WIN32
            if (!dxr_memoria() || !cabe_video(crecimiento, 0)) return 0;
#else
            return 0;
#endif
        }
        espejo[cual].valida = false;
        g_soltar(&L.lista[cual]);
        if (!g_caja(&L.lista[cual], pide)) return 0;
    }
    bool bien = subir_lista(cual, 0, datos, bytes, true);
    if (!bien) espejo[cual].valida = false;
    uint64_t duracion = ahora() - t0;
    L.subir_us += duracion;
    if (etapas.activa) etapas.subir += duracion;
    return bien;
}
// Cambia un pedazo de una lista que ya está arriba.
static uint32_t cambiar(uint32_t cual, uint64_t desde, const void *datos, size_t n) {
    if (detenido()) return 0;
    uint64_t t0 = ahora(), bytes = n * MIDE[cual], lugar = desde * MIDE[cual];
#ifdef HAY_VULKAN
    if (K.d) {
        uint64_t cabe = L.lista[cual].bytes / MIDE[cual];
        if (desde > cabe || n > cabe - desde) return 0;
        if (cual == 1 && (desde > K.triangulos || n > K.triangulos - desde)) return 0;
        if (vk_escribir(cual, desde, datos, n, false)) {
            uint64_t us = ahora() - t0;
            L.subir_us += us;
            if (etapas.activa) etapas.subir += us;
            return 1;
        }
        if (!vk_respaldo(true)) return 0;
    }
#endif
    if (lugar + bytes > L.lista[cual].bytes) return 0;
    bool bien = subir_lista(cual, lugar, datos, bytes, false);
    if (!bien) espejo[cual].valida = false;
    uint64_t duracion = ahora() - t0;
    L.subir_us += duracion;
    if (etapas.activa) etapas.subir += duracion;
    return bien;
}
uint32_t ft_luz_cambia_ramas(uint64_t desde, const void *d, size_t n) { return cambiar(0, desde, d, n); }
uint32_t ft_luz_cambia_triangulos(uint64_t desde, const void *d, size_t n) {
#ifdef _WIN32
    if (!EN_VULKAN && !L.directa && !dxr_reponer(&L.lista[1])) return 0;
#endif
    if (!cambiar(1, desde, d, n)) return 0;
#ifdef _WIN32
    if (EN_VULKAN) return 1;
    if (L.directa) return R.disp != NULL;
    return dxr_recibir(desde, d, n, false);
#else
    return 1;
#endif
}
static uint32_t llenar_normales(uint32_t *datos, uint32_t *lugares, uint64_t palabras) {
    uint32_t bien = llenar(2, datos, palabras / 12);
    free(N.lugar);
    free(N.datos);
    N.lugar = lugares;
    N.cabe = lugares + N.grupos;
    N.palabras = palabras;
    N.datos = NULL;
    free(datos);
    return bien;
}
// Lo que hay arriba. Vulkan ya guarda sus listas en RAM; los demás las bajan una sola vez, al primer cambio.
static const uint32_t *normales_arriba(void) {
#ifdef HAY_VULKAN
    if (K.d) return L.lista[2].r;
#endif
    if (!N.datos) {
        N.datos = malloc(N.palabras * 4);
        if (N.datos && !g_leer(&L.lista[2], N.datos, N.palabras * 4)) { free(N.datos); N.datos = NULL; }
    }
    return N.datos;
}
uint32_t ft_luz_cambia_normales(uint64_t desde, const void *d, size_t n) {
    if (!normales_juntas()) return cambiar(2, desde, d, n);
    if (!n) return !detenido();
    if (detenido() || desde > N.n || n > N.n - desde) return 0;
    const uint32_t *viejo = normales_arriba();
    if (!viejo) return 0;
    uint32_t a = (uint32_t)(desde / N_GRUPO), b = (uint32_t)((desde + n - 1) / N_GRUPO), inicio = N.lugar[a];
    size_t palabras = N.lugar[b] + N.cabe[b] - inicio;
    uint32_t *nuevo = calloc(palabras, 4), t[N_GRUPO * 12], junto[N_PEOR];
    if (!nuevo) return 0;
    bool cabe = true;
    for (uint32_t g = a; cabe && g <= b; g++) {
        uint32_t usa = n_juntar(t, n_grupo(viejo, g, desde, d, n, t), junto);
        cabe = usa <= N.cabe[g];
        if (cabe) memcpy(nuevo + (N.lugar[g] - inicio), junto, usa * 4u);
    }
    if (!cabe) {
        free(nuevo);
        uint32_t *lugares;
        uint64_t van;
        nuevo = n_armar(viejo, desde, d, n, &lugares, &van);
        return nuevo && llenar_normales(nuevo, lugares, van) && normales_juntas();
    }
    if (N.datos) memcpy(N.datos + inicio, nuevo, palabras * 4);
    uint32_t bien = cambiar(2, inicio / 12, nuevo, palabras / 12);
    free(nuevo);
    return bien && normales_juntas();
}
uint32_t ft_luz_ligas(const void *d, size_t n) {
#ifdef _WIN32
    if (!EN_VULKAN && P.habilitada && R.disp) ligas_poner(d, n);
#else
    (void)d; (void)n;
#endif
    return 1;
}
uint32_t ft_luz_locales(const void *d, size_t n) {
#ifdef _WIN32
    if (!EN_VULKAN && P.habilitada && R.disp) {
        vuelta++;
        L.directa = true;
        return piezas_locales(d, n);
    }
#else
    (void)d; (void)n;
#endif
    return 0;
}
uint32_t ft_luz_cambia_locales(uint64_t desde, const void *d, size_t n) {
#ifdef _WIN32
    return L.directa && piezas_cambiar(desde, d, n);
#else
    (void)desde; (void)d; (void)n;
    return 0;
#endif
}
uint32_t ft_luz_ramas(const void *d, size_t n) {
    vuelta++;
#ifdef _WIN32
    if (!EN_VULKAN && L.directa && R.disp) {
        piezas_soltar();
        g_soltar(&R.mundo);
        R.n = 0;
    }
#endif
    L.directa = false;
#ifdef _WIN32
    if (!EN_VULKAN && L.sin_arbol && R.disp && !n) {
        espejo[0].valida = false;
        g_soltar(&L.lista[0]);
        return 1;
    }
#endif
    return llenar(0, d, n);
}
uint32_t ft_luz_triangulos(const void *d, size_t n) {
    if (!llenar(1, d, n)) return 0;
#ifdef _WIN32
    if (EN_VULKAN) return 1;
    if (L.directa) return R.disp && R.n == n;
    return dxr_recibir(0, d, n, true);
#else
    return 1;
#endif
}
uint32_t ft_luz_normales(const void *d, size_t n) {
    n_olvidar();
    N.n = n;
    if (!n || !normales_juntas()) return llenar(2, d, n);
    if (n > UINT32_MAX - N_GRUPO) return 0;
    N.grupos = (uint32_t)((n + N_GRUPO - 1) / N_GRUPO);
    uint32_t *lugares;
    uint64_t palabras;
    uint32_t *datos = n_armar(NULL, 0, d, n, &lugares, &palabras);
    if (!datos) return 0;
    uint32_t bien = llenar_normales(datos, lugares, palabras);
    // Vulkan pudo dejar su sitio a un respaldo que todavía lee las normales sueltas.
    return bien && !normales_juntas() ? llenar(2, d, n) : bien;
}
// Cada material dice si basta el programa sencillo: las clases 6, 15 y 16 son planetas, la 7 es roca, la 8 paneles, la 14 lleva historia, 18 y 19 son concreto y tierra, la 20 es vidrio, la 23 es un medio (solo viaja si la escena los lleva), y `n0` lleva a su brillo.
uint32_t ft_luz_pintadas(const void *d, size_t n) {
    L.hay_agua = false;
#ifdef _WIN32
    G.liquido = false;
#endif
    L.pide_dibujo = L.pide_completo = L.semilla_larga = false;
    L.material = 3;
    for (size_t i = 0; i < n; i++) {
        uint32_t clase, brillo, baja;
        memcpy(&clase, (const uint8_t *)d + i * MIDE[3] + 12, sizeof clase);
        memcpy(&brillo, (const uint8_t *)d + i * MIDE[3] + 72, sizeof brillo);
        // La clase marca semillas largas en pinturas y cabeceras de receta.
        // También se reserva margen para los acarreos de las capas.
        memcpy(&baja, (const uint8_t *)d + i * MIDE[3] + 44, sizeof baja);
        if ((clase & 0x80000000u) || baja >= 0xffff0000u) L.semilla_larga = true;
        uint32_t modo;
        memcpy(&modo, (const uint8_t *)d + i * MIDE[3] + 76, sizeof modo);
        if ((clase == 1 || clase == 5) && (modo & 16u)) L.pide_dibujo = true;
        if (clase == 21 || clase == 23) L.hay_agua = true;
#ifdef _WIN32
        if (clase == 21 || clase == 23) G.liquido = true;
#endif
        if (clase == 4 && (modo & 32u)) L.pide_completo = true;
        if (clase == 6 || (clase >= 15 && clase <= 21 && clase != 17) || clase == 23 || clase == 7 || clase == 8 || clase == 14 || brillo) L.pide_completo = true;
        float relieve;
        memcpy(&relieve, (const uint8_t *)d + i * MIDE[3] + 60, sizeof relieve);
        if (clase && relieve > 0) L.material = 1;
        else if (clase && L.material == 3) L.material = 2;
    }
    return llenar(3, d, n);
}
// El `n2` de una pieza no es cero si lleva relieve lejano, y eso solo lo sabe el programa completo.
uint32_t ft_luz_marcos(const void *d, size_t n) {
    uint32_t lejos = 0;
    if (n) memcpy(&lejos, (const uint8_t *)d + 44, sizeof lejos);
    L.pide_lejos = lejos != 0;
#ifdef _WIN32
    if (!EN_VULKAN && L.directa && (!R.disp || !piezas_marcos(d, n))) return 0;
#endif
    return llenar(4, d, n);
}
// Las imágenes pueden ocupar cientos de MB: se sueltan al cambiar a una toma que no las lleva.
static void soltar_imagen(void) {
    if (!L.imagen) return;
    L.imagen = false;
    espejo[6].valida = false;
#ifdef HAY_VULKAN
    if (K.d) { vk_soltar_lista(6); vk_soltar(&K.cajas[6]); return; }
#endif
    g_soltar(&L.lista[6]);
}
// Los programas de Windows compilados antes de la luz de panel la verían como una bola: ahí la toma sigue en el procesador.
uint32_t ft_luz_lamparas(const void *d, size_t n) {
    if (n > 2097152u) return 0;
#if defined(_WIN32) && !(defined(FORMIR_PANEL_GPU) && defined(FORMIR_PANEL_DXR))
    if (!EN_VULKAN) for (size_t i = 0; i < n; i++) {
        uint32_t ancho;
        memcpy(&ancho, (const uint8_t *)d + i * 64 + 52, sizeof ancho);
        if (ancho) { snprintf(motivo, sizeof motivo, "la luz de panel necesita regenerar los programas de la tarjeta"); return 0; }
    }
#endif
    return llenar(5, d, n);
}
uint32_t ft_luz_claros(const void *d, size_t n) {
    L.entorno = 0;
    soltar_imagen();
    return llenar(6, d, n);
}

// Un solo envío. La copia residente compara bloques de 32 bytes, dos vec4u.
// Hasta 128 MiB por enlace como las lámparas, también con el relleno final.
uint32_t ft_luz_banco(const void *d, size_t n) {
#if defined(_WIN32) && (!defined(FORMIR_ENTORNO_GPU) || !defined(FORMIR_ENTORNO_DXR))
    snprintf(motivo, sizeof motivo, "para el entorno falta regenerar con generar.sh luz");
    return 0;
#endif
    L.entorno = 0;
    soltar_imagen();
    const uint32_t *b = d;
    if (!b || n < 16 || n % 8 || n > 134217728u / 4 ||
        b[0] != 2 || b[1] > 16 || b[2] != 2 + 2*b[1] || b[2] > n/4 - 2 || b[3] != n/4 - b[2]) goto mal_banco;
    const uint32_t *e = b + 4*b[2];
    if (e[0] > 4096 || e[1] > 2048) goto mal_banco;
    size_t fin = 4*b[2] + 8;
    if (e[5]) {
        if (!e[0] || !e[1] || e[5] != fin) goto mal_banco;
        fin += e[0]*e[1];
    }
    if (e[6]) {
        if (e[6] != fin || e[7] != fin + 256) goto mal_banco;
        fin += 256 + 2*256*512;
    }
    if ((!e[5] && !e[6]) || fin > n || n - fin >= 8) goto mal_banco;
#ifdef HAY_VULKAN
    if (K.d) {
        vk_error("el banco de entorno requiere " RESPALDO);
        if (!vk_respaldo(true)) return 0;
    }
#endif
    if (!llenar(6, d, n / 8)) return 0;
    L.entorno = (e[5] ? MAPA_ENTORNO : 0) | (e[6] ? BUSCAR_ENTORNO : 0);
    L.claros = b[1];
    serie_banco++;
    return 1;
mal_banco:
    snprintf(motivo, sizeof motivo, "tamaño o desplazamientos incorrectos del banco de entorno");
    return 0;
}

// Un trozo del banco, directo a la tarjeta: los puntos de las imágenes no se guardan dos veces en la RAM.
static bool poner_imagen(uint64_t lugar, const void *d, uint64_t bytes) {
    uint64_t t0 = ahora();
    bool bien;
#ifdef HAY_VULKAN
    if (K.d) bien = vk_poner(6, lugar, d, bytes);
    else
#endif
    bien = g_poner(&L.lista[6], lugar, d, bytes);
    if (!bien) { soltar_imagen(); return false; }
    uint64_t us = ahora() - t0;
    L.subidos[6] += bytes;
    L.subir_us += us;
    if (etapas.activa) etapas.subir += us;
    return true;
}
// El banco con imágenes y capas. Aquí llegan las listas; los puntos siguen con `ft_luz_imagen_trozo`. Todo se cuenta en palabras de 32 bits.
// La segunda vec4u dice dónde empiezan los apoyos de cada triángulo (en palabras), los apoyos, las tintas y los mapas (en vec4u).
uint32_t ft_luz_imagen(uint64_t total, const void *d, size_t n) {
#if defined(_WIN32) && !defined(HAY_exponer_imagen)
    snprintf(motivo, sizeof motivo, "para las imágenes falta regenerar con generar.sh imagen");
    return 0;
#endif
    if (!L.abierta || detenido()) return 0;
    L.entorno = 0;
    soltar_imagen();
    const uint32_t *b = d;
    if (!b || n < 16 || n % 8 || total % 8 || total < n || total > UINT32_MAX || b[0] != 2 || b[1] > 16 || b[2] != 2 + 2*b[1] ||
        b[2] > n/4 - 2 || b[4] > n || b[5] > n/4 || b[6] > n/4 || b[7] > n/4) goto mal_banco;
    const uint32_t *e = b + 4*b[2];
    if (e[0] > 4096 || e[1] > 2048 || (e[5] && (!e[0] || !e[1] || e[5] + (uint64_t)e[0] * e[1] > n)) ||
        (e[6] && (e[7] != e[6] + 256 || e[6] + 256ull + 2*256*512 > n))) goto mal_banco;
    // Cada nivel tiene que caber: la tarjeta no revisa lo que lee. La cuenta de mapas va en el cuarto número.
    for (uint64_t i = b[7]; i < b[7] + 2ull * b[3]; i += 2) {
        if (i + 2 > n/4) goto mal_banco;
        const uint32_t *m = b + 4*i;
        if (!m[0] || m[0] > 32 || (uint64_t)m[2] + m[0] > n/4 || (m[1] == 0 && (uint64_t)m[3] + 256 > n)) goto mal_banco;
        for (uint32_t j = 0; j < m[0]; j++) {
            const uint32_t *v = b + 4*((uint64_t)m[2] + j);
            if (!v[1] || !v[2] || v[1] > 65536 || v[2] > 65536 || v[0] + (uint64_t)v[1] * v[2] > total) goto mal_banco;
        }
    }
    uint64_t bytes = total * 4;
#ifdef HAY_VULKAN
    if (K.d && !(vk_programa_listo(4) && vk_banco(bytes)) && !vk_respaldo(true)) return 0;
    if (!K.d)
#endif
    {
        uint64_t concedida = 0, libre = 0;
        // Al soltar un banco grande la tarjeta lo devuelve con el siguiente envío: por eso se suelta antes de preguntar.
        g_soltar(&L.lista[6]);
        espejo[6].valida = false;
        if (g_memoria(&concedida, &libre) && libre < bytes + MARGEN_IMAGEN) {
            snprintf(motivo, sizeof motivo, "las imágenes piden %.0f MB y en la tarjeta quedan %.0f MB libres", bytes / 1048576.0, libre / 1048576.0);
            return 0;
        }
        if (!cabe_video(bytes, 0)) {
#ifdef _WIN32
            if (!dxr_memoria() || !cabe_video(bytes, 0)) return 0;
#else
            return 0;
#endif
        }
        if (!g_caja(&L.lista[6], bytes)) return 0;
    }
    L.imagen = true;
    L.falta_imagen = total - n;
    if (!poner_imagen(0, d, n * 4)) return 0;
    L.entorno = (e[5] ? MAPA_ENTORNO : 0) | (e[6] ? BUSCAR_ENTORNO : 0);
    L.claros = b[1];
    serie_banco++;
    return 1;
mal_banco:
    snprintf(motivo, sizeof motivo, "tamaño o desplazamientos incorrectos del banco de imágenes");
    return 0;
}
// Los puntos van en orden y sin huecos, cuatro bytes cada uno.
uint32_t ft_luz_imagen_trozo(uint64_t desde, const void *d, size_t n) {
    if (!L.imagen || detenido() || n % 4 || n / 4 > L.falta_imagen || desde * 4 != L.lista[6].bytes - L.falta_imagen * 4) return 0;
    if (!n) return 1;
    if (!poner_imagen(desde * 4, d, n)) return 0;
    L.falta_imagen -= n / 4;
    return 1;
}

// Las estrellas y la nebulosa no dependen de una pieza: las piden los ajustes de cada cuadro.
static bool va_completo(void) { return L.pide_humo || L.pide_amplio || L.pide_rapida || L.pide_completo || L.pide_cielo || L.pide_lejos; }
#if defined(FORMIR_PAREJA_GPU) && defined(FORMIR_PAREJA_DXR)
static Paso *paso_pareja(bool unidad) {
    // El de dibujo no lleva parejas: con ellas esos materiales van en el completo.
    unsigned tipo = L.pide_rapida ? 2 : va_completo() || L.pide_dibujo ? 1 : 0;
    Paso *p = &L.parejas[tipo][unidad];
    if (!p->paso) {
        const Codigo codigos[3][2] = {
            {CODIGO(pareja_exponer), CODIGO(pareja_exponer_tarjeta)},
            {CODIGO(pareja_exponer_completo), CODIGO(pareja_exponer_tarjeta_completo)},
            {CODIGO(pareja_exponer_rapida), CODIGO(pareja_exponer_tarjeta_rapida)}
        };
        if (!paso_luz(p, unidad ? "exponer_tarjeta" : "exponer", codigos[tipo][unidad])) return NULL;
    }
    return p;
}
#endif
#ifdef _WIN32
#include "agua.inc"
#endif
static Paso *paso_a_mano(void) {
#ifdef _WIN32
    if (G.liquido) {
        if (!L.agua.paso && !paso_luz(&L.agua, "exponer", CODIGO(agua_arbol))) return NULL;
        return &L.agua;
    }
#endif
#if defined(FORMIR_PAREJA_GPU) && defined(FORMIR_PAREJA_DXR)
    if (L.pide_pareja) return paso_pareja(false);
#endif
    if (L.pide_humo) {
#if !defined(_WIN32) || defined(HAY_exponer_humo)
        if (!L.humo.paso && !paso_luz(&L.humo, "exponer", CODIGO(exponer_humo, RAYOS, AMPLIO, VUELTA_GGX, MATERIA, VOLUMEN, BRILLOS, PROCESOS, CINE, PLANETA, CIELO, caminos[11]))) return NULL;
        return &L.humo;
#else
        snprintf(motivo, sizeof motivo, "falta regenerar con generar.sh luz");
        return NULL;
#endif
    }
    if (L.pide_imagen) {
#if !defined(_WIN32) || defined(HAY_exponer_imagen)
        if (!L.con_imagen.paso && !paso_luz(&L.con_imagen, "exponer", CODIGO(exponer_imagen, RAYOS, AMPLIO, VUELTA_GGX, MATERIA, MATERIA_RAPIDA, BRILLOS, PROCESOS, CINE, PLANETA, CIELO, caminos[12]))) return NULL;
        return &L.con_imagen;
#else
        snprintf(motivo, sizeof motivo, "falta regenerar con generar.sh imagen");
        return NULL;
#endif
    }
    if (L.pide_amplio) {
#if !defined(_WIN32) || defined(HAY_exponer_amplio)
        if (!L.amplio.paso && !paso_luz(&L.amplio, "exponer", CODIGO(exponer_amplio, RAYOS, AMPLIO, VUELTA_GGX, MATERIA, MATERIA_RAPIDA, BRILLOS, PROCESOS, CINE, PLANETA, CIELO, caminos[10]))) return NULL;
        return &L.amplio;
#else
        snprintf(motivo, sizeof motivo, "falta regenerar con generar.sh luz");
        return NULL;
#endif
    }
    if (L.pide_rapida) {
        if (!L.rapida.paso && !paso_luz(&L.rapida, "exponer", CODIGO(exponer_rapida, RAYOS, COMPLETO, VUELTA_GGX, MATERIA, MATERIA_RAPIDA, BRILLOS, PROCESOS, CINE, PLANETA, CIELO, caminos[10]))) return NULL;
        return &L.rapida;
    }
#if !defined(_WIN32) || defined(GUIAS_25_exponer_dibujo)
    if (!va_completo() && L.pide_dibujo) {
        if (!L.dibujo.paso && !paso_luz(&L.dibujo, "exponer", CODIGO(exponer_dibujo, RAYOS, DIBUJO, VUELTA_GGX, MATERIA, caminos[0]))) return NULL;
        return &L.dibujo;
    }
#endif
    if (!va_completo() && !L.pide_dibujo) {
        if (!L.paso.paso && !paso_luz(&L.paso, "exponer", CODIGO(exponer, RAYOS, VUELTA_GGX, MATERIA, caminos[0]))) return NULL;
        return &L.paso;
    }
    if (!L.completo.paso && !paso_luz(&L.completo, "exponer", CODIGO(exponer_completo, RAYOS, COMPLETO, VUELTA_GGX, MATERIA, BRILLOS, PROCESOS, CINE, PLANETA, CIELO, caminos[0]))) return NULL;
    return &L.completo;
}
#ifdef _WIN32
static Paso *con_unidad(void) {
    if (G.liquido) {
        if (!R.agua.paso && !paso_luz(&R.agua, "exponer_tarjeta", CODIGO(agua_unidad))) return NULL;
        return &R.agua;
    }
#if defined(FORMIR_PAREJA_GPU) && defined(FORMIR_PAREJA_DXR)
    if (L.pide_pareja) return paso_pareja(true);
#endif
    if (L.pide_humo) {
#if defined(HAY_exponer_tarjeta_humo)
        if (!R.humo.paso && !paso_luz(&R.humo, "exponer_tarjeta", CODIGO(exponer_tarjeta_humo))) return NULL;
        return &R.humo;
#else
        return NULL;
#endif
    }
    if (L.pide_imagen) {
#ifdef HAY_exponer_tarjeta_imagen
        if (!R.con_imagen.paso && !paso_luz(&R.con_imagen, "exponer_tarjeta", CODIGO(exponer_tarjeta_imagen))) return NULL;
        return &R.con_imagen;
#else
        return NULL;
#endif
    }
    if (L.pide_amplio) {
#ifdef HAY_exponer_tarjeta_amplio
        if (!R.amplio.paso && !paso_luz(&R.amplio, "exponer_tarjeta", CODIGO(exponer_tarjeta_amplio))) return NULL;
        return &R.amplio;
#else
        return NULL;
#endif
    }
    if (L.pide_rapida) {
        if (!R.rapida.paso && !paso_luz(&R.rapida, "exponer_tarjeta", CODIGO(exponer_tarjeta_rapida))) return NULL;
        return &R.rapida;
    }
#ifdef GUIAS_25_exponer_tarjeta_dibujo
    if (!va_completo() && L.pide_dibujo) {
        if (!R.dibujo.paso && !paso_luz(&R.dibujo, "exponer_tarjeta", CODIGO(exponer_tarjeta_dibujo))) return NULL;
        return &R.dibujo;
    }
#endif
    if (!va_completo() && !L.pide_dibujo) {
        if (!R.paso.paso && !paso_luz(&R.paso, "exponer_tarjeta", CODIGO(exponer_tarjeta))) return NULL;
        return &R.paso;
    }
    if (!R.completo.paso && !paso_luz(&R.completo, "exponer_tarjeta", CODIGO(exponer_tarjeta_completo))) return NULL;
    return &R.completo;
}
#endif

#ifdef _WIN32
static bool falta_arbol(void) { return L.directa || (L.sin_arbol && !L.lista[0].r); }
#endif
// FORMIR_BREVE, SOMBRAS, CONTAR, ESCENA y SER salen del programa sencillo y suman 13 números por punto.
// Con dibujo, con el completo o con los 25 del vídeo se apartan; `apartada` dice por qué: 1 completo o dibujo, 2 vídeo, 3 no se pudo preparar, 4 falta variantes.inc, 5 la derivada de los materiales, 6 las parejas, 7 el entorno.
static Paso *variante(Caja **cajas, uint32_t *a, bool unidad, uint32_t video) {
    cajas[4] = &L.lista[4];
    L.escena = 0;
#if defined(FORMIR_PAREJA_GPU) && defined(FORMIR_PAREJA_DXR)
    // Las variantes y SER se generan sin parejas: con ellas se usa su propio programa.
    if (L.pide_pareja) { if (L.apartada != 4) L.apartada = 6; return NULL; }
    if (L.apartada == 6) L.apartada = 0;
#endif
    if (!L.breve && !L.contar && !L.especializar && (!L.pide_ser || L.apartada == 4)) return NULL;
    L.apartada = L.entorno ? 7 : video ? 2 : L.pide_rapida ? 5 : va_completo() || L.pide_dibujo ? 1 : 0;
    if (L.apartada) return NULL;
    float densidad;
    memcpy(&densidad, a + 30, 4);
    unsigned escena = L.especializar && !(densidad > 0) ? L.material : 0;
    if (!escena && !L.breve && !L.contar) return NULL;
    // El lugar de las estrellas está libre en el programa sencillo.
    const float umbral = L.sombras ? 1.0f / 1024.0f : 0.0f;
    memcpy(a + 31, &umbral, 4);
    L.escena = escena;
    // El diseño automático de wgpu omite las listas sin lectores.
    if (escena == 3) cajas[4] = NULL;
    return &L.especiales[escena][unidad];
}
static Paso *preparar_variante(Paso *p, Caja **cajas, uint32_t *a, bool unidad) {
    if (p && (p->paso || paso_luz(p, "exponer", codigo_luz(L.escena, unidad)))) return p;
    if (p) {
        L.apartada = 3;
        L.escena = 0;
        cajas[4] = &L.lista[4];
        a[31] = 0; // La variante solo se ofrece si no había estrellas.
    }
#ifdef _WIN32
    if (unidad) return con_unidad();
#endif
    return paso_a_mano();
}
void ft_luz_solo_final(uint32_t si) {
    // Vulkan baja la suma completa; el pedido queda guardado por si el cuadro pasa al respaldo.
    L.solo_final = si != 0;
    if (EN_VULKAN) return;
    if (si) g_limitar_lectura((uint64_t)L.ancho * L.alto * 4u);
    else if (bytes_revelado()) soltar_revelar();
}
// Suma las muestras que piden los ajustes. Las reparte en envíos cortos: varias muestras de toda la imagen, o una por franjas.
static uint32_t trazar_en(const void *ajustes, size_t n, Caja *destino, uint32_t video) {
    if (n != 1 || !L.abierta || !destino->bytes) return 0;
    if ((en_vuelo && !seguir()) || !enfriar((Lote){.fase=-1})) return 0;
    uint32_t a[AJUSTES / 4];
    memcpy(a, ajustes, sizeof a);
    const uint32_t ancho = a[16], alto = a[17], van = a[18], cuantas = a[19];
    if (!video && (ancho != L.ancho || alto != L.alto)) return 0;
    if (a[22] > L.lista[5].bytes / MIDE[5]) return 0;
    if ((a[27] & BITS_ENTORNO) != L.entorno || (L.entorno && a[23] != L.claros)) {
        snprintf(motivo, sizeof motivo, "el banco de entorno no corresponde a la toma");
        return 0;
    }
    L.pide_imagen = (a[27] & CON_IMAGEN) != 0;
    if (L.pide_imagen != L.imagen || (L.imagen && (L.falta_imagen || a[23] != L.claros))) {
        snprintf(motivo, sizeof motivo, "el banco de imágenes no corresponde a la toma");
        return 0;
    }
    if (L.pide_imagen && (a[27] & 1u << 16)) { snprintf(motivo, sizeof motivo, "el humo todavía no lleva imágenes ni capas"); return 0; }
    L.pide_amplio = L.pide_imagen || a[22] > 8u || L.semilla_larga || (a[27] & (64u | CON_REPARTO)) || L.entorno;
    L.pide_cielo = (a[31] | a[35]) != 0;
    Caja *cajas[8];
    for (int i = 0; i < LISTAS; i++) cajas[i] = &L.lista[i];
    // Bits 0 mezcla, 1-2 vídeo, 3-5 material, 6 sueltos, 7 dibujo nuevo, 8-15 muestreo, 16 humo, 17 potencia, 18 vidrio, 19 mate, 20 barniz, 22 mapa, 23 búsqueda del entorno, 25 imágenes y capas, 26 árbol de luces.
    L.pide_rapida = (a[27] & 16u) != 0;
    L.pide_humo = (a[27] & 1u << 16) != 0;
#ifdef HAY_VULKAN
    if (K.d) {
        if ((uint64_t)ancho * alto * (video ? 100u : 52u) != destino->bytes) return 0;
        unsigned modo = L.pide_imagen ? 4 : L.pide_amplio ? 2 : L.pide_rapida ? 3 : va_completo();
        if (!vk_paso_luz(modo, a[27]) && (video || !vk_respaldo(true))) return 0;
    }
#endif
#if defined(_WIN32) && !defined(FORMIR_MUESTREO_GPU)
    if (!EN_VULKAN && (a[27] >> 8) != 0u) { snprintf(motivo, sizeof motivo, "falta regenerar con generar.sh"); return 0; }
#endif
#if defined(_WIN32) && (!defined(FORMIR_PAREJA_GPU) || !defined(FORMIR_PAREJA_DXR))
    if (!EN_VULKAN && (a[27] & (192u << 8))) { snprintf(motivo, sizeof motivo, "falta regenerar con generar.sh luz"); return 0; }
#endif
#if defined(_WIN32) && !defined(FORMIR_DIBUJO_GPU)
    if (!EN_VULKAN && !G.liquido && (a[27] & (128u | 1u << 18))) { snprintf(motivo, sizeof motivo, "falta regenerar con generar.sh luz"); return 0; }
#endif
#if defined(_WIN32) && (!defined(FORMIR_PESO_GPU) || !defined(FORMIR_PESO_DXR))
    if (!EN_VULKAN && !G.liquido && (a[27] & (1u << 17))) { snprintf(motivo, sizeof motivo, "falta regenerar con generar.sh luz"); return 0; }
#endif
#if defined(_WIN32) && (!defined(FORMIR_REPARTO_GPU) || !defined(FORMIR_REPARTO_DXR))
    if (!EN_VULKAN && (a[27] & CON_REPARTO)) { snprintf(motivo, sizeof motivo, "las luces elegidas por su aporte piden regenerar con generar.sh luz"); return 0; }
#endif
#if defined(_WIN32) && !defined(FORMIR_REPARTO_IMAGEN)
    if (!EN_VULKAN && L.pide_imagen && (a[27] & CON_REPARTO)) { snprintf(motivo, sizeof motivo, "las luces elegidas por su aporte con imágenes piden regenerar con generar.sh imagen"); return 0; }
#endif
    // El programa amplio y el de humo no llevan parejas: ahí se saca una sola prueba.
    if (L.pide_amplio || L.pide_humo) a[27] &= ~(192u << 8);
#if defined(FORMIR_PAREJA_GPU) && defined(FORMIR_PAREJA_DXR)
    L.pide_pareja = (a[27] & (192u << 8)) != 0;
#endif
    const uint32_t extras = L.pide_amplio || L.pide_humo ? (7u << 3) | 64u : 0u;
    a[27] = (a[27] & (1u | 128u | 255u << 8 | 1u << 17 | 1u << 18 | 3u << 19 | BITS_ENTORNO | 1u << 24 | CON_IMAGEN | CON_REPARTO | extras)) | (video << 1);
    if (L.hay_agua) a[27] |= 1u << 21;
    cajas[LISTAS] = destino;
    Paso *paso = NULL;
#ifdef _WIN32
    if (!EN_VULKAN && G.liquido && (L.pide_amplio || L.pide_rapida || L.pide_humo)) {
        snprintf(motivo, sizeof motivo, "el líquido necesita el programa completo sin derivadas, humo ni entorno");
        return 0;
    }
    if (!EN_VULKAN && R.disp && ((!vuelo.base && !g_subida(256)) || (!video && !g_bajada(L.solo_final ? (uint64_t)ancho * alto * 4u : destino->bytes)) || !dxr_preparar())) return 0;
    bool unidad = !EN_VULKAN && R.mundo.r != NULL;
#else
    const bool unidad = false;
#endif
    // SER, la variante y el programa general son alternativas. Solo se crea el elegido.
#ifdef HAY_SER
    Orden *orden = NULL;
#endif
#ifdef _WIN32
    if (unidad) {
        paso = variante(cajas, a, true, video);
#ifdef HAY_SER
        if (!L.contar && L.pide_ser && !L.apartada && (uint64_t)ancho * alto <= (1ull << 30)) {
            unsigned indice = (L.breve ? 4 : 0) + L.escena;
            bool nuevo = !ordenes[indice].intento;
            uint64_t antes = nuevo ? ahora() : 0;
            orden = ser_preparar(indice);
            if (nuevo) contar_programa(antes);
        }
        if (!orden)
#endif
        {
            paso = preparar_variante(paso, cajas, a, true);
            if (!paso && !dxr_mano(SIN_PROGRAMA)) return 0;
            unidad = paso != NULL;
        }
    }
    // Sin ramas arriba no se puede trazar a mano. Quien llama las sube y repite la misma tanda.
    if (!EN_VULKAN && !unidad && falta_arbol()) { L.faltan_ramas = true; return 0; }
    if (unidad) cajas[0] = &R.mundo;
#endif
    if (!EN_VULKAN && !unidad) {
        paso = preparar_variante(variante(cajas, a, false, video), cajas, a, false);
        if (!paso) return 0;
    }
    // El otro programa tarda distinto: se vuelve a tantear desde envíos cortos.
    int modo = L.pide_imagen ? 5 : L.pide_humo ? 3 : L.pide_amplio ? 2 : va_completo() ? 1 : L.pide_dibujo ? 4 : 0;
    if (modo != L.modo_anterior) { L.modo_anterior = modo; L.por_envio = 1u << 16; }
    uint64_t t0 = ahora(), imagen = (uint64_t)ancho * alto;
    uint32_t k = L.muestra, fila = L.fila;
    L.muestra = L.fila = 0;
    L.faltan_ramas = false;
    bool bien = true;
    reloj.n = 0;
#ifdef _WIN32
    if (!EN_VULKAN) {
        G.anterior = 0;
        vuelo.trazando = vuelo.base != NULL;
    }
#endif
    etapas.trazando = etapas.activa;
    envios.medir = L.medir;
    envios.fin = 0;
    while (k < cuantas && bien) {
#ifdef _WIN32
        uint64_t recogido = 0;
        if (detenido() || (vuelo.trazando && (!siguiente_turno(&recogido) || detenido()))) { bien = false; break; }
        // El control original con anillo solo enfría después de recogerlo.
        Lote previo_lote = {.fase=-1};
        // En modo continuo el turno recogido se cuenta aquí, una sola vez y antes de cualquier pausa.
        if (L.calor.activo && vuelo.trazando) { L.ocupado_us += recogido; previo_lote.us = recogido; recogido = 0; }
        if (!vuelo.trazando || L.calor.activo)
#else
        const Lote previo_lote = {.fase=-1};
#endif
        if (!enfriar(previo_lote) || (en_vuelo && !seguir())) { bien = false; break; }
        uint32_t filas = alto, muestras = 1;
        uint64_t presupuesto = L.por_envio;
#ifdef _WIN32
        if (!EN_VULKAN && G.regular) {
            // Redondear a muestras completas sólo si el coste previsto cabe en 160 ms.
            uint64_t redondo = (presupuesto + imagen / 2) / imagen * imagen;
            if (redondo > presupuesto && redondo * L.objetivo <= presupuesto * 160000u)
                presupuesto = redondo;
            vuelo.presupuesto[G.turno] = L.por_envio;
        }
#endif
        if (fila == 0 && presupuesto >= imagen) { uint64_t m = presupuesto / imagen; muestras = m < cuantas - k ? (uint32_t)m : cuantas - k; }
        else { uint64_t f = presupuesto / ancho / 8 * 8; if (f < 8) f = 8; filas = f < alto - fila ? (uint32_t)f : alto - fila; }
        a[18] = van + k; a[19] = muestras; a[20] = fila; a[21] = filas;
        unsigned antes_marca = en_vuelo ? atomic_load(&marca) : 0;
        if (reloj.pedir && reloj.n >= MAX_MARCAS) vaciar_marcas();
        uint64_t t1 = ahora();
#ifdef _WIN32
        unsigned marcas_previas = reloj.n;
#endif
#ifdef HAY_SER
        if (orden) {
            bien = ser_correr(orden, cajas, a);
            if (bien) L.con_ser++;
        } else
#endif
#ifdef HAY_VULKAN
        if (K.d) {
            bien = vk_correr(K.modo, a);
            if (!bien) fprintf(stderr, "Vulkan: falló el envío, suma incierta (%s).\n", motivo);
        } else
#endif
        bien = g_correr(paso, cajas, a, 0, (ancho + 7) / 8, (filas + 7) / 8);
#ifdef _WIN32
        if (!bien && unidad && G.cierre == E_OUTOFMEMORY && terminar_vuelo(&recogido) && dxr_reintentar()) {
            reloj.n = marcas_previas;
#ifdef HAY_SER
            orden = NULL;
#endif
            if (falta_arbol()) {
                L.faltan_ramas = true;
                L.muestra = k;
                L.fila = fila;
                break;
            }
            unidad = false;
            paso = preparar_variante(variante(cajas, a, false, video), cajas, a, false);
            if (!paso) break;
            cajas[0] = &L.lista[0];
            bien = g_correr(paso, cajas, a, 0, (ancho + 7) / 8, (filas + 7) / 8);
        }
        if (bien && unidad) R.uso_unidad = true;
#endif
        uint64_t fin = ahora(), us = fin - t1, hecho = (uint64_t)ancho * filas * muestras;
        if (costo.activo) costo.trazar += us;
        if (bien && L.medir) {
            envios.fin = fin;
            envios.puntos += (uint64_t)ancho * filas;
            envios.llamadas += hecho;
        }
#ifdef _WIN32
        if (vuelo.trazando) {
            if (!bien) break;
            vuelo.caminos[G.turno] = hecho;
            if (!L.calor.activo && mirar_grados() >= (int)ft_tibia() && !terminar_vuelo(&recogido)) { bien = false; break; }
            us = recogido;
        } else if (!EN_VULKAN && G.regular) {
            if (!bien || !(us = ritmo_gpu(G.turno, hecho))) { bien = false; break; }
        } else
#endif
        {
            // El siguiente envío se ajusta a lo que tardó este, sin crecer de golpe.
            uint64_t otro = hecho * L.objetivo / (us ? us : 1);
            uint64_t limite = L.por_envio * (L.objetivo == ENVIO_US ? 3 : 2);
            if (otro > limite) otro = limite;
            L.por_envio = otro < 4096 ? 4096 : otro;
        }
        L.envios++;
        if (!bien) break;
        L.ocupado_us += us;
        if (en_vuelo && ((antes_marca & 1) || antes_marca != atomic_load(&marca))) {
            L.simultaneos++;
            L.solapado_us += us;
        }
        // Avanzar una sola vez y conservar la siguiente franja, muestra y suma durante toda la pausa.
        fila += filas;
        if (fila >= alto) { fila = 0; k += muestras; }
        uint64_t previo = L.descanso_us;
        if (!enfriar((Lote){-1, filas, us}) || (en_vuelo && !seguir())) bien = false;
        if (L.medir) envios.pausa = L.descanso_us - previo;
    }
#ifdef _WIN32
    if (vuelo.trazando) {
        uint64_t resto = 0;
        if (!terminar_vuelo(&resto)) bien = false;
        vuelo.trazando = false;
        if (resto && bien && !detenido() && !enfriar((Lote){-1, 0, resto})) bien = false;
    }
#endif
    if (detenido()) {
        snprintf(motivo, sizeof motivo, "trazado interrumpido");
        bien = false;
    }
    envios.medir = false;
    etapas.trazando = false;
    uint64_t duracion = ahora() - t0;
    L.trazar_us += duracion;
    if (etapas.activa) etapas.trazar += duracion;
    if (bien && reloj.n) g_tiempos();
    return bien;
}
uint32_t ft_luz_trazar(const void *ajustes, size_t n) {
    if (trazar_en(ajustes, n, &L.suma, 0)) return 1;
#ifdef HAY_VULKAN
    if (K.d && K.perdido) return vk_descartar();
#endif
    // El cuadro pasa al procesador. Tras un fallo no se da por buena ninguna lista.
    olvidar_listas();
    return 0;
}
static bool terminar_bajada(void) {
    cerrar_linea();
#ifdef _WIN32
    if (!EN_VULKAN) dejar_de_vigilar();
#endif
    return !detenido();
}
// Un pedazo de la suma, contado en números. `ultimo` cierra el cuadro como `ft_luz_bajar`.
uint32_t ft_luz_bajar_desde(uint64_t desde, float *out, size_t n, uint32_t ultimo) {
    uint64_t t0 = ahora();
    if (!out || !n || L.contar || desde > L.suma.bytes / 4u || n > L.suma.bytes / 4u - desde) return 0;
    if (en_vuelo && !seguir()) return 0;
    bool bien;
#ifdef HAY_VULKAN
    if (K.d) {
        // El primer pedazo pedido, empiece donde empiece, trae la suma entera; los demás solo la copian.
        if (!L.suma.r || L.suma.bytes != (uint64_t)L.ancho * L.alto * 52u) return 0;
        if (!K.al_dia) {
            if (!vk_bajar()) return vk_descartar();
            K.al_dia = true;
        }
        memcpy(out, (const char *)L.suma.r + desde * 4, n * 4);
        if (ultimo) {
            if (L.medir) vk_consumo(true);
            fprintf(stderr, "Vulkan: imagen trazada con ray_query en %s.\n", K.propiedades.deviceName);
        }
        bien = true;
    } else
#endif
    bien = g_leer_desde(&L.suma, desde * 4, out, (uint64_t)n * 4);
    uint64_t duracion = ahora() - t0;
    L.bajar_us += duracion;
    if (etapas.activa) etapas.bajar += duracion;
    if (bien) L.bajada_bytes += (uint64_t)n * 4;
    if ((!bien || ultimo) && !terminar_bajada()) return 0;
    return bien && !detenido();
}
uint32_t ft_luz_bajar(float *out, size_t n) {
    uint64_t t0 = ahora();
    bool bien;
    if (!out || !n || n > L.suma.bytes / 4u) return 0;
    if (en_vuelo && !seguir()) return 0;
#ifdef HAY_VULKAN
    if (K.d) {
        if (!L.suma.r || n * sizeof(float) != L.suma.bytes ||
            L.suma.bytes != (uint64_t)L.ancho * L.alto * 52u) return 0;
        if (!vk_bajar()) return vk_descartar();
        memcpy(out, L.suma.r, L.suma.bytes);
        if (L.medir) vk_consumo(true);
        fprintf(stderr, "Vulkan: imagen trazada con ray_query en %s.\n", K.propiedades.deviceName);
        bien = true;
    } else
#endif
    if (L.contar) {
        if (n % 13 || n / 13 * 84 != L.suma.bytes) return 0;
        float *tmp = malloc(L.suma.bytes);
        if (!tmp) return 0;
        bien = g_leer(&L.suma, tmp, L.suma.bytes);
        if (bien) {
            memcpy(out, tmp, n * sizeof(float));
            for (size_t i = 0; i < n / 13 * 8; i++) L.cuentas[i % 8] += (uint64_t)tmp[n + i];
        }
        free(tmp);
    } else bien = n * 4 == L.suma.bytes && g_leer(&L.suma, out, L.suma.bytes);
    uint64_t duracion = ahora() - t0;
    L.bajar_us += duracion;
    if (etapas.activa) etapas.bajar += duracion;
    if (!terminar_bajada()) return 0;
    if (bien) L.bajada_bytes += L.suma.bytes;
    return bien;
}
// En microsegundos: 0 abrir, 1 subir, 2 trazar, 3 bajar. 4 bytes en la tarjeta, 5 envíos, 6 descanso del cuadro. 7 los grados más altos, 8 cuántas veces se subió la escena completa.
uint64_t ft_luz_medida(uint32_t cual) {
    if (cual == 93) return activo("FORMIR_VULKAN");
    if (cual == 94) return disponible();
#ifdef _WIN32
    // --revisar consulta el adaptador preferido sin crear un dispositivo ni compilar programas.
    if (cual == 92) {
        IDXGIFactory6 *f = NULL;
        IDXGIAdapter3 *a = NULL;
        if (FAILED(CreateDXGIFactory2(0, &IID_IDXGIFactory6, (void **)&f))) return 0;
        HRESULT hr = IDXGIFactory6_EnumAdapterByGpuPreference(f, 0,
            DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, &IID_IDXGIAdapter3, (void **)&a);
        IDXGIFactory6_Release(f);
        if (FAILED(hr)) return 0;
        DXGI_QUERY_VIDEO_MEMORY_INFO m = {0};
        hr = IDXGIAdapter3_QueryVideoMemoryInfo(a, 0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &m);
        IDXGIAdapter3_Release(a);
        if (FAILED(hr) || !m.Budget) return 0;
        return m.CurrentUsage < m.Budget ? m.Budget - m.CurrentUsage : 1;
    }
#endif
    if (cual >= 100 && cual <= 105 && !costo.activo) return 0;
    if (cual == 100) return reloj.medidos && !reloj.parcial;
    if (cual == 101) return (uint64_t)reloj.activo;
    if (cual == 102) return costo.limpieza_gpu;
    if (cual == 103) return costo.espera;
    if (cual == 104) return costo.trazar;
    if (cual == 105) return costo.limpiar;
    if (cual == 87) return L.revelar_us;
    if (cual == 88) return L.bajada_bytes;
    if (cual == 89) return L.contar;
#ifdef HAY_VULKAN
    if (cual == 90) return vk_cayo;
#endif
    if (cual == 91) return L.entorno || (L.imagen && !L.falta_imagen) ? serie_banco : 0;
    if (cual >= 80 && cual <= 86) return medida_vecinos(cual);
    if (cual == 52) return L.programas_us;
    if (cual == 67) return L.conservar;
    if (cual == 68) return pide_piezas();
    if (cual >= 70 && cual < 70 + LISTAS) return L.subidos[cual - 70];
    // Memoria por tipo. En Vulkan las ramas se quedan en RAM, como respaldo.
    if (cual >= 110 && cual < 110 + LISTAS) return EN_VULKAN && cual == 110 ? 0 : L.lista[cual - 110].bytes;
    if (cual == 117) return N.n * 48;
    if (cual == 118) return L.suma.bytes;
#ifdef _WIN32
    if (cual == 49) return vuelo.cierres;
    if (cual == 50) return vuelo.reciclados;
    if (cual == 51) return vuelo.en_rango;
    if (cual == 47) return copia.subidas;
    if (cual == 48) return copia.bajadas;
    if (cual == 46) return L.lista[0].bytes;
    if (cual == 45) return L.faltan_ramas;
    if (cual == 69) return activo("FORMIR_DIRECTA");
    if (cual == 44) return L.sin_arbol && R.disp;
    if (cual == 58) return activo("FORMIR_CONTINUA");
    if (cual == 42) return vuelo.pico;
    if (cual == 41) return G.maximo;
#endif
    if (cual == 43) return detenido();
    if (cual == 53) return L.apartada;
    if (cual == 54) return activo("FORMIR_SOLAPE");
    if (cual == 55) return L.ocupado_us;
    if (cual == 56) return L.simultaneos;
    if (cual == 57) return L.solapado_us;
    if (cual == 38) return reloj.medidos;
    if (cual == 39) return (uint64_t)reloj.activo;
    if (cual == 40) return (uint64_t)reloj.huecos;
    if (cual >= 30 && cual < 38) return L.cuentas[cual - 30];
    if (cual == 29) return L.sombras && !L.apartada;
    if (cual == 27) return L.pide_ser;
    if (cual == 28) return L.con_ser;
    if (cual >= 21 && cual <= 26) {
        uint64_t datos[] = {envios.entre, envios.hueco, envios.pausas, envios.puntos, envios.llamadas, L.objetivo};
        return datos[cual - 21];
    }
    if (cual == 20) return L.escena;
    if (cual == 19) return L.breve && !L.apartada;
    uint64_t bytes = L.suma.bytes + L.azul_bytes + bytes_revelado();
    for (int i = 0; i < LISTAS; i++) bytes += L.lista[i].bytes;
#ifdef HAY_VULKAN
    if (K.d) {
        uint64_t malla = K.malla.caja.bytes, mundo = K.mundo.caja.bytes;
        bytes = vk_consumo(false);
        uint64_t rayos[] = {1, K.armar_us, malla + mundo, K.armados, 0, malla, mundo, K.temporal, K.triangulos, 0};
        if (cual >= 9 && cual <= 18) return rayos[cual - 9];
    } else
#endif
    {
#ifdef _WIN32
        uint64_t mallas = R.malla.bytes + P.bytes;
        uint64_t estructura = mallas + R.mundo.bytes;
        bytes += estructura;
        uint64_t rayos[] = {R.disp != NULL, R.armar_us, estructura, R.veces, R.nota,
                            mallas, R.mundo.bytes, R.temporal, R.n, (R.uso_unidad || L.conservo) && !R.disp};
        if (cual >= 9 && cual - 9 < sizeof rayos / sizeof *rayos) return rayos[cual - 9];
        uint64_t piezas[] = {P.habilitada && R.disp, P.hechas, P.ajustes, P.altas, P.compactas, P.antes, P.subidos};
        if (cual >= 60 && cual - 60 < sizeof piezas / sizeof *piezas) return piezas[cual - 60];
#else
        if (cual == 13 && L.pide_unidad) return 6;
        if (cual == 18) return L.conservo;
#endif
    }
    uint64_t v[9] = {L.abrir_us + L.programas_us, L.subir_us, L.trazar_us, L.bajar_us, bytes, L.envios, L.descanso_us, (uint64_t)L.tope, vuelta};
    return cual < 9 ? v[cual] : 0;
}
