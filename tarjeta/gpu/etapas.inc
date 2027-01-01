// Solo el productor toca estas cuentas. Abarcan la ejecución completa, incluso
// si se vuelve a abrir la tarjeta. Las reservas y esperas están dentro de otras etapas.
#include <inttypes.h>
static struct {
    bool activa, trazando;
    uint64_t inicio, primer_envio, primer_trazado;
    uint64_t dispositivo, programas, reservas, sensor, subir, espera, pausa, trazar, bajar, cerrar;
    uint64_t creados, aciertos, rechazos, guardados;
} etapas;

// Medidas por cuadro, independientes del registro de etapas de toda la serie.
static struct {
    bool activo;
    uint64_t espera, trazar, limpiar, limpieza_gpu;
} costo;
static inline uint64_t inicio_espera(void) { return etapas.activa || costo.activo ? ahora() : 0; }
static inline void fin_espera(uint64_t inicio) {
    if (!etapas.activa && !costo.activo) return;
    uint64_t us = ahora() - inicio;
    if (etapas.activa) etapas.espera += us;
    if (costo.activo) costo.espera += us;
}
static inline uint64_t instante(void) { return etapas.activa ? ahora() : 0; }
static inline void registrar_envio(void) {
    if (!etapas.activa) return;
    if (!etapas.primer_envio) etapas.primer_envio = ahora() - etapas.inicio;
    if (etapas.trazando && !etapas.primer_trazado) etapas.primer_trazado = ahora() - etapas.inicio;
}
void ft_etapas(uint32_t empezar) {
    if (empezar) {
        memset(&etapas, 0, sizeof etapas);
        etapas.inicio = ahora();
        etapas.activa = true;
    } else if (etapas.activa) {
        etapas.activa = false;
        fprintf(stderr, "etapas us dispositivo=%" PRIu64 " programas=%" PRIu64 " reservas_gpu=%" PRIu64
                " sensor=%" PRIu64 " subir=%" PRIu64 " espera_gpu=%" PRIu64 " pausa=%" PRIu64
                " trazar=%" PRIu64 " bajar=%" PRIu64 " cerrar=%" PRIu64 "\n"
                "etapas us hasta_primer_envio=%" PRIu64 " hasta_primer_trazado=%" PRIu64 "\n"
                "etapas intentos_programa=%" PRIu64 " cache_aciertos=%" PRIu64 " cache_rechazos=%" PRIu64
                " cache_guardados=%" PRIu64 "\n",
                etapas.dispositivo, etapas.programas, etapas.reservas, etapas.sensor, etapas.subir,
                etapas.espera, etapas.pausa, etapas.trazar, etapas.bajar, etapas.cerrar,
                etapas.primer_envio, etapas.primer_trazado, etapas.creados, etapas.aciertos,
                etapas.rechazos, etapas.guardados);
    }
}
