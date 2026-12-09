#pragma once
#include "title/TitlePresentationSystem.h"
#include "math/Matrix.h"
#include "environment/GrassPressureTrail.h"
#include <d3d12.h>
#include <wrl.h>

class Object3dCommon;
class ModelManager;
class Model;
class Camera;

namespace title {
class TitleGrassRenderer final {
public:
    enum class Landscape { Title, Farm };
    TitleGrassRenderer() = default;
    ~TitleGrassRenderer() { Finalize(); }
    TitleGrassRenderer(const TitleGrassRenderer&) = delete;
    TitleGrassRenderer& operator=(const TitleGrassRenderer&) = delete;
    bool Initialize(Object3dCommon* common, ModelManager* models,
        Landscape landscape = Landscape::Title);
    void Update(const Frame& frame, const Camera& camera,const vegetation::GrassPressureTrail::Samples& trail={}) noexcept;
    void DrawShadow();
    void Draw();
    void DrawReflection(float waterHeight);
#ifdef FARM_TERRACE_WORKSHOP
    void SetFieldFootprint(const Vector4& bounds) noexcept { fieldFootprint_=bounds; }
#endif
    void Finalize() noexcept;
private:
    static constexpr std::size_t kMaximumPatches = 1024;
    struct Instance {
        Vector4 positionScale{};
        Vector4 tint{};
        Vector2 yaw{};
        Vector3 plantingMargins[3]{};
    };
    struct Constants {
        Matrix4x4 viewProjection{};
        Vector4 lightColor{};
        Vector4 lightDirectionIntensity{};
        Vector4 wind{};
        Vector4 wave{};
        vegetation::GrassPressureTrail::Samples trail{};
#ifdef FARM_TERRACE_WORKSHOP
        Vector4 fieldFootprint{};
#endif
    };
    static_assert(sizeof(Instance) == 76);
#ifdef FARM_TERRACE_WORKSHOP
    Vector4 fieldFootprint_{};
    static_assert(sizeof(Constants)==256);
#else
    static_assert(sizeof(Constants) == 240);
#endif
    static_assert(sizeof(Constants) <= D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
    bool CreatePipelines(Landscape landscape);
    void BindAndDraw(bool shadow);
    // Backend/Model/shadow SRV are borrowed; retained buffers outlive both passes until PostDraw Fence.
    Object3dCommon* common_ = nullptr;
    Model* model_ = nullptr;
    Model* farModel_ = nullptr;
    UINT count_ = 0;
    UINT shadowCount_ = 0;
    bool ready_ = false;
    D3D12_VERTEX_BUFFER_VIEW instancesView_{};
    Microsoft::WRL::ComPtr<ID3D12Resource> instances_, mainConstants_, shadowConstants_, reflectionConstants_;
    Constants* mainMapped_ = nullptr;
    Constants* shadowMapped_ = nullptr;
    Constants* reflectionMapped_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D12RootSignature> root_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> mainPipeline_, shadowPipeline_, reflectionPipeline_;
};
}
