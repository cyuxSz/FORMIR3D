// El callback puede haber llegado ya o llegar dentro de ProcessEvents.
// Solo cede tiempo mientras quede trabajo pendiente. Mantiene el límite de un segundo.
static void esperar_apertura(Tarjeta *t, bool dispositivo) {
    uint64_t inicio = ahora();
    long pausa = 62500;
    while (!fallo && (dispositivo ? !t->disp : !t->adaptador)) {
        wgpuInstanceProcessEvents(t->instancia);
        if (fallo || (dispositivo ? !!t->disp : !!t->adaptador) || ahora() - inicio >= 1000000) break;
        uint64_t antes = instante();
        nanosleep(&(struct timespec){0, pausa}, NULL);
        if (etapas.activa) etapas.espera += ahora() - antes;
        if (pausa < 1000000) pausa *= 2;
    }
}
