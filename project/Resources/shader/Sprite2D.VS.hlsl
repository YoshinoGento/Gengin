#include "Sprite2D.hlsli"

struct TransformationMatrix
{
    float4x4 WVP;
    float4x4 World;
    float4 sliceInsets;
    float4 sliceUV;
};

// --- 古いシェーダーモデルでも動く cbuffer の書き方に変更 ---
cbuffer cbTransformationMatrix : register(b0)
{
    TransformationMatrix gTransformationMatrix;
};
// --------------------------------------------------------

struct VertexShaderInput
{
    float4 position : POSITION0;
    float2 texcoord : TEXCOORD0;
};

float SliceBoundary(uint index, float inset)
{
    if (index == 1) return inset;
    if (index == 2) return 1.0f - inset;
    return index == 0 ? 0.0f : 1.0f;
}

VertexShaderOutput main(VertexShaderInput input, uint instance : SV_InstanceID)
{
    VertexShaderOutput output;
    if (gTransformationMatrix.sliceInsets.x > 0.0f)
    {
        // Neighbours evaluate the same boundary, including when a tiny control has no centre.
        uint2 edge = uint2(instance % 3, instance / 3) + uint2(input.position.xy);
        float4 inset = gTransformationMatrix.sliceInsets;
        input.position.xy = float2(SliceBoundary(edge.x, inset.x), SliceBoundary(edge.y, inset.y));
        float2 uv = float2(SliceBoundary(edge.x, inset.z), SliceBoundary(edge.y, inset.w));
        input.texcoord = lerp(gTransformationMatrix.sliceUV.xy, gTransformationMatrix.sliceUV.zw, uv);
    }
    
    // 座標変換
    output.position = mul(input.position, gTransformationMatrix.WVP);
    output.texcoord = input.texcoord;
    
    return output;
}
