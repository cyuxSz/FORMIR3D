// t1 sirve directamente a BuildRaytracingAccelerationStructure.
// t2 guarda una tinta por cara de la escena seguida de las normales locales.
StructuredBuffer<float3> puntos : register(t1);
float3 rotar(Marco m, float3 v) {
    return m.x * v.x + m.y * v.y + m.z * v.z;
}
Triangulo cara_mundo(uint i, uint k) {
    Marco m = marcos[i];
    uint j = 3u * (m.n3 + k);
    float3 p = m.origen + rotar(m, puntos[j]);
    float3 q = m.origen + rotar(m, puntos[j+1u]);
    float3 r = m.origen + rotar(m, puntos[j+2u]);
    uint id = m.n1 + k;
    return hace_Triangulo(p, id, q-p, datos[id], r-p, i);
}
float3 normal_mundo(uint i, uint k, uint esquina) {
    Marco m = marcos[i];
    uint j = m.n2 + 9u*k + 3u*esquina;
    return rotar(m, asfloat(uint3(datos[j], datos[j+1u], datos[j+2u])));
}
