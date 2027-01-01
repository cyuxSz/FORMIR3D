// La comparación es exacta incluso si cambió el dueño entre dos cuadros.
// Una copia inválida jamás permite omitir una escritura.
typedef struct { uint8_t *datos; uint64_t capacidad; bool valida; } Espejo;
static Espejo espejo[LISTAS];

static void olvidar_listas(void) {
    for (int i = 0; i < LISTAS; i++) free(espejo[i].datos);
    memset(espejo, 0, sizeof espejo);
}

static bool subir_lista(unsigned cual, uint64_t lugar, const void *datos, uint64_t bytes, bool completa) {
    if (!bytes) return true;
    Caja *c = &L.lista[cual];
    Espejo *e = &espejo[cual];
    if (!L.conservar || !e->valida) {
        if (!g_poner(c, lugar, datos, bytes)) return false;
        L.subidos[cual] += bytes;
        if (L.conservar && completa) {
            if (e->capacidad < c->bytes) {
                uint8_t *p = realloc(e->datos, c->bytes);
                if (!p) return true;
                e->datos = p;
                e->capacidad = c->bytes;
            }
            memcpy(e->datos, datos, bytes);
            e->valida = bytes == c->bytes;
        }
        return true;
    }
    const uint8_t *nuevo = datos;
    uint8_t *viejo = e->datos + lugar;
    if (!memcmp(viejo, nuevo, bytes)) return true;
    uint64_t paso = MIDE[cual], escritos = 0;
#ifdef _WIN32
    // Una sola valla incluso si las zonas sucias están intercaladas.
    void *mapa = NULL;
    D3D12_RANGE nada = {0, 0};
    if (!g_subida(bytes) || FAILED(ID3D12Resource_Map(G.sube, 0, &nada, &mapa))) return false;
#endif
    for (uint64_t i = 0; i < bytes;) {
        if (!memcmp(viejo+i, nuevo+i, paso)) { i += paso; continue; }
        uint64_t a = i;
        do { i += paso; } while (i < bytes && memcmp(viejo+i, nuevo+i, paso));
#ifdef _WIN32
        memcpy((uint8_t *)mapa + escritos, nuevo+a, i-a);
        ID3D12GraphicsCommandList_CopyBufferRegion(G.lista, (ID3D12Resource *)c->r, lugar+a, G.sube, escritos, i-a);
#else
        if (!g_poner(c, lugar+a, nuevo+a, i-a)) { e->valida = false; return false; }
#endif
        memcpy(viejo+a, nuevo+a, i-a);
        escritos += i-a;
    }
#ifdef _WIN32
    D3D12_RANGE rango = {0, (SIZE_T)escritos};
    ID3D12Resource_Unmap(G.sube, 0, &rango);
    if (!g_envia()) { e->valida = false; return false; }
#endif
    L.subidos[cual] += escritos;
    return true;
}
