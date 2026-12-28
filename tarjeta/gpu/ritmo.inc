// Cada consulta se lee sólo después de la valla de su envío.
// Los tres pares caben en el mismo readback aun en tandas de más de 4096 órdenes.
static uint64_t ritmo_gpu(unsigned turno, uint64_t caminos) {
    SIZE_T inicio = turno * PASO_MARCA;
    D3D12_RANGE leer = {inicio, inicio + 16}, nada = {0, 0};
    void *base = NULL;
    if (mal(ID3D12Resource_Map(G.marcas, 0, &leer, &base), "no se pudo leer el reloj")) return 0;
    uint64_t par[2];
    memcpy(par, (uint8_t *)base + inicio, sizeof par);
    ID3D12Resource_Unmap(G.marcas, 0, &nada);
    if (par[1] <= par[0] || par[0] < G.anterior) {
        // Una marca inválida no autoriza crecer.
        G.anterior = 0;
        L.por_envio = 4096;
        return L.objetivo;
    }
    double escala = 1.0e6 / G.frecuencia;
    double duracion = (par[1] - par[0]) * escala;
    if (G.anterior) reloj.huecos += (par[0] - G.anterior) * escala;
    G.anterior = par[1];
    reloj.activo += duracion;
    reloj.medidos++;
    if (duracion >= 120000 && duracion <= 160000) vuelo.en_rango++;
    uint64_t us = (uint64_t)duracion + 1;
    if (us > G.maximo) G.maximo = us;

    // Crecer a lo sumo al doble de la referencia, incluso con resultados diferidos.
    uint64_t meta = caminos * L.objetivo / us;
    uint64_t referencia = vuelo.presupuesto[turno];
    if (referencia > L.por_envio) referencia = L.por_envio;
    if (meta > referencia * 2) meta = referencia * 2;
    L.por_envio = meta < 4096 ? 4096 : meta;
    return us;
}

static bool retirar_turno(uint64_t *us) {
    unsigned i = vuelo.primero;
    uint64_t tiempo = ritmo_gpu(i, vuelo.caminos[i]);
    *us += tiempo;
    vuelo.primero = (i + 1) % TURNOS;
    vuelo.pendientes--;
    return tiempo != 0;
}

static bool siguiente_turno(uint64_t *us) {
    if (!vuelo.cerrada) return true;
    unsigned i = (G.turno + 1) % TURNOS;
    if (vuelo.pendientes == TURNOS) {
        // Sólo la valla del más antiguo. Los otros dos siguen en la cola.
        if (!esperar(G.valla, vuelo.fin[i]) || !retirar_turno(us)) return false;
        vuelo.reciclados++;
    }
    ID3D12CommandAllocator *libre = vuelo.otras[0];
    vuelo.otras[0] = vuelo.otras[1];
    vuelo.otras[1] = G.mem;
    G.mem = libre;
    G.turno = i;
    vuelo.cerrada = false;
    return reiniciar();
}

// Una valla cubre todos los envíos anteriores. Incluso al cancelar o fallar
// Close hay que recogerlos antes de sustituir las listas, el paso o la malla.
static bool terminar_vuelo(uint64_t *us) {
    if (!vuelo.pendientes) return true;
    if (!esperar(G.valla, G.van)) return false;
    vuelo.cierres++;
    bool bien = true;
    while (vuelo.pendientes) if (!retirar_turno(us)) bien = false;
    if (vuelo.cerrada && !reiniciar()) bien = false;
    vuelo.cerrada = false;
    return bien;
}
