/* Suavizacao de serrilhado (metodo FXAA, busca ao longo da borda), nitidez e cor num so passe. */
sampler2D s : register(s0);
float4 px  : register(c0);    /* 1/largura, 1/altura, suavizar (0/1), nitidez */
float4 cor : register(c1);    /* vivacidade, contraste */

float3 at(float2 p) { return tex2Dlod(s, float4(p, 0, 0)).rgb; }
float luma(float3 c) { return dot(c, float3(0.299, 0.587, 0.114)); }
float lumaAt(float2 p) { return luma(at(p)); }

static const float PASSO[10] = { 1, 1, 1, 1, 1.5, 2, 2, 2, 4, 8 };

float4 main(float2 t : TEXCOORD0) : COLOR
{
    float2 d = px.xy;
    float3 m = at(t);
    float3 cn = at(t + float2(0, -d.y)), cs = at(t + float2(0, d.y));
    float3 cw = at(t + float2(-d.x, 0)), ce = at(t + float2(d.x, 0));
    float M = luma(m), N = luma(cn), S = luma(cs), W = luma(cw), E = luma(ce);
    float hi = max(M, max(max(N, S), max(W, E))), lo = min(M, min(min(N, S), min(W, E)));
    float range = hi - lo;
    float3 c = m;

    [branch] if (px.z > 0 && range > max(0.0312, hi * 0.125)) {
        float NW = lumaAt(t - d), SE = lumaAt(t + d);
        float NE = lumaAt(t + float2(d.x, -d.y)), SW = lumaAt(t + float2(-d.x, d.y));
        float eh = abs(NW + SW - 2 * W) + 2 * abs(N + S - 2 * M) + abs(NE + SE - 2 * E);
        float ev = abs(NW + NE - 2 * N) + 2 * abs(W + E - 2 * M) + abs(SW + SE - 2 * S);
        bool horz = eh >= ev;
        float l1 = horz ? N : W, l2 = horz ? S : E;
        float g1 = l1 - M, g2 = l2 - M;
        bool first = abs(g1) >= abs(g2);
        float grad = 0.25 * max(abs(g1), abs(g2));
        float len = horz ? d.y : d.x;
        if (first) len = -len;
        float avg = 0.5 * ((first ? l1 : l2) + M);

        float2 e = t + (horz ? float2(0, len * 0.5) : float2(len * 0.5, 0));
        float2 stp = horz ? float2(d.x, 0) : float2(0, d.y);
        float2 p1 = e - stp, p2 = e + stp;
        float d1 = lumaAt(p1) - avg, d2 = lumaAt(p2) - avg;
        bool r1 = abs(d1) >= grad, r2 = abs(d2) >= grad;
        [unroll] for (int i = 1; i < 10; i++) {
            if (!r1) { p1 -= stp * PASSO[i]; d1 = lumaAt(p1) - avg; r1 = abs(d1) >= grad; }
            if (!r2) { p2 += stp * PASSO[i]; d2 = lumaAt(p2) - avg; r2 = abs(d2) >= grad; }
        }
        float a1 = horz ? t.x - p1.x : t.y - p1.y, a2 = horz ? p2.x - t.x : p2.y - t.y;
        float near = min(a1, a2);
        bool below = M - avg < 0;
        bool good = ((a1 < a2 ? d1 : d2) < 0) != below;
        float off = good ? 0.5 - near / (a1 + a2) : 0;

        float sub = saturate(abs((2 * (N + S + W + E) + NW + NE + SW + SE) / 12 - M) / range);
        sub = (3 - 2 * sub) * sub * sub;
        off = max(off, sub * sub * 0.6);
        c = at(t + (horz ? float2(0, off * len) : float2(off * len, 0)));
    }

    /* Nitidez: menor onde ja ha contraste forte, para nao criar halo nem refazer o serrilhado. */
    float3 blur = (cn + cs + cw + ce) * 0.25;
    float3 sharp = c + (m - blur) * px.w * saturate(1 - range * 1.6);
    float3 mn = min(m, min(min(cn, cs), min(cw, ce))), mx = max(m, max(max(cn, cs), max(cw, ce)));
    c = clamp(sharp, mn - 0.03, mx + 0.03);
    c = saturate(c);

    c = lerp(c, c * c * (3 - 2 * c), cor.y);
    float sat = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
    c = lerp(luma(c).xxx, c, 1 + cor.x * (1 - sat));
    return float4(saturate(c), 1);
}
