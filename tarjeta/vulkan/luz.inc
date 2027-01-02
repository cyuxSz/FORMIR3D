#include "vulkan.inc"
#include "vk_rayos.inc"
#include "programas.inc"

// En la integrada la copia de la lista es el propio mapa.
static void vk_soltar_lista(unsigned i) {
    if (!K.cajas[i].mapa) free(L.lista[i].r);
    L.lista[i] = (Caja){0};
}

static void vk_olvidar(void) {
    for (unsigned i = 0; i < LISTAS; i++) vk_soltar_lista(i);
    L.suma = (Caja){0};
    vk_cerrar();
}

// Cada montón se cuenta una sola vez, también en una integrada.
static uint64_t vk_consumo(bool informar) {
    uint64_t local = 0, ram = 0;
    for (unsigned h = 0; h < VK_MAX_MEMORY_HEAPS; h++) {
        if (K.local[h]) local += K.reservado[h];
        else ram += K.reservado[h];
    }
    if (informar) {
        for (unsigned i = 0; i < LISTAS; i++)
            if (L.lista[i].r && !K.cajas[i].mapa) ram += L.lista[i].bytes;
        fprintf(stderr, "Vulkan: programa=%s tandas=%u franjas=%u\n", vk_nombres[K.modo], K.tandas, K.franjas);
        fprintf(stderr, "Vulkan: reservas en bytes local=%" PRIu64 " ram=%" PRIu64
                " subida=%" PRIu64 " bajada=%" PRIu64 "\n",
                local, ram, (uint64_t)K.subida.reserva, (uint64_t)K.bajada.reserva);
    }
    return local;
}

static bool vk_luz(void) {
#ifndef FORMIR_VULKAN_CRC
    return vk_error("faltan huellas vigentes, ejecutar tarjeta/vulkan/compilar.sh y reconstruir");
#endif
    uint64_t inicio = instante();
    bool bien = vk_abrir() && vk_enlaces();
    if (etapas.activa) etapas.dispositivo += ahora() - inicio;
    return bien;
}

static bool vk_descartar(void) {
    fprintf(stderr, "Vulkan: %s. Se descarta el cuadro.\n", motivo);
    ft_luz_cerrar();
    return false;
}

// Reutilizar las listas de RAM. Solo se copian los mapas que van a desaparecer.
static bool vk_guardar(Caja *ram, bool con_suma) {
    if (con_suma && !vk_bajar()) return false;
    // Las imágenes no tienen copia en la RAM: quien traza las vuelve a subir o sigue en el procesador.
    if (L.imagen) { L.imagen = false; L.entorno = 0; vk_soltar_lista(6); vk_soltar(&K.cajas[6]); }
    for (unsigned i = 0; i < LISTAS + (unsigned)con_suma; i++) {
        Caja *c = i == LISTAS ? &L.suma : &L.lista[i];
        if (!c->bytes) continue;
        if (i < LISTAS && !K.cajas[i].mapa) {
            ram[i] = *c;
            *c = (Caja){0};
        } else {
            ram[i].r = malloc(c->bytes);
            if (!ram[i].r) return vk_error("sin RAM para el respaldo de luz");
            ram[i].bytes = c->bytes;
            memcpy(ram[i].r, c->r, c->bytes);
        }
    }
    return true;
}

static bool vk_respaldo(bool con_suma) {
    if (K.perdido) return vk_descartar();
    vk_cayo = true;
    fprintf(stderr, "Vulkan: %s. Se intenta " RESPALDO ".\n", motivo);
#ifdef _WIN32
    size_t triangulos = K.triangulos;
#endif
    Caja ram[LISTAS+1] = {0};
    bool bien = vk_guardar(ram, con_suma);
#ifdef NORMALES_SUELTAS
    if (bien && !L.hay_agua && ram[2].r && N.lugar) {
        uint32_t *t = calloc(N.n, 48);
        for (uint32_t g = 0; t && g < N.grupos; g++) n_abrir((uint32_t *)ram[2].r + N.lugar[g], n_del_grupo(g), t + (size_t)g * N_GRUPO * 12);
        free(ram[2].r);
        ram[2] = (Caja){t, t ? N.n * 48 : 0};
        bien = t != NULL;
    }
#endif
    if (bien) {
        vk_olvidar();
        bien = abrir_normal();
        // Lo que sigue ya no se mide: lo sumado hasta aquí no es todo.
        if (reloj.medidos && !reloj.pedir) reloj.parcial = true;
    }
#ifdef _WIN32
    if (bien && triangulos) bien = dxr_recibir(0, ram[1].r, triangulos, true);
#endif
    for (unsigned i = 0; i <= LISTAS; i++) {
        Caja *c = i == LISTAS ? &L.suma : &L.lista[i];
        if (bien && ram[i].bytes)
            bien = g_caja(c, ram[i].bytes) && g_poner(c, 0, ram[i].r, ram[i].bytes);
        free(ram[i].r);
    }
    if (!bien) return vk_descartar();
#ifdef _WIN32
    vigilar();
#endif
    L.conservo = con_suma && L.envios;
    L.por_envio = 1u << 16;
    return true;
}

static bool vk_suma(size_t bytes) {
    VkCaja *s = &K.cajas[LISTAS];
    K.al_dia = false;
    if (bytes == s->bytes) return vk_borrar(s);
    L.suma = (Caja){0};
    vk_soltar(s);
    vk_soltar(&K.bajada);
    if (bytes > K.propiedades.limits.maxStorageBufferRange)
        return vk_error("suma mayor que maxStorageBufferRange");
    VkBufferUsageFlags uso = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                             VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if (!vk_caja(s, bytes, uso, VK_DATOS)) return false;
    // Asegurar la lectura antes de empezar a sumar.
    if (!s->mapa && !vk_caja(&K.bajada, bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_BAJADA)) {
        vk_soltar(s);
        return false;
    }
    L.suma = (Caja){s->mapa ? s->mapa : K.bajada.mapa, bytes};
    return vk_borrar(s);
}

static bool vk_reservar(unsigned i, size_t bytes) {
    vk_soltar_lista(i);
    vk_soltar(&K.cajas[i]);
    if (i == 1) { K.triangulos = 0; K.cambio = true; }
    VkCaja *v = &K.cajas[i];
    VkBufferUsageFlags uso = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if (i && bytes > K.propiedades.limits.maxStorageBufferRange)
        return vk_error("lista mayor que maxStorageBufferRange");
    if (i && !vk_caja(v, bytes, uso, VK_DATOS)) return false;
    void *p = v->mapa ? v->mapa : calloc(1, bytes);
    if (!p) return vk_error("sin RAM para la lista de luz");
    L.lista[i] = (Caja){p, bytes};
    // También las listas vacías llevan un elemento de ceros.
    return !i || vk_borrar(v);
}

// El banco de imágenes, sin copia en la RAM.
static bool vk_banco(size_t bytes) {
    vk_soltar_lista(6);
    vk_soltar(&K.cajas[6]);
    if (bytes > K.propiedades.limits.maxStorageBufferRange) return vk_error("imágenes mayores que maxStorageBufferRange");
    if (!vk_caja(&K.cajas[6], bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_DATOS)) return false;
    L.lista[6] = (Caja){K.cajas[6].mapa, bytes};
    return true;
}
static bool vk_poner(unsigned i, size_t lugar, const void *datos, size_t bytes) {
    void *p = vk_destino(&K.cajas[i], lugar, bytes);
    if (!p) return false;
    memcpy(p, datos, bytes);
    return vk_subir(&K.cajas[i], lugar, bytes);
}

static bool vk_escribir(unsigned i, size_t desde, const void *datos, size_t n, bool completa) {
    Caja *c = &L.lista[i];
    if (!n && !completa) return true;
    size_t bytes = n * MIDE[i];
    uint8_t *destino = (uint8_t *)c->r + desde * MIDE[i];
    if (i == 1) {
        if (completa && K.triangulos != n) { K.triangulos = n; K.cambio = true; }
        // Los cambios de material e id no alteran la geometría.
        for (size_t j = 0; !K.cambio && j < n; j++) {
            size_t p = j * 48;
            for (unsigned k = 0; k < 3; k++, p += 16)
                if (memcmp(destino+p, (const uint8_t *)datos+p, 12)) K.cambio = true;
        }
    }
    if (bytes && (!L.conservar || memcmp(destino, datos, bytes))) {
        if (i && !K.cajas[i].mapa) {
            size_t lugar = desde * MIDE[i];
            void *p = vk_destino(&K.cajas[i], lugar, bytes);
            if (!p) return false;
            memcpy(p, datos, bytes);
            if (!vk_subir(&K.cajas[i], lugar, bytes)) return false;
        }
        memcpy(destino, datos, bytes);
        L.subidos[i] += bytes;
    }
    return true;
}

static bool vk_programa_listo(unsigned modo) {
    if (K.programas[modo]) return true;
    uint64_t inicio = ahora();
    bool bien = vk_programa(modo);
    contar_programa(inicio);
    return bien;
}

static bool vk_paso_luz(unsigned modo, uint32_t opciones) {
    if (L.pide_humo) return vk_error("el humo requiere " RESPALDO);
    if (!modo && L.pide_dibujo) return vk_error("el programa de dibujo requiere " RESPALDO);
    // El programa amplio no lleva parejas: ahí `trazar_en` las quita después.
    if ((opciones & (192u << 8)) && !L.pide_amplio) return vk_error("el muestreo por parejas requiere " RESPALDO);
    if (!vk_programa_listo(modo)) return false;
    if (!vk_preparar()) return false;
    K.modo = modo;
    K.tandas++;
    K.reloj.sigue = false;
    return true;
}
