struct VertexShaderOutput
{
    float4 position : SV_POSITION;
    float2 texcoord : TEXCOORD0;
    float3 normal : NORMAL0;
    float3 worldPosition : POSITION0; // Reflections use the same space as Camera.worldPosition.
};

struct Material
{
    float4 color;
    int enableLighting;
    float shininess; 
    float environmentCoefficient;
    int specularType;
    float4x4 uvTransform;
    float4 surfaceDetail;
    float4 outdoorAmbient;
    float4 surfaceFront;
};

struct DirectionalLight
{
    float4 color;
    float3 direction;
    float intensity;
};

struct Camera
{
    float3 worldPosition;
};
