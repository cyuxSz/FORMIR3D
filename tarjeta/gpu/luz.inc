// La luz completa: un solo dispositivo para todo el proceso, listas que se vuelven a llenar y un buffer donde se suman las muestras.
#define LISTAS 7
// Lo que mide un elemento de cada lista: ramas, triángulos, normales, pintadas, marcos, lámparas y claros.
static const uint64_t MIDE[LISTAS] = {64, 48, 48, 112, 80, 64, 32};
#define AJUSTES 192u
// Lo que dura un envío, para no congelar la tarjeta.
#define ENVIO_US 80000u
// Grados: desde `TIBIA` descansa entre envíos, cada vez más; en `CALIENTE` espera a bajar a `FRESCA`.
#define TIBIA 70
#define FRESCA 75
#define CALIENTE 79
#define MIRA_US 250000u
// Cuántas veces se subió la escena completa: dice si lo que hay en la tarjeta sigue siendo de quien pregunta.
static uint64_t vuelta;
static void dormir_us(uint64_t us) {
#ifdef _WIN32
    Sleep((DWORD)(us / 1000));
#else
    struct timespec t = {(time_t)(us / 1000000), (long)(us % 1000000) * 1000}; nanosleep(&t, NULL);
#endif
}

// Los grados de la tarjeta, o 0 si no se pueden leer. Solo mira: no cambia nada del equipo.
static int grados(void) {
#ifdef _WIN32
    static int (*lee)(void *, int, unsigned *); static void *cual; static bool busque;
    if (!busque) {
        busque = true;
        HMODULE m = LoadLibraryExA("nvml.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        int (*inicia)(void) = m ? (int (*)(void))(void *)GetProcAddress(m, "nvmlInit_v2") : NULL;
        int (*toma)(unsigned, void **) = m ? (int (*)(unsigned, void **))(void *)GetProcAddress(m, "nvmlDeviceGetHandleByIndex_v2") : NULL;
        if (inicia && toma && !inicia() && !toma(0, &cual)) lee = (int (*)(void *, int, unsigned *))(void *)GetProcAddress(m, "nvmlDeviceGetTemperature");
    }
    unsigned g = 0;
    return lee && !lee(cual, 0, &g) ? (int)g : 0;
#else
    return 0;
#endif
}

static struct {
    bool abierta; Paso paso; Caja lista[LISTAS], suma; uint64_t por_envio;
    bool pide_unidad, breve, especializar;
    bool directa, faltan_ramas;
    uint32_t muestra, fila;
    unsigned material, escena, objetivo;
    bool medir, pide_ser, sombras, contar;
    uint64_t cuentas[8];
    uint64_t con_ser;
    Paso especiales[3][2];
    uint64_t abrir_us, subir_us, trazar_us, bajar_us, envios, descanso_us, mira; int ahora_va, tope;
} L;

#ifdef _WIN32
#include "ritmo.inc"
#endif

void ft_luz_cerrar(void) {
#ifdef _WIN32
#ifdef HAY_SER
    ser_soltar();
#endif
    dxr_soltar();
    memset(&R, 0, sizeof R);
#endif
    for (int i = 0; i < LISTAS; i++) g_soltar(&L.lista[i]);
    g_soltar(&L.suma);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++) g_soltar_paso(&L.especiales[i][j]);
    g_soltar_paso(&L.paso);
    g_cerrar();
    memset(&reloj, 0, sizeof reloj);
    memset(&L, 0, sizeof L);
}
static bool activo(const char *nombre) {
    const char *valor = getenv(nombre);
    return valor && !strcmp(valor, "1");
}
static Codigo codigo_luz(unsigned escena, bool unidad) {
    unsigned i = L.contar ? 8 + L.breve : (L.breve ? 4 : 0) + escena;
#ifdef _WIN32
#if __has_include("variantes.inc")
    return variantes[i][unidad];
#else
    (void)i;
    return unidad ? CODIGO(exponer_tarjeta) : CODIGO(exponer);
#endif
#else
    (void)unidad;
    return CODIGO(exponer, RAYOS, MATERIA, caminos[i]);
#endif
}
uint32_t ft_luz_abrir(void) {
    L.abrir_us = 0;
    if (L.abierta) return 1;
    uint64_t t0 = ahora();
    const char *envio = getenv("FORMIR_ENVIO");
    L.objetivo = envio && !strcmp(envio, "400") ? 400000u :
                 envio && !strcmp(envio, "100") ? 100000u : ENVIO_US;
    reloj.pedir = activo("FORMIR_RELOJ");
    L.medir = reloj.pedir || activo("FORMIR_MEDIR");
    L.sombras = activo("FORMIR_SOMBRAS");
    L.breve = L.sombras || activo("FORMIR_BREVE");
    L.contar = activo("FORMIR_CONTAR");
    L.especializar = !L.contar && activo("FORMIR_ESCENA");
#if defined(_WIN32) && !__has_include("variantes.inc")
    L.contar = L.sombras = L.breve = L.especializar = false;
#endif
    L.pide_ser = activo("FORMIR_SER");
#ifdef _WIN32
    const char *recorrido = getenv("FORMIR_RAYOS");
    pedir_ser = L.pide_ser && !L.contar && (!recorrido || strcmp(recorrido, "mano"));
#endif
    Codigo mano = codigo_luz(0, false);
    if (!g_abrir() || !g_paso(&L.paso, "exponer", mano)) { ft_luz_cerrar(); return 0; }
    const char *modo = getenv("FORMIR_RAYOS");
    L.pide_unidad = modo && !strcmp(modo, "tarjeta");
    bool a_mano = modo && !strcmp(modo, "mano"); (void)a_mano;
#ifdef _WIN32
    if (!a_mano && !dxr_abrir(codigo_luz(0, true))) { ft_luz_cerrar(); return 0; }
#endif
#ifdef _WIN32
    L.directa = activo("FORMIR_DIRECTA");
    if (activo("FORMIR_COPIA")) abrir_copia();
    bool ritmo = activo("FORMIR_RITMO"), continua = activo("FORMIR_CONTINUA");
    if (continua) abrir_vuelo();
    G.regular = ritmo || vuelo.base != NULL;
    InterlockedExchange(&parar, 0);
#endif
    g_reloj();
#ifdef _WIN32
    if (!G.regular) soltar_vuelo();
    if (G.regular && ritmo) L.objetivo = 140000u;
#endif
    L.abierta = true; L.por_envio = 1u << 16; L.abrir_us = ahora() - t0;
    return 1;
}
// Empieza un cuadro: borra lo que se midió y lo que se sumó.
uint32_t ft_luz_empezar(uint32_t ancho, uint32_t alto) {
    uint64_t bytes = (uint64_t)ancho * alto * 52; // 13 números por punto: `CAMPOS` en trazador.blood
    if (L.contar) bytes += (uint64_t)ancho * alto * 8 * sizeof(float);
    memset(L.cuentas, 0, sizeof L.cuentas);
    reloj.activo = reloj.huecos = 0;
    reloj.medidos = 0;
    L.con_ser = 0;
    L.faltan_ramas = false;
    L.muestra = L.fila = 0;
    memset(&envios, 0, sizeof envios);
    L.subir_us = L.trazar_us = L.bajar_us = L.envios = L.descanso_us = 0; L.tope = 0;
#ifdef _WIN32
    G.maximo = 0;
    if ((vuelo.base || copia.cola || G.regular) && !vuelo.vigilando)
        vuelo.vigilando = SetConsoleCtrlHandler(interrumpir, TRUE);
    copia.subidas = copia.bajadas = 0;
    vuelo.pico = 0;
    vuelo.cierres = vuelo.reciclados = vuelo.en_rango = 0;
    R.armar_us = 0;
    R.uso_unidad = false;
#endif
    if (bytes != L.suma.bytes) { g_soltar(&L.suma); if (!g_caja(&L.suma, bytes)) return 0; }
    return g_borrar(&L.suma);
}
static uint32_t llenar(uint32_t cual, const void *datos, size_t n) {
#ifdef _WIN32
    if (detenido()) return 0;
#endif
    uint64_t t0 = ahora(), bytes = n * MIDE[cual], pide = bytes ? bytes : MIDE[cual];
    if (pide > L.lista[cual].bytes) { g_soltar(&L.lista[cual]); if (!g_caja(&L.lista[cual], pide)) return 0; }
    bool bien = !bytes || g_poner(&L.lista[cual], 0, datos, bytes);
    L.subir_us += ahora() - t0;
    return bien;
}
// Cambia un pedazo de una lista que ya está arriba.
static uint32_t cambiar(uint32_t cual, uint64_t desde, const void *datos, size_t n) {
#ifdef _WIN32
    if (detenido()) return 0;
#endif
    uint64_t t0 = ahora(), bytes = n * MIDE[cual], lugar = desde * MIDE[cual];
    if (lugar + bytes > L.lista[cual].bytes) return 0;
    bool bien = !bytes || g_poner(&L.lista[cual], lugar, datos, bytes);
    L.subir_us += ahora() - t0;
    return bien;
}
uint32_t ft_luz_cambia_ramas(uint64_t desde, const void *d, size_t n) { return cambiar(0, desde, d, n); }
uint32_t ft_luz_cambia_triangulos(uint64_t desde, const void *d, size_t n) {
    if (!cambiar(1, desde, d, n)) return 0;
#ifdef _WIN32
    return dxr_recibir(desde, d, n, false);
#else
    return 1;
#endif
}
uint32_t ft_luz_cambia_normales(uint64_t desde, const void *d, size_t n) { return cambiar(2, desde, d, n); }
uint32_t ft_luz_ramas(const void *d, size_t n) {
    vuelta++;
#ifdef _WIN32
    if (L.directa && R.disp && !n) { g_soltar(&L.lista[0]); return 1; }
#endif
    return llenar(0, d, n);
}
uint32_t ft_luz_triangulos(const void *d, size_t n) {
    if (!llenar(1, d, n)) return 0;
#ifdef _WIN32
    return dxr_recibir(0, d, n, true);
#else
    return 1;
#endif
}
uint32_t ft_luz_normales(const void *d, size_t n) { return llenar(2, d, n); }
// Hecha dentro de Pintada, en bytes. Leer sin exigir alineación al llamador.
uint32_t ft_luz_pintadas(const void *d, size_t n) {
    if (!llenar(3, d, n)) return 0;
    if (L.especializar) {
        L.material = 3;
        for (size_t i = 0; i < n; i++) {
            const uint8_t *m = (const uint8_t *)d + i * MIDE[3];
            uint32_t clase; float relieve;
            memcpy(&clase, m + 12, 4);
            if (!clase) continue;
            memcpy(&relieve, m + 60, 4);
            if (relieve > 0) { L.material = 1; break; }
            L.material = 2;
        }
    }
    return 1;
}

// Los pasos especializados se crean una vez y sólo si hacen falta.
static Paso *especializar(Paso *base, Caja **cajas, const uint32_t *a, bool unidad) {
    float densidad;
    memcpy(&densidad, a + 30, 4);
    L.escena = densidad > 0 ? 0 : L.material;
    if (!L.escena) return base;
    Paso *p = &L.especiales[L.escena - 1][unidad];
    if (!p->paso && !g_paso(p, "exponer", codigo_luz(L.escena, unidad))) {
        g_soltar_paso(p);
        L.escena = 0;
        return base;
    }
    // El diseño automático de wgpu omite las listas sin lectores.
    if (L.escena == 3) cajas[4] = NULL;
    return p;
}
uint32_t ft_luz_marcos(const void *d, size_t n) { return llenar(4, d, n); }
uint32_t ft_luz_lamparas(const void *d, size_t n) { return llenar(5, d, n); }
uint32_t ft_luz_claros(const void *d, size_t n) { return llenar(6, d, n); }

static void mirar_grados(void) {
    uint64_t t = ahora();
    if (L.mira && t - L.mira < MIRA_US) return;
    L.mira = t; L.ahora_va = grados();
    if (L.ahora_va > L.tope) L.tope = L.ahora_va;
}
// Descansa según lo caliente que esté la tarjeta. El trabajo es el mismo: solo se reparte en más tiempo.
static void enfriar(uint64_t us) {
    uint64_t t0 = ahora();
    mirar_grados();
    if (L.ahora_va >= CALIENTE) {
        while (L.ahora_va > FRESCA && ahora() - t0 < 30000000u) {
#ifdef _WIN32
            if (detenido()) break;
#endif
            dormir_us(100000); mirar_grados();
        }
    } else if (L.ahora_va > TIBIA) dormir_us(us * (uint64_t)(L.ahora_va - TIBIA) / 10);
    L.descanso_us += ahora() - t0;
}

// Suma las muestras que piden los ajustes. Las reparte en envíos cortos: varias muestras de toda la imagen, o una por franjas.
uint32_t ft_luz_trazar(const void *ajustes, size_t n) {
    if (n != 1 || !L.abierta || !L.suma.bytes) return 0;
    uint32_t a[AJUSTES / 4];
    memcpy(a, ajustes, sizeof a);
    if (L.breve) {
        const float umbral = L.sombras ? 1.0f / 1024.0f : 0.0f;
        memcpy(a + 31, &umbral, 4);
    }
    const uint32_t ancho = a[16], alto = a[17], van = a[18], cuantas = a[19];
    Caja *cajas[8];
    for (int i = 0; i < LISTAS; i++) cajas[i] = &L.lista[i];
    cajas[LISTAS] = &L.suma;
    Paso *paso = &L.paso;
    bool unidad = false;
#ifdef _WIN32
    if (R.disp && ((!vuelo.base && !g_subida(256)) || !g_bajada(L.suma.bytes) || !dxr_preparar())) return 0;
    if (R.mundo.r) { unidad = true; paso = &R.paso; cajas[0] = &R.mundo; }
    else if (L.directa && !L.lista[0].r) { L.faltan_ramas = true; return 0; }
#endif
    if (L.especializar) {
        uint64_t inicio = ahora();
        paso = especializar(paso, cajas, a, unidad);
        L.abrir_us += ahora() - inicio;
    }
#ifdef HAY_SER
    Orden *orden = NULL;
    if (unidad && !L.contar && L.pide_ser && (uint64_t)ancho * alto <= (1ull << 30)) {
        uint64_t inicio = ahora();
        orden = ser_preparar((L.breve ? 4 : 0) + L.escena);
        L.abrir_us += ahora() - inicio;
    }
#endif
    uint64_t t0 = ahora(), imagen = (uint64_t)ancho * alto;
    uint32_t k = L.muestra, fila = L.fila;
    L.muestra = L.fila = 0;
    L.faltan_ramas = false;
    bool bien = true;
    reloj.n = 0;
#ifdef _WIN32
    G.anterior = 0;
    vuelo.trazando = vuelo.base != NULL;
#endif
    envios.medir = L.medir;
    envios.fin = 0;
    while (k < cuantas && bien) {
#ifdef _WIN32
        uint64_t recogido = 0;
        if (detenido() || (vuelo.trazando && (!siguiente_turno(&recogido) || detenido()))) { bien = false; break; }
#endif
        uint32_t filas = alto, muestras = 1;
        uint64_t presupuesto = L.por_envio;
#ifdef _WIN32
        if (G.regular) {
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
        bien = g_correr(paso, cajas, a, 0, (ancho + 7) / 8, (filas + 7) / 8);
#ifdef _WIN32
        if (!bien && unidad && G.cierre == E_OUTOFMEMORY && terminar_vuelo(&recogido) && dxr_reintentar()) {
            reloj.n = marcas_previas;
#ifdef HAY_SER
            orden = NULL;
#endif
            if (L.directa && !L.lista[0].r) {
                L.faltan_ramas = true;
                L.muestra = k;
                L.fila = fila;
                break;
            }
            unidad = false;
            L.escena = 0;
            cajas[4] = &L.lista[4];
            paso = &L.paso;
            cajas[0] = &L.lista[0];
            bien = g_correr(paso, cajas, a, 0, (ancho + 7) / 8, (filas + 7) / 8);
        }
        if (bien && unidad) R.uso_unidad = true;
#endif
        uint64_t fin = ahora(), us = fin - t1, hecho = (uint64_t)ancho * filas * muestras;
        if (bien && L.medir) {
            envios.fin = fin;
            envios.puntos += (uint64_t)ancho * filas;
            envios.llamadas += hecho;
        }
#ifdef _WIN32
        if (vuelo.trazando) {
            if (!bien) break;
            vuelo.caminos[G.turno] = hecho;
            mirar_grados();
            if (L.ahora_va > TIBIA && !terminar_vuelo(&recogido)) { bien = false; break; }
            us = recogido;
        } else if (G.regular) {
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
        uint64_t previo = L.descanso_us;
        enfriar(us);
        if (L.medir) envios.pausa = L.descanso_us - previo;
        fila += filas;
        if (fila >= alto) { fila = 0; k += muestras; }
    }
#ifdef _WIN32
    if (vuelo.trazando) {
        uint64_t resto = 0;
        if (!terminar_vuelo(&resto)) bien = false;
        vuelo.trazando = false;
        if (resto && bien && !detenido()) enfriar(resto);
    }
    if (detenido()) {
        snprintf(motivo, sizeof motivo, "trazado interrumpido");
        bien = false;
    }
#endif
    envios.medir = false;
    L.trazar_us += ahora() - t0;
    if (bien && reloj.n) g_tiempos();
    return bien;
}
uint32_t ft_luz_bajar(float *out, size_t n) {
    uint64_t t0 = ahora();
    bool bien;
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
    L.bajar_us += ahora() - t0;
#ifdef _WIN32
    dejar_de_vigilar();
    if (detenido()) return 0;
#endif
    return bien;
}
// En microsegundos: 0 abrir, 1 subir, 2 trazar, 3 bajar. 4 bytes en la tarjeta, 5 envíos, 6 descanso (va dentro de trazar). 7 los grados más altos, 8 cuántas veces se subió la escena completa.
uint64_t ft_luz_medida(uint32_t cual) {
#ifdef _WIN32
    if (cual == 49) return vuelo.cierres;
    if (cual == 50) return vuelo.reciclados;
    if (cual == 51) return vuelo.en_rango;
    if (cual == 47) return copia.subidas;
    if (cual == 48) return copia.bajadas;
    if (cual == 46) return L.lista[0].bytes;
    if (cual == 45) return L.faltan_ramas;
    if (cual == 44) return L.directa && R.disp;
    if (cual == 43) return detenido();
    if (cual == 42) return vuelo.pico;
    if (cual == 41) return G.maximo;
#endif
    if (cual == 38) return reloj.medidos;
    if (cual == 39) return (uint64_t)reloj.activo;
    if (cual == 40) return (uint64_t)reloj.huecos;
    if (cual >= 30 && cual < 38) return L.cuentas[cual - 30];
    if (cual == 29) return L.sombras;
    if (cual == 27) return L.pide_ser;
    if (cual == 28) return L.con_ser;
    if (cual >= 21 && cual <= 26) {
        uint64_t datos[] = {envios.entre, envios.hueco, envios.pausas, envios.puntos, envios.llamadas, L.objetivo};
        return datos[cual - 21];
    }
    if (cual == 20) return L.escena;
    if (cual == 19) return L.breve;
    uint64_t bytes = L.suma.bytes;
    for (int i = 0; i < LISTAS; i++) bytes += L.lista[i].bytes;
#ifdef _WIN32
    uint64_t estructura = R.malla.bytes + R.mundo.bytes;
    bytes += estructura;
    uint64_t rayos[] = {R.disp != NULL, R.armar_us, estructura, R.veces, R.nota,
                        R.malla.bytes, R.mundo.bytes, R.temporal, R.n, R.uso_unidad && !R.disp};
    if (cual >= 9 && cual - 9 < sizeof rayos / sizeof *rayos) return rayos[cual - 9];
#else
    if (cual == 13 && L.pide_unidad) return 6;
#endif
    uint64_t v[9] = {L.abrir_us, L.subir_us, L.trazar_us, L.bajar_us, bytes, L.envios, L.descanso_us, (uint64_t)L.tope, vuelta};
    return cual < 9 ? v[cual] : 0;
}
