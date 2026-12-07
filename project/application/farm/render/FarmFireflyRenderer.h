#pragma once
#include "math/Matrix.h"
#include <d3d12.h>
#include <wrl.h>

class Camera;
class DirectXCommon;

class FarmFireflyRenderer final {
public:
    bool Initialize(DirectXCommon& dx);
    void Prepare(const Camera& camera, float night, float seconds);
    void Draw(ID3D12GraphicsCommandList* commands) const;
private:
    struct Frame {
        Matrix4x4 viewProjection;
        Vector4 rightPhase, upIntensity, bank;
    } frame_{};
    static_assert(sizeof(Frame) == 28 * sizeof(float));
    Microsoft::WRL::ComPtr<ID3D12RootSignature> root_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipeline_;
};
