#include "farm/render/FarmRenderer.h"

#include "farm/core/FarmGrid.h"
#include "farm/system/FarmHarvestVisualSystem.h"
#include "farm/system/FarmPestVisualSystem.h"
#include "farm/render/FarmMaterialStyle.h"
#include "farm/render/FarmFarmerModel.h"
#include "farm/render/FarmCarrotGripPose.h"
#include "farm/render/FarmPondLayout.h"
#include "3d/Object3d.h"
#include "3d/Camera.h"
#include "3d/ModelManager.h"
#include <filesystem>

namespace farm {

FarmRenderer::FarmRenderer() = default;
FarmRenderer::~FarmRenderer() = default;

bool FarmRenderer::Initialize(Object3dCommon* common, ModelManager* models, Texture2DHandle whiteTexture) {
	if (IsReady()) { return true; }
	if (!common || !models) return false;
	std::array<Model*,kFarmMeshPaths.size()> loaded{};
	bool cropsReady=true;
	for (std::size_t i=0;i<loaded.size();++i) {
		const auto shape=static_cast<FarmMeshShape>(i);
		const bool crop=shape>=FarmMeshShape::Turnip && shape<=FarmMeshShape::PumpkinVines;
		const char* path=kFarmMeshPaths[i];
		std::error_code error;
		if (std::filesystem::is_regular_file(std::filesystem::path("Resources")/path,error)) {
			models->LoadModel(path);
			loaded[i]=models->GetModel(path);
			if (loaded[i] && loaded[i]->HasSkinCluster()) loaded[i]=nullptr;
		}
		if (!loaded[i]) {
			if (!crop) return false;
			cropsReady=false;
		}
	}
	meshModels_=loaded;
	cropsReady_=cropsReady;
    auto* textures=TextureManager::GetInstance();
    spectatorAlbedo_=textures->LoadTexture2D("Resources/farm/farmer/spectator_albedo.png");
    if(!spectatorAlbedo_.IsValid() || spectatorAlbedo_==textures->GetFallback2D()) return false;
	common_=common;
    liveCrops_.reserve(kMaximumCropParts);
	whiteTexture_=whiteTexture;
    farmerPalette_=TextureManager::GetInstance()->LoadTexture2D("Resources/farm/farmer/palette.png");
    constexpr size_t kToolParts=4+2; // Four simultaneous cans and the handle/blade of one hoe.
    constexpr size_t kReserve=kMaximumParts+kMaximumTargetParts+kMaximumCropParts+kMaximumHarvestParts+FarmPestMeshParts::kCapacity+kToolParts;
    constexpr size_t kFarmerParts=8+2+7*tour::Traffic::capacity;
	parts_.reserve(kReserve+kFarmerParts+kFarmPondParts+kGripParts);
	objects_.reserve(kReserve+kFarmerParts+kFarmPondParts+kGripParts);
	return true;
}

void FarmRenderer::Prepare(const FarmGrid& grid, const FarmVisualSystem& visual, Camera* camera,
	int hoveredTileIndex, const FarmHarvestVisualSystem* harvest, bool showSelection, const FarmPestVisualSystem* pests,
	const vegetation::WindFrame& wind,const FarmBrushPlaySystem* brush,const FarmActionParticles* actions,const FarmerPose* farmer,
    const Vector3* pondHoeTip,const CarrotGrip& grip,std::span<const FarmIrrigationTileFlow> flow,std::span<const Vector4> waterSamples,
    std::span<const Vector4> waterPorts,float waterClock,int guidedTile,const tour::Traffic* traffic) {
    liveCrops_.clear(); preparedBoard_=nullptr;
	parts_.clear();
	lastDrawTileCount_ = 0;
	limitExceeded_ = false;
	if (!IsReady() || !visible_ || !camera) { return; }
	if (grid.GetTileCount() > static_cast<int>(kMaximumParts)) { limitExceeded_ = true; return; }
	std::size_t terrainCount = 0;
	std::size_t plantCount = 0;
    const bool sampled=waterSamples.size()==static_cast<size_t>(grid.GetTileCount())+1;
    const bool routed=sampled && waterPorts.size()==static_cast<size_t>(grid.GetTileCount());
    const auto& layout=visual.GetLayout();
    const float invPitch=routed && layout.tileSize+layout.tileGap>0.f?1.f/(layout.tileSize+layout.tileGap):0.f;
	VisitFarmPond(grid,visual,[&](FarmMeshPart part){
        if(sampled && part.water) part.wetFront=waterSamples.back();
        if(routed && part.water) { part.color={}; part.wetFront={0,0,0,waterSamples.back().w}; }
        parts_.push_back(part);
    });
    const auto* strokes=actions?actions->HoeStrokes(grid):nullptr;
    const auto* swing=strokes?strokes->Active():nullptr;
    const int pendingHoeTile=swing && strokes->WaitingForHit(swing->tile)?swing->tile:-1;
	for (int index = 0; index < grid.GetTileCount(); ++index) {
		auto tileParts = BuildFarmTileMeshParts(grid, index, visual,actions?actions->PendingWater(grid,index):0.f,
            pendingHoeTile,flow);
        if(actions && grid.GetTile(index)->feature==FarmTileFeature::Canal) {
            const auto front=actions->WaterFront(grid,index);
            if(front.fromPond || front.parent>=0) {
                const auto center=visual.GetTileCenter(grid,index);
                const float pitch=visual.GetLayout().tileSize+visual.GetLayout().tileGap;
                const auto upstream=front.fromPond?pond::FeederCenter(center,pitch):visual.GetTileCenter(grid,front.parent);
                RevealFarmWater(tileParts,center,upstream,
                    front.outlet>=0?visual.GetTileCenter(grid,front.outlet):center,
                    pitch*.5f,front.fraction);
            }
        }
		if (terrainCount + tileParts.count > kMaximumParts) {
			parts_.clear(); lastDrawTileCount_ = 0; limitExceeded_ = true; return;
		}
        if(sampled) for(size_t k=0;k<tileParts.count;++k)
            if(auto& part=tileParts.parts[k];part.water) {
                part.wetFront=waterSamples[index];
                if(routed) {const auto center=visual.GetTileCenter(grid,index);
                    part.color=waterPorts[index]; part.wetFront={center.x,center.z,invPitch,waterSamples[index].w};}
            }
		parts_.insert(parts_.end(), tileParts.parts.begin(), tileParts.parts.begin() + tileParts.count);
		terrainCount += tileParts.count;
		const auto repellent = BuildFarmRepellentMeshParts(grid, index, visual);
		auto crops = HasCropMeshes() ? BuildFarmCropMeshParts(grid, index, visual) : FarmCropMeshParts{};
        if (actions && crops.count) {
            const float emergence=actions->SproutScale(grid,index,grid.GetTile(index)->crop);
            if (emergence<.02f) crops.count=0;
            else if (emergence<1.f) for (size_t i=0;i<crops.count;++i) crops.parts[i].scale=crops.parts[i].scale*emergence;
        }
		if (plantCount + repellent.count + crops.count > kMaximumCropParts) {
			parts_.clear(); lastDrawTileCount_ = 0; limitExceeded_ = true; return;
		}
		parts_.insert(parts_.end(), repellent.parts.begin(), repellent.parts.begin() + repellent.count);
        if (index==grip.tile && grip.tension>0.f)
            VisitCarrotGrip(visual.GetTileVisualData(grid,index),grip,crops,
                [this](const FarmMeshPart& p){parts_.push_back(p);});
        for(size_t i=0;i<crops.count;++i) liveCrops_.push_back({parts_.size()+i,index,grid.GetTile(index)->crop});
		parts_.insert(parts_.end(), crops.parts.begin(), crops.parts.begin() + crops.count);
		plantCount += repellent.count + crops.count;
		lastDrawTileCount_ += tileParts.count > 0 ? 1 : 0;
	}
	const auto livePartEnd = parts_.size();
    if(traffic) VisitSpectators(*traffic,camera->GetTranslate(),[this](const FarmMeshPart& p){parts_.push_back(p);});
    if (farmer && farmer->fieldWorker) {
        float pourAge=0.f;
        if(actions && farmer->carriesCan) for(const auto& p:actions->Pours(grid))
            if(p.handheld && !p.interrupted && p.tile>=0) { pourAge=p.age; break; }
        VisitFieldWorker(*farmer,[this](const FarmMeshPart& p){parts_.push_back(p);},
            swing && swing->handheld?swing->age:0.f,pourAge);
    } else if (farmer) {
        const auto body=BuildFarmerModel(*farmer);
        for(const auto& part:body)
            if(part.shape!=FarmMeshShape::FarmerHoe || farmer->carriesHoe) parts_.push_back(part);
        if (const auto mark=BuildFurrowMark(grid,visual,*farmer))
            parts_.insert(parts_.end(),mark->begin(),mark->end());
    }
    const auto* stroke=strokes?strokes->Active():nullptr;
    if(pondHoeTip || (stroke && !stroke->handheld)) {
        auto pose=pondHoeTip ? hoeing::ToolPose{{},visual.GetLayout().tileSize,.74f} : hoeing::Pose(*stroke);
        if(pondHoeTip) pose.grip=*pondHoeTip-pose.Edge();
        if(pose.scale>=.005f) {
            FarmMeshPart tool{};
            tool.position=pose.grip; tool.roll=pose.roll; tool.scale={pose.scale,pose.scale,pose.scale};
            tool.shape=FarmMeshShape::HoeHandle; tool.color={.61f,.36f,.16f,1.f};
            parts_.push_back(tool);
            tool.shape=FarmMeshShape::HoeBlade; tool.color={.42f,.52f,.55f,1.f};
            parts_.push_back(tool);
        }
    }
    if (actions) for(const auto& pour:actions->Pours(grid)) {
        if(pour.handheld || pour.tile<0 || pour.age>=watering::kReleaseEnd+watering::kRetract) continue;
        const auto pose=watering::Pose(pour,pour.age);
        if(pose.scale<.005f) continue;
        FarmMeshPart can{};
        can.shape=FarmMeshShape::WateringCan; can.position=pose.pivot; can.roll=pose.roll;
        can.scale={pose.scale,pose.scale,pose.scale}; can.color={.40f,.64f,.65f,1.f};
        parts_.push_back(can);
    }
	static_assert(kMaximumHarvestParts == FarmHarvestVisualSystem::kCapacity * harvest::kMaxParts);
	if (harvest && HasCropMeshes()) {
		for (std::size_t i = 0; i < FarmHarvestVisualSystem::kCapacity; ++i) {
			const auto effect = harvest->GetParts(grid, i);
			parts_.insert(parts_.end(), effect.parts.begin(), effect.parts.begin() + effect.count);
		}
	}
	if (pests) {
		const auto cues = pests->BuildParts(grid, visual);
		parts_.insert(parts_.end(), cues.parts.begin(), cues.parts.begin() + cues.count);
	}
	const int selectedIndex = showSelection ? grid.GetSelectedIndex() : -1;
	const int mark=farmer && farmer->fieldWorker ? farmer->workTarget : (showSelection || layout.creativeMeadow) && guidedTile>=0 ? guidedTile : selectedIndex;
    const float emphasis=mark>=0 && mark==guidedTile ? .75f+.25f*std::sin(wind.phase) : 0.f;
	const auto selection = BuildFarmTargetMeshParts(grid,mark,visual,false,emphasis);
	static_assert(selection.parts.size() * 2 == kMaximumTargetParts);
	parts_.insert(parts_.end(), selection.parts.begin(), selection.parts.begin() + selection.count);
    const auto hoverIndex=guidedTile>=0 ? selectedIndex : hoveredTileIndex;
	if (showSelection && hoverIndex != mark) {
		const auto hover = BuildFarmHoverMeshParts(grid, hoverIndex, visual);
		parts_.insert(parts_.end(), hover.parts.begin(), hover.parts.begin() + hover.count);
	}
	// Retain unused objects until scene destruction; previous-frame GPU work is fenced by PostDraw.
	while (objects_.size() < parts_.size()) {
		auto object = std::make_unique<Object3d>();
		object->Initialize(common_);
		object->SetModel(meshModels_[static_cast<std::size_t>(FarmMeshShape::Box)]);
		object->SetTexture(whiteTexture_);
		objects_.push_back(std::move(object));
	}
    size_t cropCursor=0;
	for (std::size_t index = 0; index < parts_.size(); ++index) {
		const auto& part = parts_[index];
		auto& object = *objects_[index];
		const auto shape=static_cast<std::size_t>(part.shape);
		if (shape>=meshModels_.size() || !meshModels_[shape]) { parts_.clear(); lastDrawTileCount_=0; return; }
		Model* desired=meshModels_[shape];
		if (object.GetModel() != desired) { object.SetModel(desired); }
        const bool farmerMesh=part.shape>=FarmMeshShape::FarmerBody && part.shape<=FarmMeshShape::FarmerHoe;
        object.SetTexture(part.shape>=FarmMeshShape::SpectatorStraw ? spectatorAlbedo_ : farmerMesh ? farmerPalette_ : whiteTexture_);
        Vector3 touch{};
        if (cropCursor<liveCrops_.size() && liveCrops_[cropCursor].part==index) {
            const auto& crop=liveCrops_[cropCursor++];
            const auto lean=brush?brush->Lean(crop.tile,crop.crop):Vector2{};
            touch=CropBrushTilt(part.shape,lean);
        }
		const auto pose = index < livePartEnd ? CropWindPose(part, wind,touch) : FarmWindPose{part.position, {}};
		object.SetPosition(pose.position);
		object.SetRotation({pose.rotation.x+part.pitch,pose.rotation.y+part.yaw,pose.rotation.z+part.roll});
		if (!object.SetShearY(part.slope)) { parts_.clear(); lastDrawTileCount_ = 0; return; }
		if (!object.SetScale(part.scale)) { parts_.clear(); lastDrawTileCount_ = 0; return; }
		object.SetColor(part.color);
		const auto material = BuildFarmMaterialStyle(part);
		object.SetSpecularType(material.detail.x > 0.0f ?
			Object3d::SpecularType::BlinnPhong : Object3d::SpecularType::None);
        // The routed PS reads this static-material CB as its own packed parameter block.
        object.SetShininess(routed && part.water?waterClock:material.shininess);
		if (!object.SetSurfaceDetail(material.detail) || !object.SetSurfaceFront(part.wetFront)) { parts_.clear(); lastDrawTileCount_ = 0; return; }
		object.SetEnableLighting(!part.water && part.surface != FarmMeshSurface::Selection &&
			part.surface != FarmMeshSurface::Hover && part.surface != FarmMeshSurface::PestCue);
		object.Update(camera, 0.0f);
	}
    preparedBoard_=&grid; preparedGeneration_=grid.GetGeneration();
}

std::optional<FarmBrushContact> FarmRenderer::PickBrushContact(const FarmGrid& grid,const FarmVisualSystem& visual,
    int groundTile,const Vector3& origin,const Vector3& ray) const {
    if (!visible_ || preparedBoard_!=&grid || preparedGeneration_!=grid.GetGeneration()) return {};
    std::optional<FarmBrushContact> hit;
    float limit=(std::numeric_limits<float>::max)();
    if (const auto* tile=grid.GetTile(groundTile)) {
        if (tile->feature==FarmTileFeature::None) {
            if (TryPickFarmSoilSurface(BuildFarmSoilSurface(grid,groundTile,visual),origin,ray,limit) &&
                tile->state!=FarmTileState::Empty) hit=FarmBrushContact{groundTile,origin+ray*limit,false};
        } else if (ray.y<-.00001f) {
            const auto data=visual.GetTileVisualData(grid,groundTile);
            limit=(std::max)(0.f,(data.waterSurfaceCenter.y-origin.y)/ray.y);
        }
    }
    // Use last rendered poses, including wind. First reject bounded crop parts before visiting their triangles.
    for (const auto& live:liveCrops_) {
        const auto* tile=grid.GetTile(live.tile);
        if (!tile || tile->crop!=live.crop) continue;
        const auto& part=parts_[live.part];
        const float radius=1.9f*(std::max)({part.scale.x,part.scale.y,part.scale.z});
        const auto delta=part.position-origin;
        const float t=std::clamp(delta.x*ray.x+delta.y*ray.y+delta.z*ray.z,0.f,limit);
        const auto nearPoint=delta-ray*t;
        if (nearPoint.x*nearPoint.x+nearPoint.y*nearPoint.y+nearPoint.z*nearPoint.z>radius*radius) continue;
        const auto inv=MatrixMath::Inverse(objects_[live.part]->GetWorldMatrix());
        const auto local=MatrixMath::Transform(origin,inv);
        const auto d=MatrixMath::Transform(origin+ray,inv)-local;
        const auto* model=meshModels_[static_cast<size_t>(part.shape)];
        if (model && model->IntersectStaticTriangles(local,d,limit))
            hit=FarmBrushContact{live.tile,origin+ray*limit,true};
    }
    return hit;
}

void FarmRenderer::Draw() {
	if (!visible_ || !IsReady()) { return; }
	for (std::size_t index = 0; index < parts_.size(); ++index) { objects_[index]->Draw(); }
}

size_t FarmRenderer::DrawLayer(bool water,ID3D12PipelineState* staticPipeline) {
    if(!visible_ || !IsReady()) return 0;
    size_t draws=0;
    for(size_t i=0;i<parts_.size();++i) if(parts_[i].water==water) {
        objects_[i]->DrawStaticWithPipeline(staticPipeline); draws+=objects_[i]->GetModel()->GeometryDrawCount();
    }
    return draws;
}

void FarmRenderer::DrawShadow() {
	if (!visible_ || !IsReady()) { return; }
	for (std::size_t index = 0; index < parts_.size(); ++index) {
		if (!parts_[index].water && parts_[index].surface != FarmMeshSurface::SoilBoundary &&
			parts_[index].surface != FarmMeshSurface::Selection &&
			parts_[index].surface != FarmMeshSurface::Hover &&
			parts_[index].surface != FarmMeshSurface::PestCue) { objects_[index]->DrawShadow(); }
	}
}

} // namespace farm
