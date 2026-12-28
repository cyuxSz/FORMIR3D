// Al exponer, la instancia ocupa el lugar de las ramas. La prueba necesita ambas.
#ifdef COMPARAR
RaytracingAccelerationStructure mundo : register(t3);
#else
RaytracingAccelerationStructure mundo : register(t0);
#endif

RayDesc segmento(Rayo r) {
    RayDesc s;
    s.Origin = r.o;
    s.Direction = r.d;
    s.TMin = r.near;
    s.TMax = r.far;
    return s;
}

// El frente se decide con las aristas originales, antes de redondear los vértices.
bool frente(Rayo r, uint k) {
    Triangulo g = triangulos[k];
    return dot(g.u, cross(r.d, g.v)) > 0.0f;
}

Golpe elegir_tarjeta(Rayo r) {
    Golpe nada = hace_Golpe(NADA, LEJOS, 0u);
    if (r.far <= r.near) return nada;
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(mundo, RAY_FLAG_NONE, 255, segmento(r));
    while (q.Proceed()) {
        if (frente(r, q.CandidatePrimitiveIndex())) q.CommitNonOpaqueTriangleHit();
    }
    if (q.CommittedStatus() != COMMITTED_TRIANGLE_HIT) return nada;
    uint k = q.CommittedPrimitiveIndex();
    float t = toca(r, k);
    // Un borde redondeado puede estar dentro solo para la unidad de rayos.
    return hace_Golpe(triangulos[k].id, t < LEJOS ? t : q.CommittedRayT(), k);
}

bool tapa_tarjeta(Rayo r) {
    if (r.far <= r.near) return false;
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
    q.TraceRayInline(mundo, RAY_FLAG_NONE, 255, segmento(r));
    while (q.Proceed()) {
        if (frente(r, q.CandidatePrimitiveIndex())) q.CommitNonOpaqueTriangleHit();
    }
    return q.CommittedStatus() == COMMITTED_TRIANGLE_HIT;
}

#ifdef COMPARAR
StructuredBuffer<Rayo> rayos : register(t2);
struct Par { uint mano, tarjeta; float a, b; uint sombra_a, sombra_b; };
RWStructuredBuffer<Par> pares : register(u7);

[RootSignature(FIRMA)]
[numthreads(64, 1, 1)]
void contrastar(uint3 i : SV_DispatchThreadID) {
    if (i.x >= cuantos_hay) return;
    Rayo r = rayos[i.x];
    Golpe a = elegir(r), b = elegir_tarjeta(r);
    Par p = {a.id == NADA ? NADA : a.k, b.id == NADA ? NADA : b.k,
             a.t, b.t, tapa(r), tapa_tarjeta(r)};
    pares[i.x] = p;
}
#else
#define elegir elegir_tarjeta
#define tapa tapa_tarjeta
#define exponer exponer_tarjeta
#endif
