// Punto de entrada exclusivo de la variante por piezas. La lista vieja
// nunca puede recorrer buffers en formato local (ni tras agotar memoria).
uint32_t ft_luz_grupos(void) {
#ifdef CON_GRUPOS
    const char *modo = getenv("FORMIR_GRUPOS");
    return modo && !strcmp(modo, "1");
#else
    return 0;
#endif
}
uint32_t ft_luz_locales(const void *rangos, size_t n, const void *puntos, size_t np,
                        const void *normales, size_t nn, const void *tintas, size_t nt, uint64_t piezas) {
#ifdef CON_GRUPOS
    if (!R.disp || !n || !np || np % 3 || !nn || nn % 3 || !nt || !piezas ||
        piezas > (1ull << 24) || np > UINT32_MAX || nn > UINT32_MAX / 3 || nt > UINT32_MAX - nn * 3) return 0;
    vuelta++;
    L.local = true;
    dejar_grupos();
    g_soltar(&R.malla);
    g_soltar(&R.mundo);
    free(R.vertices);
    R.vertices = NULL;
    R.pendiente = false;
    R.n = 0;
    for (int j = 0; j <= 4; j++) if (j != 3) g_soltar(&L.lista[j]);
    if (!g_paso(&D.paso, "exponer_grupos", CODIGO(exponer_grupos))) return 0;
    D.tintas = nt;
    D.palabras = nt + nn * 3;
    uint64_t inicio = ahora();
    if (!g_caja(&L.lista[1], np * 12) || !g_caja(&L.lista[2], D.palabras * 4) ||
        !g_caja(&L.lista[4], piezas * sizeof(MarcoLocal)) || !R.disp ||
        !g_poner(&L.lista[1], 0, puntos, np * 12) ||
        !g_poner(&L.lista[2], 0, tintas, nt * 4) ||
        !g_poner(&L.lista[2], nt * 4, normales, nn * 12) || !R.disp) return 0;
    L.subir_us += ahora() - inicio;
    inicio = ahora();
    D.activa = preparar_locales(rangos, n, piezas, direccion(L.lista[1]), np / 3);
    R.armar_us += ahora() - inicio;
    return D.activa;
#else
    (void)rangos; (void)n; (void)puntos; (void)np; (void)normales; (void)nn; (void)tintas; (void)nt; (void)piezas;
    return 0;
#endif
}
uint32_t ft_luz_instancias(const void *marcos, size_t n) {
#ifdef _WIN32
    uint64_t inicio = ahora();
    if (!D.activa || !preparar_instancias(marcos, n) ||
        !g_poner(&L.lista[4], 0, marcos, n * sizeof(MarcoLocal)) || !D.activa) return 0;
    D.subidos += n;
    L.subir_us += ahora() - inicio;
    return 1;
#else
    (void)marcos; (void)n;
    return 0;
#endif
}

// Se reserva un rango propio para cada pieza flexible. El número y el
// orden de sus esquinas no cambian durante una actualización.
uint32_t ft_luz_deformar(uint32_t indice, uint32_t normal, const void *puntos, size_t np,
                         const void *normales, size_t nn) {
#ifdef _WIN32
    if (!D.activa || indice >= D.n) return 0;
    MallaLocal a = D.mallas[indice];
    if (!a.rango.flexible || np != 3ull * a.rango.caras || np != nn ||
        normal < D.tintas || normal + 3ull * nn > D.palabras) return 0;
    uint64_t inicio = ahora();
    if (!g_poner(&L.lista[1], a.rango.base * 36ull, puntos, np * 12) ||
        !g_poner(&L.lista[2], normal * 4ull, normales, nn * 12) || !D.activa) return 0;
    L.subir_us += ahora() - inicio;
    inicio = ahora();
    D3D12_RAYTRACING_GEOMETRY_DESC g;
    EntradaAS e = entrada_local(a.rango, direccion(L.lista[1]), &g);
    armar_local(e, direccion(R.malla) + a.lugar, true);
    if (!g_envia()) return 0;
    D.pendiente = true;
    R.armar_us += ahora() - inicio;
    return 1;
#else
    (void)indice; (void)normal; (void)puntos; (void)np; (void)normales; (void)nn;
    return 0;
#endif
}
