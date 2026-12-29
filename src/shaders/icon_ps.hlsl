sampler2D s : register(s0);
float4 main(float4 c : COLOR0, float2 t : TEXCOORD0) : COLOR { return tex2D(s, t) * c.a; }  /* alfa pre-multiplicado */
