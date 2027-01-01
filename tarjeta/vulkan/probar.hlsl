// Sombreador mínimo propio para probar VK_KHR_ray_query en Vulkan.
struct Rayo {
    float3 o;
    float near;
    float3 d;
    float far;
};

[[vk::binding(0, 0)]] RaytracingAccelerationStructure mundo;
[[vk::binding(1, 0)]] StructuredBuffer<Rayo> rayos;
[[vk::binding(2, 0)]] RWStructuredBuffer<float> distancias;

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID) {
    if (id.x >= 64u || id.y >= 64u) return;
    uint k = id.y * 64u + id.x;
    Rayo r = rayos[k];
    RayDesc s;
    s.Origin = r.o;
    s.Direction = r.d;
    s.TMin = r.near;
    s.TMax = r.far;
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_CULL_BACK_FACING_TRIANGLES> q;
    q.TraceRayInline(mundo, RAY_FLAG_NONE, 255u, s);
    q.Proceed();
    distancias[k] = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? q.CommittedRayT() : -1.0f;
}
