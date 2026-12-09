Texture2D<float4> meadow:register(t1);SamplerState tiles:register(s0);
float4 main(float4 pos:SV_POSITION,float2 uv:TEXCOORD0,float light:TEXCOORD1):SV_TARGET {
    return float4(meadow.Sample(tiles,uv).rgb*light,1);
}
