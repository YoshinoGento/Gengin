#include "farm/render/FarmFireflyRenderer.h"
#include "farm/system/FarmTourSystem.h"
#include "3d/Camera.h"
#include "base/DirectXCommon.h"
#include <cmath>

namespace {
constexpr UINT kFireflies = 24;
constexpr float kBankX = -9.f, kBankZ = 10.f;
constexpr float kFadeStart = 22.f, kFadeEnd = 38.f;
constexpr float kTwilightStart = .36f, kTwilightEnd = .88f;
constexpr float kCycleSeconds = 100.f; // Divides the scenery clock's 1000-second wrap.
float Ramp(float low, float high, float value) {
    const float t = std::clamp((value-low)/(high-low), 0.f, 1.f);
    return t*t*(3.f-2.f*t);
}
}

bool FarmFireflyRenderer::Initialize(DirectXCommon& dx) {
    auto* device = dx.GetDevice();
    if (!device) return false;
    const auto vs = dx.CompileShader(L"Resources/shader/FarmFirefly.VS.hlsl", L"vs_6_0");
    const auto ps = dx.CompileShader(L"Resources/shader/FarmFirefly.PS.hlsl", L"ps_6_0");
    if (!vs || !ps) return false;
    D3D12_ROOT_PARAMETER param{};
    param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    param.Constants.Num32BitValues = sizeof(Frame)/sizeof(float);
    param.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
    D3D12_ROOT_SIGNATURE_DESC desc{};
    desc.NumParameters = 1; desc.pParameters = &param;
    Microsoft::WRL::ComPtr<ID3DBlob> blob, error;
    if (FAILED(D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&error)) ||
        FAILED(device->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root_)))) return false;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
    pso.pRootSignature = root_.Get();
    pso.VS = {vs->GetBufferPointer(),vs->GetBufferSize()}; pso.PS = {ps->GetBufferPointer(),ps->GetBufferSize()};
    pso.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso.RasterizerState.DepthClipEnable = TRUE;
    // Color only: do not replace scene alpha, normals or opaque depth with a luminous quad.
    pso.BlendState.IndependentBlendEnable = TRUE;
    auto& blend = pso.BlendState.RenderTarget[0];
    blend.BlendEnable = TRUE;
    blend.SrcBlend = blend.DestBlend = blend.SrcBlendAlpha = blend.DestBlendAlpha = D3D12_BLEND_ONE;
    blend.BlendOp = blend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    blend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE;
    pso.DepthStencilState.DepthEnable = TRUE;
    pso.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    pso.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    pso.NumRenderTargets = 2;
    pso.RTVFormats[0] = pso.RTVFormats[1] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pso.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
    pso.SampleDesc.Count = 1; pso.SampleMask = UINT_MAX;
    pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    return SUCCEEDED(device->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&pipeline_)));
}

void FarmFireflyRenderer::Prepare(const Camera& camera, float night, float seconds) {
    frame_.upIntensity.w = 0;
    if (!(night > kTwilightStart) || !std::isfinite(seconds)) return;
    const auto& m = camera.GetWorldMatrix().m;
    const float distance = std::hypot(m[3][0]-kBankX,m[3][1]-farm::tour::groundY,m[3][2]-kBankZ);
    if (!(distance < kFadeEnd)) return;
    const float intensity = Ramp(kTwilightStart,kTwilightEnd,night)*(1-Ramp(kFadeStart,kFadeEnd,distance));
    frame_.viewProjection = camera.GetViewProjectionMatrix();
    frame_.rightPhase = {m[0][0],m[0][1],m[0][2],std::fmod(seconds,kCycleSeconds)*(2*std::numbers::pi_v<float>/kCycleSeconds)};
    frame_.upIntensity = {m[1][0],m[1][1],m[1][2],intensity};
    frame_.bank = {kBankX,farm::tour::groundY,kBankZ,0};
}

void FarmFireflyRenderer::Draw(ID3D12GraphicsCommandList* commands) const {
    if (!commands || !pipeline_ || !(frame_.upIntensity.w > 0)) return;
    commands->SetPipelineState(pipeline_.Get());
    commands->SetGraphicsRootSignature(root_.Get());
    commands->SetGraphicsRoot32BitConstants(0,sizeof(Frame)/sizeof(float),&frame_,0);
    commands->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commands->DrawInstanced(6,kFireflies,0,0);
}
