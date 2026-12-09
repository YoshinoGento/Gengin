#include "farm/ui/FarmRuntimeUI.h"
#include "farm/system/views/FarmScreenPolicy.h"
#include "farm/ui/FarmExperienceView.h"
#include "farm/ui/FarmRuntimeAtlas.h"
#include <fstream>
#include <sstream>
#include "farm/ui/FarmObservationView.h"
#include "farm/ui/FarmPlayFlowView.h"
#include "farm/ui/FarmCanalLessonView.h"
#include "farm/ui/FarmSeedShopView.h"
#include "farm/ui/FarmFieldActionView.h"
#include "farm/ui/FarmCameraView.h"
#include "farm/ui/FarmQualityView.h"
#include "farm/ui/FarmTerrainView.h"
#include "farm/ui/FarmHotbarView.h"
#include "farm/ui/FarmControlGuideView.h"
#include "farm/system/FarmFieldInput.h"
#include "farm/ui/FarmNextGoalView.h"
#include "farm/ui/FarmTimeAdvanceView.h"
#include "farm/ui/FarmMenuView.h"
#include "farm/ui/FarmDevelopmentView.h"
#include "farm/ui/FarmRecordBookView.h"
#include "farm/ui/FarmRepellentView.h"
#include "farm/ui/FarmRecoveryView.h"
#include "farm/ui/FarmPestView.h"
#include "farm/system/FarmOverviewCamera.h"
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include "farm/render/FarmContestStageLayout.h"

namespace {
using namespace farmui;
bool layoutValid = true;
std::array<bool,kLabels.size()> reportedLabels{};

bool Separated(Rect a, Rect b) {
    return a.x+a.width <= b.x || b.x+b.width <= a.x ||
        a.y+a.height <= b.y || b.y+b.height <= a.y;
}

Vector2 Center(Rect rect) {
    return {rect.x+rect.width/2, rect.y+rect.height/2};
}

void AssertReadable(const Item& item) {
    if (item.icon != HUDIcon::None) {
        assert(IsValidIcon(item.icon));
        assert(item.rect.width > 12 && item.rect.height > 12);
        return; // Icon labels are captions, not text inside the button.
    }
    const float space = item.value.empty() ? item.rect.width-20 : item.valueOffset-30;
    const auto& uv = kLabels[static_cast<std::size_t>(item.label)];
    const float scale = (std::min)(1.f,space/uv.width);
    // The atlas has transparent vertical padding; it is not the visible glyph height.
    const bool fits = scale >= 20.f/26.f &&
        (item.value.empty() || item.valueOffset+14*(item.value.size()-1)+24 <= item.rect.width);
    if (!fits && !reportedLabels[static_cast<std::size_t>(item.label)]) {
        std::cerr << "Label " << static_cast<int>(item.label) << " requires " << uv.width*20.f/26.f
            << "px but has " << space << "px at " << item.rect.x << ',' << item.rect.y << '\n';
        reportedLabels[static_cast<std::size_t>(item.label)] = true;
    }
    layoutValid &= fits;
}

void AssertItemsDoNotOverlap(const View& view) {
    assert(view.count <= View::kCapacity);
    for (std::size_t i = 0; i < view.count; ++i) {
        const auto& a = view.items[i].rect;
        assert(a.width > 0 && a.height > 0);
        assert(a.x >= 0 && a.y >= 0 && a.x+a.width <= 1280 && a.y+a.height <= 720);
        for (std::size_t j = i+1; j < view.count; ++j) {
            if (!Separated(a, view.items[j].rect))
                std::cerr << "Overlap: items " << i << " and " << j << " (labels "
                    << static_cast<int>(view.items[i].label) << ", "
                    << static_cast<int>(view.items[j].label) << ")\n";
            assert(Separated(a, view.items[j].rect));
        }
    }
}

void AssertHalfOpenControl(const Item& item) {
    View isolated;
    isolated.items[0] = item;
    isolated.count = 1;
    const Rect r = item.rect;
    const float right = r.x+r.width, bottom = r.y+r.height;
    const float insideX = std::nextafter(right, r.x), insideY = std::nextafter(bottom, r.y);
    const auto expected = item.enabled ? item.request.action : Action::None;
    for (const auto p : {Vector2{r.x,r.y}, Vector2{insideX,r.y},
        Vector2{r.x,insideY}, Vector2{insideX,insideY}, Center(r)}) {
        assert(r.Contains(p) && isolated.Covers(p));
        const auto hit = isolated.Hit(p);
        assert(hit.action == expected);
        if (expected != Action::None) {
            assert(hit.argument == item.request.argument);
            assert(hit.inventoryGeneration == item.request.inventoryGeneration);
            assert(hit.farmGeneration == item.request.farmGeneration);
        }
    }
    for (const auto p : {Vector2{right,r.y}, Vector2{r.x,bottom}, Vector2{right,bottom},
        Vector2{std::nextafter(r.x,-INFINITY),r.y}, Vector2{r.x,std::nextafter(r.y,-INFINITY)},
        Vector2{std::numeric_limits<float>::quiet_NaN(),r.y}, Vector2{r.x,INFINITY}}) {
        assert(!r.Contains(p) && !isolated.Covers(p));
        assert(isolated.Hit(p).action == Action::None);
    }
}

void AssertPanelBounds(const View& view, Rect r, bool covered = true) {
    for (const auto p : {Vector2{r.x,r.y},
        Vector2{std::nextafter(r.x+r.width,r.x),std::nextafter(r.y+r.height,r.y)}, Center(r)}) {
        assert(view.Covers(p) == covered);
        assert(view.Hit(p).action == Action::None);
    }
    for (const auto p : {Vector2{r.x+r.width,r.y}, Vector2{r.x,r.y+r.height},
        Vector2{std::nextafter(r.x,-INFINITY),r.y}, Vector2{r.x,std::nextafter(r.y,-INFINITY)}})
        assert(!view.Covers(p));
}

void TestIconAtlasIndices() {
    constexpr std::array icons{
        HUDIcon::Hoe, HUDIcon::WateringCan, HUDIcon::SeedBag, HUDIcon::HarvestBasket,
        HUDIcon::Carrot, HUDIcon::Tomato, HUDIcon::Pumpkin, HUDIcon::WaterDrop,
        HUDIcon::Sprout, HUDIcon::Calendar, HUDIcon::Coin, HUDIcon::Terrain,
        HUDIcon::Pause, HUDIcon::Play, HUDIcon::Overview, HUDIcon::Follow,
        HUDIcon::Menu, HUDIcon::Shop, HUDIcon::SeedCarrot, HUDIcon::SeedTomato,
        HUDIcon::SeedPumpkin, HUDIcon::Rank, HUDIcon::Canal, HUDIcon::Source,
        HUDIcon::Back, HUDIcon::Check, HUDIcon::Undo, HUDIcon::Redo,
        HUDIcon::Plus, HUDIcon::Minus, HUDIcon::Close, HUDIcon::Inventory, HUDIcon::Fungicide};
    static_assert(icons.size() == 33 && View::kCapacity == 40);
    assert(kHUDIconSize == 64);
    for (std::size_t i = 0; i < icons.size(); ++i) {
        assert(static_cast<int>(icons[i]) == static_cast<int>(i) && IsValidIcon(icons[i]));
        const auto uv = IconUV(icons[i]);
        assert(uv.x == static_cast<float>(i%8)*64 && uv.y == static_cast<float>(i/8)*64);
        assert(uv.x+64 <= 512 && uv.y+64 <= 448);
    }
    for (int invalid : {-2,-1,33,34,(std::numeric_limits<int>::max)()}) {
        const auto icon = static_cast<HUDIcon>(invalid);
        assert(!IsValidIcon(icon));
        assert(IconUV(icon).x == 0 && IconUV(icon).y == 0);
    }
}

void TestFieldWheelHint() {
    using Route = farm::FieldWheelRoute;
    static_assert(farm::ResolveFieldWheelRoute(false,false) == Route::Tools);
    static_assert(farm::ResolveFieldWheelRoute(false,true) == Route::SeedKit);
    static_assert(farm::ResolveFieldWheelRoute(true,false) == Route::SeedPicker);
    static_assert(farm::ResolveFieldWheelRoute(true,true) == Route::SeedPicker);
    static_assert(WheelItemForSlot(1,false)->label == Label::WheelWater);
    static_assert(WheelItemForSlot(kFirstSeedSlot+1,false)->label == Label::Tomato);
    static_assert(WheelItemForSlot(kFirstSeedSlot+1,true)->label == Label::WheelCandidateTomato);
    static_assert(!WheelItemForSlot(-1,false) && !WheelItemForSlot(kHotbarSlots,false) && !WheelItemForSlot(0,true));
    using namespace std::chrono_literals;
    const farm::FieldWheelNotice::Clock::time_point t{};
    farm::FieldWheelNotice notice;
    notice.Record(Route::Tools, 0, 0, t);
    assert(!notice.Visible(Route::Tools, 0, t));
    notice.Record(Route::Tools, 0, 1, t);
    assert(notice.Visible(Route::Tools, 1, t+999ms));
    notice.Record(Route::Tools, 1, 1, t+999ms);
    assert(!notice.Visible(Route::Tools, 1, t+1s));
    notice.Record(Route::SeedKit, 4, 5, t+1s);
    notice.Record(Route::SeedKit, 5, 6, t+1500ms);
    assert(notice.Visible(Route::SeedKit, 6, t+2499ms));
    assert(!notice.Visible(Route::SeedPicker, 6, t+2499ms));
    assert(!notice.Visible(Route::SeedKit, 6, t+2499ms));
    notice.Record(Route::SeedPicker, 6, 4, t+3s);
    assert(!notice.Visible(Route::SeedPicker, 5, t+3s));
    View view;
    constexpr float width = 160.f;
    const auto place = [&](float x, float y) { return PlaceFieldWheelHint(view, {x,y}, width); };
    assert(place(600,340).width == 0);
    for (const auto hint : {WheelHint::Tools, WheelHint::Seeds}) {
        view.fieldWheelHint = hint;
        for (auto p : {Vector2{600,340}, Vector2{1,1}, Vector2{1279,1}, Vector2{1,719}, Vector2{1279,719}}) {
            const auto box = place(p.x,p.y);
            assert(box.width == width && !box.Contains(p));
            assert(box.x >= 0 && box.y >= 0 && box.x+box.width <= 1280 && box.y+box.height <= 720);
            const Vector2 center{box.x+width/2,box.y+box.height/2};
            assert(!view.Covers(center) && view.Hit(center).action == Action::None);
            const auto expanded = PlaceFieldWheelHint(view, p, width, 2*kWheelHintRowHeight);
            assert(expanded.width == width && expanded.height == 2*kWheelHintRowHeight && !expanded.Contains(p));
            assert(expanded.y >= 0 && expanded.y+expanded.height <= 720);
        }
    }
    view.Add(Label::Menu, {650,360,2,2});
    assert(place(600,340).x < 600);  // Even a HUD item entirely inside the proposed badge wins.
    assert(place(650,360).width == 0);
    assert(place(-1,100).width == 0);
    view.modal = true;
    assert(place(600,340).width == 0);
}

void TestHotbar() {
    constexpr std::array toolLabels{Label::Hoe,Label::Water,Label::Seed,Label::Harvest};
    constexpr std::array toolIcons{HUDIcon::Hoe,HUDIcon::WateringCan,HUDIcon::SeedBag,HUDIcon::HarvestBasket};
    constexpr std::array cropLabels{Label::Carrot,Label::Tomato,Label::Pumpkin};
    constexpr std::array cropIcons{HUDIcon::SeedCarrot,HUDIcon::SeedTomato,HUDIcon::SeedPumpkin};
    static_assert(farm::kPlayableCropCount == 3);
    for (bool enabled : {false,true}) for (int selectedTool : {-1,0,1,2,3,4})
    for (auto selectedCrop : {farm::CropType::None,farm::CropType::TestCrop,farm::CropType::Carrot,
        farm::CropType::Tomato,farm::CropType::Pumpkin})
    for (int seeds : {-1,0,7,(std::numeric_limits<int>::max)()}) {
        FarmHUDViewData state;
        state.currentToolIndex = selectedTool;
        state.selectedSeedCrop = selectedCrop;
        state.cropSeedCounts = {999,seeds,seeds,seeds};
        View bar;
        assert(!bar.hotbarVisible);
        BuildHotbarView(bar,state,enabled);
        assert(bar.hotbarVisible && bar.count == 7);
        AssertItemsDoNotOverlap(bar);
        int selectedTools = 0, selectedCrops = 0;
        for (std::size_t i = 0; i < bar.count; ++i) {
            const auto& item = bar.items[i];
            const bool tool = i < 4;
            const auto index = tool ? i : i-4;
            const auto expectedRect = tool ? HUDLayout::ToolSlot(static_cast<int>(index)) : HUDLayout::SeedSlot(static_cast<int>(index));
            assert(item.rect.x == expectedRect.x && item.rect.y == expectedRect.y);
            assert(item.rect.width == expectedRect.width && item.rect.height == expectedRect.height);
            assert(item.label == (tool ? toolLabels[index] : cropLabels[index]));
            assert(item.icon == (tool ? toolIcons[index] : cropIcons[index]));
            assert(item.request.action == (tool ? Action::Tool : Action::Crop));
            assert(item.request.argument == static_cast<int>(tool ? index : index+1));
            assert(item.enabled == enabled);
            assert(item.value == (tool ? "" : std::to_string((std::max)(0,seeds))));
            if (!tool) {
                const float glyphWidth = 14*static_cast<float>(item.value.size())+10;
                const float scale = (std::min)(0.58f,(item.rect.width-10)/glyphWidth);
                assert(glyphWidth*scale+9 <= item.rect.width+0.001f);
                assert(36*scale+3 <= item.rect.height);
            }
            const bool selected = tool ? selectedTool == static_cast<int>(index) :
                selectedCrop == farm::PlayableCrop(static_cast<int>(index));
            assert(item.selected == selected);
            if (tool) selectedTools += item.selected; else selectedCrops += item.selected;
            AssertReadable(item);
            AssertHalfOpenControl(item);
            assert(item.rect.x >= HUDLayout::tools.x && item.rect.y >= HUDLayout::tools.y);
            assert(item.rect.x+item.rect.width <= HUDLayout::tools.x+HUDLayout::tools.width);
            assert(item.rect.y+item.rect.height <= HUDLayout::tools.y+HUDLayout::tools.height);
            assert(bar.NextActionable(static_cast<int>(i),1) == (enabled ? static_cast<int>((i+1)%7) : -1));
            assert(bar.NextActionable(static_cast<int>(i),-1) == (enabled ? static_cast<int>((i+6)%7) : -1));
        }
        assert(selectedTools == (selectedTool >= 0 && selectedTool < 4 ? 1 : 0));
        assert(selectedCrops == (farm::ToCropSlot(selectedCrop) >= 1 ? 1 : 0));
        assert(bar.Hit({452,650}).action == Action::None && !bar.Covers({452,650}));
        bar.compactHUD = true;
        assert(bar.Covers({452,650}) && bar.Hit({452,650}).action == Action::None);
    }
    for (bool enabled : {false,true}) for (int focus = -1; focus <= kHotbarSlots; ++focus) {
        FarmHUDViewData state;
        state.currentToolIndex = 0;
        state.selectedSeedCrop = farm::CropType::Carrot;
        View bar;
        bar.Add(Label::Menu, {}, {Action::Menu});
        BuildHotbarView(bar,state,enabled,focus);
        const int expected = enabled && focus >= 0 && focus < kHotbarSlots ? focus : -1;
        assert(HotbarSlot(FocusedHotbarRequest(bar)) == expected);
        bar.modal = true;
        assert(FocusedHotbarRequest(bar).action == Action::None);
        bar.modal = false;
        assert(!bar.items[0].focused && HotbarSlot(bar.items[0].request) == -1);
        for (int i = 0; i < kHotbarSlots; ++i) {
            const auto& item = bar.items[i+1];
            assert(HotbarSlot(item.request) == i);
            assert(item.focused == (enabled && i == focus));
            assert(item.selected == (i == 0 || i == kFirstSeedSlot));
        }
    }
    for (int available : {0,1,6,7}) {
        View full;
        while (full.count < View::kCapacity-static_cast<std::size_t>(available)) full.Add(Label::Ready,{});
        const auto prefix = full.count;
        BuildHotbarView(full,{},true);
        assert(full.count == View::kCapacity);
        if (prefix > 0) assert(full.items[prefix-1].icon == HUDIcon::None);
        const auto last = full.items.back();
        full.IconButton(Label::Menu,HUDIcon::Menu,{}, {Action::Menu},true,true,"999");
        assert(full.count == View::kCapacity && full.items.back().icon == last.icon);
        assert(full.items.back().request.action == last.request.action && full.items.back().value == last.value);
    }
    std::cout << "PASS: hotbar 4 tools/3 crops, zero seeds, selection, navigation, exact bounds, capacity\n";
}

void TestCompactPanelCoverage() {
    for (bool compact : {false,true}) for (bool hotbar : {false,true})
    for (bool selected : {false,true}) for (bool goal : {false,true}) {
        View view;
        view.compactHUD = compact;
        view.hotbarVisible = hotbar;
        view.selectedTile = selected;
        view.goalVisible = goal;
        for (const auto panel : {HUDLayout::status,HUDLayout::economy})
            AssertPanelBounds(view,panel,compact);
        AssertPanelBounds(view,HUDLayout::tools,compact && hotbar);
        AssertPanelBounds(view,HUDLayout::selected,compact && selected);
        AssertPanelBounds(view,HUDLayout::goal,compact && goal);
        for (const auto freed : {Vector2{300,140},Vector2{900,200},Vector2{500,550},
            Vector2{390,548},Vector2{500,510},Vector2{1100,450},Vector2{1100,550},Vector2{640,300}})
            assert(!view.Covers(freed) && view.Hit(freed).action == Action::None);
        view.modal = true;
        assert(view.Covers({640,300}) && view.Hit({640,300}).action == Action::None);
    }
    for (bool enabled : {false,true}) for (bool selected : {false,true}) for (bool compact : {false,true}) {
        for (int i = 0; i < 4; ++i) {
            View view;
            FarmHUDViewData state; state.currentToolIndex = i;
            BuildHotbarView(view,state,enabled);
            view.compactHUD = compact;
            view.items[static_cast<std::size_t>(i)].selected = selected;
            const auto box = IconCaptionRect(view.items[static_cast<std::size_t>(i)]);
            View withoutCaption = view;
            withoutCaption.items[static_cast<std::size_t>(i)].selected = false;
            // The caption is presentation, never an implicit tool request.
            for (const auto p : {Center(box),Vector2{box.x,box.y},
                Vector2{std::nextafter(box.x+box.width,box.x),std::nextafter(box.y+box.height,box.y)},
                Vector2{box.x+box.width,box.y},Vector2{box.x,box.y+box.height},
                Vector2{std::nextafter(box.x,-INFINITY),box.y},Vector2{box.x,std::nextafter(box.y,-INFINITY)}}) {
                assert(view.Covers(p) == (withoutCaption.Covers(p) || (compact && selected && box.Contains(p))));
                assert(view.Hit(p).action == Action::None);
            }
        }
    }
    std::cout << "PASS: conditional selected/goal panels, freed HUD regions, selected-tool caption consumption\n";
}

void TestHotbarVisibilityAcrossCropPopup() {
    for (bool enabled : {false,true}) {
        View view;
        for (int cycle = 0; cycle < 2; ++cycle) {
            // BuildView starts fresh while the crop pie owns selection input.
            view = {};
            FarmHUDViewData state;
            state.selectedTileValid = true;
            state.freeFarming = false;
            assert(!BuildFieldHeader(view, state, true, std::nullopt, true));
            assert(!view.hotbarVisible && !view.modal);
            AssertPanelBounds(view,HUDLayout::tools,false);
            for (int y = 620; y < 696; ++y) for (int x = 380; x < 900; ++x) {
                const Vector2 point{static_cast<float>(x),static_cast<float>(y)};
                assert(!view.Covers(point) && view.Hit(point).action == Action::None);
            }
            // At the maximum allowed popup center (640,500), the down/Pumpkin
            // panel spans (553,578)-(727,704), through the old toolbar area.
            for (const auto point : {Vector2{640,578},Vector2{640,620},Vector2{640,650},Vector2{640,703}})
                assert(!view.Covers(point) && view.Hit(point).action == Action::None);
            assert(view.Covers(Center(HUDLayout::selected)) && view.Covers(Center(HUDLayout::goal)));
            assert(view.Hit(Center(HUDLayout::UtilitySlot(5))).action == Action::Menu);
            assert(!view.Covers({640,590}));

            for (bool picker : {false, true}) for (bool valid : {false, true}) {
                View preview;
                assert(!BuildFieldHeader(preview, state, false, valid, picker));
                assert(!preview.selectedTile && !preview.goalVisible && !preview.hotbarVisible);
                assert(preview.Covers({1080, 550}) && preview.Hit({1080, 550}).action ==
                       (valid ? Action::Confirm : Action::None));
                assert(preview.Hit({1080, 605}).action == Action::Cancel);
            }
            view = {};
            assert(BuildFieldHeader(view, state, true, std::nullopt, false));
            state.currentToolIndex = 0;
            BuildHotbarView(view,state,enabled);
            assert(view.hotbarVisible && view.count == 8);
            for (const auto point : {Vector2{380,620},Vector2{452,650},Vector2{899,695}})
                assert(view.Covers(point) && view.Hit(point).action == Action::None);
            assert(!view.Covers({900,620}) && !view.Covers({380,696}));
            const auto tool = view.Hit(Center(HUDLayout::ToolSlot(0)));
            assert(tool.action == (enabled ? Action::Tool : Action::None));
            if (enabled) assert(tool.argument == 0);
            assert(view.Covers({640,590}) && view.Hit({640,590}).action == Action::None);
        }
    }
    std::cout << "PASS: hidden hotbar frees crop-popup bottom area; rebuilding restores controls and caption\n";
}

void TestComposedHUD() {
    for (int pestCount = 0; pestCount <= 3; ++pestCount)
    for (bool selected : {false,true}) for (bool goal : {false,true}) for (bool feedback : {false,true})
    for (bool enabled : {false,true}) for (bool player : {false,true}) {
        View view;
        view.compactHUD = true; view.selectedTile = selected; view.goalVisible = goal;
        FarmHUDViewData state;
        state.currentToolIndex = 0;
        state.selectedSeedCrop = farm::CropType::Carrot;
        BuildHotbarView(view,state,enabled);
        BuildPlayQuickView(view,false,enabled,enabled);
        BuildCameraView(view,true,player);
        BuildWaterGuidanceView(view,{selected,false,farm::FarmWaterStatus::Available,FarmWaterAdvice::Water},enabled,true);
        BuildPlayCropStatusView(view,feedback,3,farm::CropType::Pumpkin,nullptr);
        FarmToolActionResult evaluation; evaluation.status = FarmToolActionStatus::Applied;
        BuildFieldActionView(view,evaluation,false,!enabled);
        view.IconButton(Label::Menu,HUDIcon::Menu,HUDLayout::UtilitySlot(5),{Action::Menu});
        view.IconButton(Label::ShopTitle,HUDIcon::Shop,HUDLayout::UtilitySlot(0),{Action::OpenSeedShop},enabled);
        view.IconButton(Label::HarvestDisplay,HUDIcon::Inventory,HUDLayout::UtilitySlot(1),{Action::HarvestDisplay},enabled);
        if (enabled) {
            if (pestCount > 0) BuildPestView(view, 5, selected, feedback, pestCount, true);
            else BuildFarmNextGoalView(view,{FarmNextGoalKind::ProtectAndReserve,-1,30},true);
        }
        AssertItemsDoNotOverlap(view);
        assert(!view.Covers({140,160}) && !view.Covers({140,212}));
        std::size_t panelsUsed = 3+(selected ? 1 : 0); // Hotbar, field actions, one caption, optional water guidance.
        panelsUsed += (view.shortGoal ? 1 : 0) + (view.shortGoalDetail ? 1 : 0);
        std::size_t iconsUsed = 0, digitsUsed = 0;
        for (std::size_t i = 0; i < view.count; ++i) {
            const auto& item = view.items[i];
            AssertReadable(item);
            AssertHalfOpenControl(item);
            if (IsValidIcon(item.icon)) {
                ++iconsUsed;
                panelsUsed += 2+(item.value.empty() ? 0 : 1);
            } else if (item.request.action != Action::None) ++panelsUsed;
            digitsUsed += item.value.size();
        }
        assert(panelsUsed <= 84 && iconsUsed <= 40 && digitsUsed <= 160);
        const std::array panels{HUDLayout::status,HUDLayout::economy,HUDLayout::tools,HUDLayout::selected,
            HUDLayout::goal,HUDLayout::waterGuidance,HUDLayout::fieldActions,View::kFeedbackPanel};
        const std::array active{true,true,view.hotbarVisible,selected,goal,selected,true,feedback};
        const auto frame = farm::kFarmOverviewFrame;
        const Rect safe{frame.left*1280,frame.top*720,(frame.right-frame.left)*1280,(frame.bottom-frame.top)*720};
        if (view.shortGoal) {
            assert(view.Covers(Center(HUDLayout::shortGoal)) && view.Hit(Center(HUDLayout::shortGoal)).action == Action::HarvestInventory);
            for (const auto panel : panels) {
                assert(Separated(HUDLayout::shortGoal,panel));
                assert(Separated(HUDLayout::shortGoalDetail,panel));
            }
            assert(Separated(safe,HUDLayout::shortGoal) && Separated(safe,HUDLayout::shortGoalDetail));
        }
        for (std::size_t i = 0; i < panels.size(); ++i)
            for (std::size_t j = i+1; j < panels.size(); ++j) assert(Separated(panels[i],panels[j]));
        for (const auto panel : panels) assert(Separated(safe,panel));
        for (std::size_t i = 0; i < view.count; ++i) for (std::size_t j = 0; j < panels.size(); ++j) {
            if (!active[j]) continue;
            const auto panel = panels[j];
            const auto r = view.items[i].rect;
            const bool contained = r.x >= panel.x && r.y >= panel.y &&
                r.x+r.width <= panel.x+panel.width && r.y+r.height <= panel.y+panel.height;
            assert(contained || Separated(r,panel));
        }
        for (const auto freed : {Vector2{300,140},Vector2{900,200},Vector2{500,550},Vector2{1100,550}})
            assert(!view.Covers(freed));
    }
    std::cout << "PASS: composed HUD controls and panel non-overlap across visibility/enabled states\n";
}

void TestCaptionLayout() {
    for (auto kind : {FarmNextGoalKind::Reserve,FarmNextGoalKind::Reserved,FarmNextGoalKind::Submit}) {
        View field;
        BuildFarmNextGoalView(field,{kind,-1,10},false);
        auto link=field.Hit(Center(HUDLayout::shortGoal));
        assert(link.action==Action::ContestPreview && link.argument==1);
    }
    View view;
    FarmHUDViewData state;
    BuildHotbarView(view,state,true);
    BuildCameraView(view,false,true);
    BuildPlayQuickView(view,false,true);
    BuildWaterGuidanceView(view,{true,false,farm::FarmWaterStatus::Available,FarmWaterAdvice::Water},true,true);
    BuildFieldActionView(view,{},false,false);
    view.IconButton(Label::Menu,HUDIcon::Menu,HUDLayout::UtilitySlot(5),{Action::Menu});
    view.IconButton(Label::ShopTitle,HUDIcon::Shop,HUDLayout::UtilitySlot(0),{Action::OpenSeedShop});
    view.IconButton(Label::HarvestDisplay,HUDIcon::Inventory,HUDLayout::UtilitySlot(1),{Action::HarvestDisplay});
    for (std::size_t i = 0; i < view.count; ++i) {
        const auto& item = view.items[i];
        if (!IsValidIcon(item.icon)) continue;
        const auto caption = IconCaptionRect(item);
        assert(caption.width > 0 && caption.height > 0);
        assert(caption.x >= 0 && caption.y >= 0 && caption.x+caption.width <= 1280 && caption.y+caption.height <= 720);
        for (std::size_t j = 0; j < view.count; ++j) {
            if (!Separated(caption,view.items[j].rect))
                std::cerr << "Caption for label " << static_cast<int>(item.label)
                    << " overlaps label " << static_cast<int>(view.items[j].label) << " at "
                    << caption.x << ',' << caption.y << " size " << caption.width << 'x' << caption.height << '\n';
            layoutValid &= Separated(caption,view.items[j].rect);
        }
        if (item.request.action == Action::Tool || item.request.action == Action::Crop) {
            if (!Separated(caption,HUDLayout::tools))
                std::cerr << "Hotbar caption overlaps tools panel: bottom=" << caption.y+caption.height
                    << ", panel top=" << HUDLayout::tools.y << '\n';
            layoutValid &= Separated(caption,HUDLayout::tools);
        }
    }
}
}

#include "farm/ui/FarmWeatherView.h"
int main() {
    {
        constexpr auto board=MenuLayout::Board(false);
        constexpr auto bodyRight=MenuLayout::Cell(1,0);
        static_assert(MenuLayout::Tab(0).x==MenuLayout::details.x && MenuLayout::Cell(0,0).x==MenuLayout::details.x);
        static_assert(MenuLayout::resume.x+MenuLayout::resume.width==bodyRight.x+bodyRight.width);
        static_assert(MenuLayout::guide.y==MenuLayout::resume.y && MenuLayout::guide.height==MenuLayout::details.height);
        static_assert(MenuLayout::resume.y+MenuLayout::resume.height+16 <= board.y+board.height);
        constexpr auto row=SeedShopLayout::ReceiptRow(218);
        constexpr auto plus=SeedShopLayout::QuantityButton(1);
        static_assert(row.x-SeedShopLayout::shopReceipt.x==kFrameTextInset && row.x+row.width==plus.x+plus.width);
        FarmContestPresentationSystem::Frame result{};
        result.comparison.valid=result.comparison.staged=result.comparison.passed=true;
        const auto review=FarmContestStageLayout::kResultReviewButton;
        assert(review.y+review.height+kFrameTextInset<=FarmContestStageLayout::kResultPanelTop+FarmContestStageLayout::ResultPanelHeight(result));
    }
    {
        constexpr Rect slot{40,50,200,36};
        for (Vector2 natural : {Vector2{32,24},Vector2{400,38},Vector2{86,88}}) {
            const auto fit=FitText(slot,natural,TextAlign::Center);
            assert(std::abs(Center(fit).x-Center(slot).x)<.001f && std::abs(Center(fit).y-Center(slot).y)<.001f);
            assert(fit.width<=slot.width-20 && fit.height<=slot.height);
            assert(FitText(slot,natural,TextAlign::Left).x==slot.x+10);
        }
        assert(FitText({0,0,16,40},{50,24},TextAlign::Center).width==0);
    }
    {
        using namespace farm::presentation;
        constexpr std::array overlay{Screen::FirstPerson, Screen::Guide, Screen::Lesson, Screen::Gap, Screen::Audio,
                                     Screen::Exhibition, Screen::Experience, Screen::Contest};
        for (unsigned bits = 0; bits < 4096; ++bits) {
            const auto on = [bits](unsigned i) { return (bits & (1u << i)) != 0; };
            const ScreenAccess a{on(0),on(1),on(2),on(3),on(4),on(5),on(6),on(7),on(8),on(9),on(10),on(11)};
            auto expected = a.blockingProgress ? Screen::Progress : a.shopOpen && a.shopAllowed ? Screen::Shop : Screen::Base;
            for (int i = 7; i >= 0; --i) if (on(i)) expected = overlay[i];
            const auto result = ChooseScreen(a);
            assert(result.screen == expected);
            assert(result.frameBriefing == (expected == Screen::Progress && a.briefing));
            assert(result.closeShop == (a.shopOpen && (expected == Screen::Progress || expected == Screen::Base)));
        }
        constexpr int hi = (std::numeric_limits<int>::max)(), lo = (std::numeric_limits<int>::min)();
        static_assert(ListIndex(hi, 0, 1) == 0 && ListIndex(hi, 3, -1) == 1 && ListIndex(lo, 3, -1) == 0);
        static_assert(ListIndex(hi, (std::numeric_limits<std::size_t>::max)(), hi) == hi);
        static_assert(HarvestInventoryViewState::PageCount(0) == 1 && HarvestInventoryViewState::PageCount(3) == 2);
        std::cout << "PASS: 4096 screen priority and transition-effect combinations, empty/shrinking cursor bounds\n";
    }
    using Crop = farm::CropType;
    for (Crop invalid : {Crop::None, static_cast<Crop>(-1), static_cast<Crop>(999)}) {
        assert(CropLabel(invalid) == Label::NoCrop && ContestReservationLabel(invalid) == Label::ContestNone);
    }
    assert(CropLabel(Crop::TestCrop) == Label::Turnip && ContestReservationLabel(Crop::TestCrop) == Label::ContestTurnip);
    assert(CropLabel(Crop::Carrot) == Label::Carrot && ContestReservationLabel(Crop::Carrot) == Label::ContestCarrot);
    assert(CropLabel(Crop::Tomato) == Label::Tomato && ContestReservationLabel(Crop::Tomato) == Label::ContestTomato);
    assert(CropLabel(Crop::Pumpkin) == Label::Pumpkin && ContestReservationLabel(Crop::Pumpkin) == Label::ContestPumpkin);
    for (auto phase : {FarmWeatherSystem::Phase::Clear, FarmWeatherSystem::Phase::Rain,
                       FarmWeatherSystem::Phase::ForecastRain}) {
        farmui::View v{};
        v.feedback=true;
        farmui::BuildWeatherView(v,{phase});
        assert(v.count==0);
        v.feedback=false;
        farmui::BuildWeatherView(v,{phase});
        assert(v.count==1);
    }
    {
        using N=farm::FarmProgressLessons::Note;
        for (int page=0;page<kMenuPageCount;++page) for (N n:{N::None,N::Rank,N::Expansion,N::Tomato,N::Pumpkin,N::BothCrops}) {
            MenuOverviewState s{}; s.page=page; s.news=n; s.generation=79;
            View v{}; BuildMenuShell(v,page,false,false,false,Label::Ready); BuildMenuOverview(v,s);
            AssertItemsDoNotOverlap(v);
            const auto hit=v.Hit({1018,149});
            const bool visible=page<2 && n!=N::None;
            assert((hit.action==Action::DismissFarmNews)==visible);
            if (visible) assert(hit.argument==static_cast<int>(n) && hit.farmGeneration==s.generation);
            assert(v.Hit(Center(MenuLayout::resume)).action==Action::Close);
            for (std::size_t i=0;i<v.count;++i) AssertReadable(v.items[i]);
        }
    }
    {
        View menu; BuildMenuShell(menu,8,false,false,false,Label::ContestChanged);
        const auto& status=menu.items[menu.count-1];
        assert(status.label==Label::ContestChanged && status.rect.y>=MenuLayout::resume.y+MenuLayout::resume.height);
        // The menu bottom is 712; even the whole status atlas row must clear the wooden rail.
        assert(status.rect.y+status.rect.height<=698 && status.rect.height>=kLabels[static_cast<std::size_t>(status.label)].height);
        AssertItemsDoNotOverlap(menu);
    }
    {
        using namespace fieldsign;
        static_assert(Button(60,60,true,true).y==kSlotSelected.y);
        static_assert(Button(60,60,false,true).y==kSlotFocus.y);
        static_assert(Button(450,48,false,false).x==kWideNormal.x);
        static_assert(Info(1280,72).x==kStrip.x && Info(216,56).x==kInfo.x);
        for (Region uv : {kBoard,kInfo,kStrip,kFill,kSlotNormal,kSlotFocus,kSlotSelected,
                kSignNormal,kSignFocus,kSignSelected,kWideNormal,kWideFocus,kWideSelected})
            assert(uv.w>0 && uv.h>0 && uv.x>=0 && uv.y>=0 && uv.x+uv.w<1024 && uv.y+uv.h<512);
    }
    {
        static_assert(!ValidGuideTab(-1) && !ValidGuideTab(4));
        static_assert(StepGuideTab(GuideDevice::Mouse,-1)==GuideDevice::Pad);
        static_assert(StepGuideTab(GuideDevice::Pad,1)==GuideDevice::Mouse);
        for (int mode=0; ValidGuideTab(mode); ++mode) {
            View guide; BuildControlGuide(guide,static_cast<GuideDevice>(mode));
            AssertItemsDoNotOverlap(guide);
            assert(guide.modal && guide.controlGuide && !guide.hotbarVisible && guide.Covers({0,0}) && guide.count<View::kCapacity);
            int tabs=0, selected=0, close=0;
            for (std::size_t i=0; i<guide.count; ++i) {
                const auto& item=guide.items[i];
                const auto board=GuideLayout::board;
                assert(item.rect.x>=board.x && item.rect.y>=board.y && item.rect.x+item.rect.width<=board.x+board.width &&
                    item.rect.y+item.rect.height<=board.y+board.height);
                AssertReadable(item); AssertHalfOpenControl(item);
                const auto hit=guide.Hit(Center(item.rect));
                if (hit.action==Action::GuideTab) {
                    ++tabs; selected+=item.selected;
                    assert(ValidGuideTab(hit.argument) && item.selected==(hit.argument==mode));
                    assert(item.rect.x==GuideLayout::tab(0).x && item.rect.y==GuideLayout::tab(hit.argument).y);
                    if (hit.argument>0) assert(item.rect.y>GuideLayout::tab(hit.argument-1).y);
                    AssertReadable({item.label,GuideLayout::signText(item.rect,false)});
                } else if (hit.action==Action::GuideClose) ++close;
                else assert(hit.action==Action::None);
            }
            assert(tabs==4 && selected==1 && close==1);
        }
        View field; BuildFieldGuideEntry(field,false,true);
        AssertItemsDoNotOverlap(field);
        assert(field.count==3 && field.Hit({40,328}).action==Action::OpenControlGuide);
        assert(field.Hit({40,224}).action==Action::EnterTour);
        assert(Separated(GuideLayout::fieldTour,kFungicideActionRow));
        assert(field.Hit({40,272}).action==Action::FieldDetails && !field.Covers({250,272}) && !field.Covers({40,302}));
        for (std::size_t i=0;i<field.count;++i) {
            const auto& item=field.items[i];
            AssertHalfOpenControl(item);
            const Rect text=GuideLayout::signText(item.rect,true);
            assert(Separated(text,GuideLayout::keycap(item.rect)));
            AssertReadable({item.label,text});
        }
        View detail; BuildFieldGuideEntry(detail,true,false);
        assert(detail.Hit({40,224}).action==Action::None);
        assert(detail.count==1 && !detail.Covers({40,328}));
        AssertReadable({detail.items[0].label,GuideLayout::signText(detail.items[0].rect,true)});
        View bar; BuildHotbarView(bar,{},true);
        for (std::size_t i=0; i<bar.count; ++i) {
            auto& slot=bar.items[i];
            assert(HoverCaption(slot)!=slot.label);
            AssertReadable({HoverCaption(slot),IconCaptionRect(HoverCaption(slot))});
            slot.enabled=false;
            assert(HoverCaption(slot)==slot.label);
        }
    }
    {
        for (bool valid : {true,false}) for (int field : {0,1,2,3}) {
            TerrainViewState state;
            state.preview = state.forecastAvailable = true;
            state.canConfirm = valid;
            state.forecastCounts = field == 0 ? farm::FarmIrrigationForecast::Counts{} :
                farm::FarmIrrigationForecast::Counts{640,320,320};
            if (field >= 2) state.inspected = {100,42};
            state.inspectedClosed = field == 3;
            View v{}; BuildTerrainView(v,state);
            AssertItemsDoNotOverlap(v);
            for (std::size_t i=0; i<v.count; ++i) AssertReadable(v.items[i]);
            assert(v.irrigationForecast == valid);
            assert(!v.Covers({620,320}) && v.Hit({350,660}).action == Action::Cancel);
            assert((v.Hit({50,660}).action == Action::Confirm) == valid);
            if (valid) {
                const Label expected[] = {Label::ForecastEmpty,Label::ForecastHover,Label::ForecastStrength,Label::ForecastClosed};
                assert(v.items[8].label == expected[field]);
                if (field == 2) assert(v.items[8].value == "100% -> 42%");
            }
        }
    }
    {
        using P = farm::FarmCanalLessonSystem::Phase;
        using H = farm::home::Step;
        for (bool first:{true,false}) {
            View v{};
            BuildFieldShopEntry(v,true);
            BuildHomeHint(v,{H::BuySeed,6,farm::CropType::Carrot},GuideDevice::Keys,first);
            AssertItemsDoNotOverlap(v);
            for (std::size_t i=0;i<v.count;++i) AssertReadable(v.items[i]);
            assert(v.items[0].lessonOutline==first && (v.items[1].label==Label::FirstShopGoal)==first);
            assert(v.Hit(Center(v.items[0].rect)).action==Action::OpenSeedShop);
        }
        for (H home:{H::Source,H::Bank,H::Canal,H::Till,H::Ready,H::BuySeed,H::Sow}) {
            View v{}; BuildHomeHint(v,{home,6,farm::CropType::Tomato});
            assert(v.count==3 && !v.hotbarVisible && !v.Covers({640,360}));
            assert(v.Hit({750,49}).action==Action::HomeApply && v.Hit({1160,49}).action==Action::HomeLeave);
            if (home==H::BuySeed) assert(v.items[0].label==Label::GoalBuy && v.items[1].label==Label::HomeShop);
            if (home==H::Sow) assert(v.items[1].label==Label::HomeSowTomato);
        }
        for (P p : {P::Choose,P::Preview,P::Flowing,P::Reached}) for (bool first : {true,false})
        for (bool valid : {true,false}) {
            View v{};
            BuildCanalLessonView(v,{p,first,!valid,valid,.08f,.12f});
            AssertItemsDoNotOverlap(v);
            for (std::size_t i=0; i<v.count; ++i) AssertReadable(v.items[i]);
            assert(!v.Covers({640,320}) && v.Hit({950,650}).action == Action::LessonExit);
            if (p == P::Preview) {
                assert((v.Hit({120,650}).action == Action::LessonConnect) == valid);
                assert(v.Hit({450,650}).action == Action::LessonUndo);
            }
        }
        for (auto device : {GuideDevice::Mouse,GuideDevice::Keys,GuideDevice::Pad}) {
            farm::FarmCanalLessonSystem::Frame f{P::Preview,false,false,false,.08f,.08f};
            f.extension=true;
            View preview{}; BuildCanalLessonView(preview,f,device);
            assert(preview.items[2].label==Label::CanalExtendHint && preview.Hit({120,650}).action==Action::LessonConnect);
            f.phase=P::Reached; f.observingIntake=true;
            for (int stage=0;stage<3;++stage) {
                f.intakeOpen=stage!=0; f.received=stage==2 ? .01f : 0.f;
                View gate{}; BuildCanalLessonView(gate,f,device);
                assert(gate.items[2].label==(stage==0 ? Label::CanalClosedSoil : stage==1 ? Label::CanalOpenWaiting : Label::CanalResumed));
                assert(gate.Hit({450,650}).action==Action::LessonIntake && gate.Hit({950,650}).action==Action::LessonExit);
                AssertItemsDoNotOverlap(gate);
                for (std::size_t i=0;i<gate.count;++i) AssertReadable(gate.items[i]);
            }
        }
        FarmHUDViewData day{}; day.day = 1; day.contestSeason = true;
        using W = farm::FarmCanalLessonSystem::FieldStep;
        for (auto device : {GuideDevice::Mouse,GuideDevice::Keys,GuideDevice::Pad})
        for (auto work : {W::Till,W::Sow,W::Water,W::Pick,W::Done}) {
            View v{}; BuildCanalLessonView(v,{P::Reached,true,false,false,.08f,.12f,work,FarmTool::Hoe},device);
            const auto expected=device==GuideDevice::Mouse ? Label::PracticeInputs :
                device==GuideDevice::Keys ? Label::PracticeKeys : Label::PracticePad;
            if (work!=W::Done) assert(v.items[2].label==expected);
            View wrong{}; BuildCanalLessonView(wrong,{P::Reached,true,true,false,.08f,.12f,work,FarmTool::Hoe},device);
            assert(wrong.items[1].label==v.items[1].label);
            if (work!=W::Done) assert(wrong.items[0].label==Label::PracticeMiss);
            AssertItemsDoNotOverlap(v);
            for (std::size_t i=0;i<v.count;++i) AssertReadable(v.items[i]);
            assert(!v.Covers({640,360}) && v.Covers({20,516}));
            assert(v.Hit({960,650}).action==Action::LessonExit);
            for (int i=0;i<4;++i) {
                auto r=v.Hit({110.f+205*i,652});
                assert(work==W::Done ? r.action==Action::None : r.action==Action::LessonEquip && r.argument==i);
            }
        }
        for (bool offer : {true,false}) {
            View v{}; BuildPlayFlowView(v,FarmPlayFlow::Phase::Briefing,day,true,true,offer);
            int scope=0;
            for(std::size_t i=0;i<v.count;++i) scope+=v.items[i].label==Label::PracticeDeviceScope;
            assert(scope==static_cast<int>(offer));
            assert(v.Hit({100,650}).action == (offer ? Action::LessonStart : Action::FlowContinue));
            assert(v.Hit({640,650}).action == (offer ? Action::HoePracticeStart : Action::None));
            assert(v.Hit({900,650}).action == (offer ? Action::FlowContinue : Action::None));
            AssertItemsDoNotOverlap(v);
        }
        View trial{};
        BuildPlayFlowView(trial,FarmPlayFlow::Phase::Briefing,day,true,true,true,true);
        assert(trial.Hit({100,650}).action==Action::FlowContinue && trial.Hit({900,650}).action==Action::LessonStart);
        AssertItemsDoNotOverlap(trial);
        for(std::size_t i=0;i<trial.count;++i) AssertReadable(trial.items[i]);
    }
    {
        auto check = [](const View& view) {
            for (std::size_t i=0; i<view.count; ++i) {
                const auto action = view.items[i].request.action;
                assert(view.items[i].label != Label::Experience && action != Action::ChangePlayMode);
            }
        };
        FarmHUDViewData data{};
        data.day=1; data.contestSeason=true;
        View entry{};
        BuildPlayFlowView(entry,FarmPlayFlow::Phase::Briefing,data,true,true);
        check(entry); AssertItemsDoNotOverlap(entry);
        assert(entry.Hit({90,650}).action==Action::FlowContinue);
        assert(entry.Hit({750,650}).action==Action::None);
        for (bool missed : {false,true}) {
            View guide{}; BuildLiveGapView(guide,missed);
            AssertItemsDoNotOverlap(guide);
            for (std::size_t i=0;i<guide.count;++i) AssertReadable(guide.items[i]);
            assert(!guide.Covers({640,320}) && guide.Hit({120,652}).action==Action::GapDig);
            assert(guide.Hit({1000,652}).action==Action::GapSkip);
        }
        for (int page=0;page<kMenuPageCount;++page) {
            View menu{}; MenuOverviewState state{};
            state.page=page; state.mainGameOnly=true;
            BuildMenuOverview(menu,state); check(menu);
            View normal{};
            state.mainGameOnly=false; BuildMenuOverview(normal,state);
            for (std::size_t i=0;i<normal.count;++i) assert(normal.items[i].label!=Label::Experience);
            if (page==0) assert(normal.Hit({820,580}).action==Action::HoePracticeStart);
        }
        View prompt{};
        BuildFarmNextGoalView(prompt,{FarmNextGoalKind::BuySeed},false,true);
        assert(prompt.count==1 && prompt.items[0].label==Label::MainBuy);
        View stored{};
        BuildFarmNextGoalView(stored,{FarmNextGoalKind::StoredHarvest},false,true);
        assert(stored.count==1 && stored.Hit({730,49}).action==Action::HarvestInventory);
        View::BedMark dial{};
        {
            View v{};
            v.fieldWheelHint=WheelHint::Tools;
            const Vector2 p{540,400};
            auto before=PlaceFieldWheelHint(v,p,160);
            assert(before.width>0);
            auto& focus=v.bedMarks[v.bedMarkCount++];
            focus.focusMeter=true;
            focus.rect={before.x+5,before.y+2,25,25};
            const auto after=PlaceFieldWheelHint(v,p,160);
            assert(after.width>0 && (before.x!=after.x || before.y!=after.y));
            assert(!v.Covers({focus.rect.x+10,focus.rect.y+10}));
            BuildPestView(v,4,false,true);
            BuildFungicideView(v,FarmFungicideSystem::Status::Sick,1,0.f,4,true);
            assert(v.count==2 && v.items[0].label==Label::PestWarning && v.items[1].label==Label::FungicideSick);
            const auto& pest=v.items[0].rect;
            assert(v.Hit({pest.x+8,pest.y+8}).action==Action::PestFocus);
            assert(v.Covers({32,414}) && v.Hit({32,414}).action==Action::None); // Prevention cannot cure.
            assert(v.bedMarkCount==1 && !v.Covers({focus.rect.x+10,focus.rect.y+10}));
        }
        for(int percent=0;percent<=100;++percent) {
            dial.moisture=percent/100.f; assert(dial.Percent()==percent);
            for(bool red:{false,true}) {
                const auto uv=MoistureDialUV(dial.Percent(),red);
                assert(uv.x>=0 && uv.x+uv.width<=kAtlasWidth && uv.y>=kAsciiY);
            }
        }
        dial.moisture=std::numeric_limits<float>::quiet_NaN(); assert(dial.Percent()==0);
        dial.moisture=-1; assert(dial.Percent()==0); dial.moisture=2; assert(dial.Percent()==100);
        for (const auto kind : {FarmNextGoalKind::CheckWater,FarmNextGoalKind::Water,FarmNextGoalKind::Grow,
                                FarmNextGoalKind::Harvest,FarmNextGoalKind::StopIrrigation}) {
            View bed{};
            bed.bedMarks[bed.bedMarkCount++] = {{560,420,25,25},HUDIcon::WaterDrop};
            BuildFarmNextGoalView(bed,{kind},false,true,Label::BedCanal);
            assert(bed.count==1 && !bed.Covers({570,430}) && bed.Hit({570,430}).action==Action::None);
            assert(bed.items[0].label==(kind==FarmNextGoalKind::Harvest ? Label::MainHarvest :
                kind==FarmNextGoalKind::StopIrrigation ? Label::GoalStopIrrigation : Label::BedCanal));
        }
        for (auto kind : {FarmNextGoalKind::Harvest,FarmNextGoalKind::InventoryFull}) {
            View bed{};
            if (kind==FarmNextGoalKind::Harvest) bed.bedMarks[bed.bedMarkCount++]={{560,420,25,25},HUDIcon::HarvestBasket};
            BuildFarmNextGoalView(bed,{kind},false,true,Label::BedRipe);
            assert(bed.count==1 && bed.items[0].label==(kind==FarmNextGoalKind::Harvest ? Label::BedRipe : Label::GoalFull));
            assert(!bed.Covers({570,430}) && bed.Hit({570,430}).action==Action::None);
        }
    }
    {
        std::ifstream atlas("project/Resources/ui/farm_runtime_menu.png", std::ios::binary);
        assert(MatchesRuntimeAtlas(atlas));
        atlas.clear();
        atlas.seekg(0);
        const std::string bytes((std::istreambuf_iterator<char>(atlas)), {});
        std::string changed = bytes;
        changed[changed.size() / 2] ^= 1;
        std::istringstream wrong(changed), truncated(bytes.substr(0, bytes.size() - 1));
        std::istringstream extra(bytes + "x"), empty;
        std::ifstream missing("generated/codex_checks/nonexistent_atlas_for_test.png");
        assert(!MatchesRuntimeAtlas(wrong));
        assert(!MatchesRuntimeAtlas(truncated));
        assert(!MatchesRuntimeAtlas(extra));
        assert(!MatchesRuntimeAtlas(empty));
        assert(!MatchesRuntimeAtlas(missing));
        std::istringstream failed(bytes);
        failed.setstate(std::ios::badbit);
        assert(!MatchesRuntimeAtlas(failed));
        std::cout << "Atlas contract: valid / changed / truncated / extra / empty / missing / I/O error PASS\n";
    }
    for (int selected = 0; selected < FarmExperienceSystem::kCount; ++selected)
    for (bool confirming : {false,true}) for (bool failed : {false,true}) {
        View experience;
        BuildExperienceView(experience, selected, confirming, failed);
        assert(experience.modal && experience.menuShell && experience.count < View::kCapacity);
        AssertItemsDoNotOverlap(experience);
        const auto occurrences = [&](Label label) {
            int count = 0;
            for (std::size_t i = 0; i < experience.count; ++i)
                if (experience.items[i].label == label) ++count;
            return count;
        };
        assert(occurrences(Label::ExperienceIntroduction) == (confirming ? 0 : 1));
        for (int topic = 0; topic < FarmExperienceSystem::kCount; ++topic) {
            const int expected = !confirming && topic == selected ? 1 : 0;
            assert(occurrences(kExperienceGoals[topic]) == expected);
            assert(occurrences(kExperienceFirstSteps[topic]) == expected);
            assert(occurrences(kExperienceObservations[topic]) == expected);
        }
        if (!confirming) {
            assert(experience.Hit({800, 520}).action == Action::ExperienceBegin);
            for (int row = 0; row < FarmExperienceSystem::kPageSize; ++row) {
                const auto hit = experience.Hit({300, 250.0f + row * 78});
                assert(hit.action == Action::ExperienceSelect);
                assert(hit.argument == selected / FarmExperienceSystem::kPageSize * FarmExperienceSystem::kPageSize + row);
            }
        }
        for (std::size_t i = 0; i < experience.count; ++i) {
            const auto& item = experience.items[i];
            assert(item.rect.x >= 0 && item.rect.y >= 0 && item.rect.x + item.rect.width <= 1280 && item.rect.y + item.rect.height <= 720);
            AssertReadable(item); AssertHalfOpenControl(item);
            if (confirming && item.enabled && item.request.action != Action::None)
                assert(item.request.action == Action::ExperienceConfirm || item.request.action == Action::ExperienceCancel);
        }
    }
    for (int invalid : {-1, FarmExperienceSystem::kCount, (std::numeric_limits<int>::max)()}) {
        View experience;
        BuildExperienceView(experience, invalid, false, false);
        assert(experience.count == 0 && !experience.modal);
    }
    for (int reason = 0; reason <= static_cast<int>(FarmTimeAdvanceSystem::StopReason::PestWarning); ++reason) {
        for (const bool active : {false, true}) {
            View timeView;
            FarmTimeAdvanceControlSystem::View state{};
            state.held = true;
            state.status.active = active;
            state.status.reason = static_cast<FarmTimeAdvanceSystem::StopReason>(reason);
            state.status.tileIndex = 3;
            BuildPlayQuickView(timeView, true, true);
            BuildTimeAdvanceControl(timeView, state, true);
            BuildTimeAdvanceStatus(timeView, state);
            for (std::size_t i = 0; i < timeView.count; ++i) {
                AssertReadable(timeView.items[i]);
                for (std::size_t j = i+1; j < timeView.count; ++j)
                    assert(Separated(timeView.items[i].rect, timeView.items[j].rect));
            }
            assert(timeView.Hit(Center(HUDLayout::UtilitySlot(4))).action == (active ? Action::TimeCancel : Action::TimeAdvance));
            assert(timeView.Hit(Center(HUDLayout::shortGoal)).action == Action::TimeFocus);
        }
    }
    for (int page=0;page<kMenuPageCount;++page) {
        for (int flags=0;flags<64;++flags) {
            MenuOverviewState state;
            state.page=page; state.unlocked=(flags&1)!=0;
            state.canSave=state.canSaveCopy=state.unlocked;
            state.dirty=(flags&2)!=0; state.documents=(flags&4) ? 3 : 0;
            state.documentIndex=state.documents ? 1 : 0;
            state.comparing=(flags&8)!=0; state.canCompare=state.unlocked&&!state.comparing;
            state.following=(flags&16)!=0; state.contestSeason=(flags&32)!=0;
            state.money=999999; state.seeds=9999; state.maximumHeight=5;
            state.compareA=123; state.compareB=-1;
            state.suppliedCanals=123; state.suppliedTiles=456;
            View menu;
            BuildMenuShell(menu,page,false,false,false,Label::Ready);
            BuildMenuOverview(menu,state);
            AssertItemsDoNotOverlap(menu);
            assert(menu.menuShell && menu.modal && menu.count<View::kCapacity);
            assert(menu.Covers({10,10}) && menu.Hit({10,10}).action==Action::None);
            for (std::size_t i=0;i<menu.count;++i) {
                AssertReadable(menu.items[i]);
                AssertHalfOpenControl(menu.items[i]);
            }
            const int first=menu.NextActionable(-1,1);
            int cursor=first, count=0;
            do {
                assert(cursor>=0 && menu.items[cursor].enabled && menu.items[cursor].request.action!=Action::None);
                cursor=menu.NextActionable(cursor,1); ++count;
                assert(count<=static_cast<int>(menu.count));
            } while(cursor!=first);
            assert(menu.NextActionable(menu.NextActionable(first,-1),1)==first);
            if (page==2) assert((menu.Hit(Center(MenuLayout::Cell(1,308))).action==Action::Load)==(state.documents>0));
        }
    }
    for (int flags=0;flags<32;++flags) {
        FarmDevelopmentSystem::View state;
        state.rank=3; state.tiles=20; state.height=4; state.sales=2147483647;
        state.remainingSales=1000;
        state.standardFarm=(flags&1)!=0; state.maximumRank=true;
        state.maximumArea=(flags&2)!=0; state.stageReady=(flags&4)!=0;
        state.salesReady=(flags&8)!=0; state.affordable=(flags&16)!=0;
        state.canExpand=state.standardFarm && !state.maximumArea && state.stageReady && state.salesReady && state.affordable;
        state.requiredSales=500; state.cost=800; state.unlockDay=11;
        state.money=2147483647; state.moneyAfter=state.money-state.cost; state.seedReserve=2147483647;
        state.quote={123,456,4,state.money,state.cost};
        View menu;
        BuildMenuShell(menu,15,false,false,false,Label::Ready);
        BuildDevelopmentView(menu,state);
        AssertItemsDoNotOverlap(menu);
        for (std::size_t i=0;i<menu.count;++i) {
            AssertReadable(menu.items[i]); AssertHalfOpenControl(menu.items[i]);
        }
        const auto hit=menu.Hit({200,510});
        assert(hit.action==(state.canExpand ? Action::ExpandFarm : Action::None));
        if (state.canExpand) assert(hit.argument==4 && hit.farmGeneration==123 && hit.inventoryGeneration==456);
        for (bool current : {false,true}) {
            View confirm; BuildMenuShell(confirm,15,false,true,false,Label::Ready);
            BuildDevelopmentConfirmation(confirm,state,current);
            AssertItemsDoNotOverlap(confirm);
            for (std::size_t i=0;i<confirm.count;++i) {
                AssertReadable(confirm.items[i]); AssertHalfOpenControl(confirm.items[i]);
            }
            assert(confirm.Hit({200,530}).action==(current ? Action::Accept : Action::None));
            assert(confirm.Hit({700,530}).action==Action::Cancel);
        }
    }
    for (int flags=0;flags<64;++flags) {
        FarmRecordBookSystem::View state;
        for (std::size_t i=0;i<state.rows.size();++i) {
            auto& r=state.rows[i]; r.crop=FarmCropRecordSystem::kCrops[i];
            r.harvested=(flags&(1<<i))!=0; r.weightKnown=r.harvested && (flags&(8<<i))!=0;
            r.quality=100; r.grams=12000;
            if (r.harvested) ++state.collected;
            else state.nextCrop=r.crop;
        }
        View menu;
        BuildMenuShell(menu,16,false,false,false,Label::Ready);
        BuildRecordBookView(menu,state);
        AssertItemsDoNotOverlap(menu);
        for (std::size_t i=0;i<menu.count;++i) {
            AssertReadable(menu.items[i]); AssertHalfOpenControl(menu.items[i]);
        }
        assert(menu.Hit({180,645}).action==Action::MenuDetails);
        assert(menu.Hit({930,645}).action==Action::Close);
    }
    for (int flags=0;flags<32;++flags) {
        FarmRepellentSystem::View state;
        state.selected=15; state.tileCount=30; state.generation=123;
        state.present=(flags&1)!=0; state.canPlace=!state.present && (flags&2)==0;
        state.canRemove=state.present && (flags&2)==0; state.pestsEnabled=(flags&4)!=0;
        for (std::size_t i=0;i<state.cells.size();++i) {
            auto& cell=state.cells[i]; cell.index=(flags&8)!=0 && i<3 ? -1 : 11+static_cast<int>(i);
            cell.kind=static_cast<FarmRepellentSystem::CellKind>(i%4);
            cell.protectedAfter=(flags&16)!=0;
        }
        View menu; BuildMenuShell(menu,17,false,false,false,Label::Ready);
        BuildRepellentView(menu,state);
        assert(menu.count<View::kCapacity);
        AssertItemsDoNotOverlap(menu);
        for (std::size_t i=0;i<menu.count;++i) { AssertReadable(menu.items[i]); AssertHalfOpenControl(menu.items[i]); }
        const auto hit=menu.Hit({700,510});
        assert(hit.action==(state.present ? (state.canRemove?Action::RepellentRemove:Action::None) :
            (state.canPlace?Action::RepellentPlace:Action::None)));
        if (hit.action!=Action::None) assert(hit.farmGeneration==123 && hit.argument==15);
        assert(menu.Hit({200,580}).argument==14 && menu.Hit({420,580}).argument==16);
        bool previousTile=false, nextTile=false;
        for (std::size_t i=0;i<menu.count;++i) {
            const auto& item=menu.items[i];
            if (item.request.action!=Action::RepellentSelect) continue;
            previousTile|=item.label==Label::PreviousTile;
            nextTile|=item.label==Label::NextTile;
            assert(item.label!=Label::Previous && item.label!=Label::Next);
        }
        assert(previousTile && nextTile);
    }
    for (int status=0;status<=static_cast<int>(FarmRecoverySystem::Status::Eligible);++status) {
        using S=FarmRecoverySystem::Status;
        FarmRecoverySystem::View state{static_cast<S>(status),12,2147483647,456,123};
        View menu; BuildMenuShell(menu,18,false,false,false,Label::RecoveryDone);
        BuildRecoveryView(menu,state);
        assert(menu.count<View::kCapacity);
        AssertItemsDoNotOverlap(menu);
        for (std::size_t i=0;i<menu.count;++i) { AssertReadable(menu.items[i]); AssertHalfOpenControl(menu.items[i]); }
        const auto hit=menu.Hit({200,490});
        const auto expected=state.CanClaim()?Action::RecoveryClaim:state.status==S::CanBuy?Action::OpenSeedShop:
            state.status==S::HarvestAvailable?Action::HarvestInventory:Action::None;
        assert(hit.action==expected);
        if (state.CanClaim()) assert(hit.argument==12 && hit.inventoryGeneration==456 && hit.farmGeneration==123);
        assert(menu.Hit({930,645}).action==Action::Close);
        View hud; BuildRecoveryPrompt(hud,state.status);
        AssertReadable(hud.items[0]);
        assert(hud.Hit(Center(HUDLayout::shortGoal)).action==Action::Recovery);
    }
    for (int page=0;page<19;++page) {
        View confirmation;
        BuildMenuShell(confirmation,page,true,true,false,Label::Failure);
        assert(confirmation.NextActionable(-1,1)==-1);
        AssertItemsDoNotOverlap(confirmation);
        for (std::size_t i=0;i<confirmation.count;++i) AssertReadable(confirmation.items[i]);
    }
    for (const int volume : {0,40,100}) {
        title::AudioSettingsFrame frame;
        frame.open=true; frame.volume.fill(volume); frame.saveFailed=true;
        View audio;
        BuildMenuAudioView(audio,frame);
        AssertItemsDoNotOverlap(audio);
        assert(audio.modal && audio.audioSettings && audio.Covers({1,1}));
        assert(audio.NextActionable(-1,1)==-1); // Shared settings System consumes these inputs.
        assert(audio.audioFrame.volume==frame.volume);
        for (std::size_t i=0;i<audio.count;++i) AssertReadable(audio.items[i]);
    }
    std::cout << "PASS: 320 menu layouts, modal shell, audio view, keyboard navigation\n";
    for (int child=0;child<5;++child) {
        View detail;
        BuildMenuShell(detail,5+child,false,false,false,Label::Ready);
        if (child==0) BuildStageGuideView(detail,{});
        else if (child==1) BuildQualityView(detail,{}, {},0,false);
        else if (child==2) BuildHarvestInventoryView(detail,{});
        else if (child==3) BuildContestJudgeView(detail,{});
        else BuildContestResultsView(detail,{},{});
        AssertItemsDoNotOverlap(detail);
        assert(detail.count<View::kCapacity);
        for (std::size_t i=0;i<detail.count;++i) AssertReadable(detail.items[i]);
    }
    std::cout << "PASS: menu shell composed with 5 existing child views\n";
    std::cout << std::unitbuf;
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    using namespace farmui;
    const auto separated = [](Rect a, Rect b) {
        return a.x+a.width<=b.x || b.x+b.width<=a.x || a.y+a.height<=b.y || b.y+b.height<=a.y;
    };
    TestIconAtlasIndices();
    TestFieldWheelHint();
    TestHotbar();
    TestCompactPanelCoverage();
    TestHotbarVisibilityAcrossCropPopup();
    TestComposedHUD();
    for (const auto grade : {FarmContestRating::Unrated,FarmContestRating::D,FarmContestRating::C,
        FarmContestRating::B,FarmContestRating::A,FarmContestRating::S}) {
        FarmContestSeasonSummary summary{};
        summary.valid=true; summary.finalized=true; summary.rating=grade;
        summary.submitted=grade==FarmContestRating::Unrated ? 0 : 3;
        summary.nextRating=grade==FarmContestRating::Unrated || grade==FarmContestRating::S ?
            FarmContestRating::Unrated : FarmContestRating::S;
        summary.pointsToNextRating=120;
        View result;
        BuildSeasonEndView(result,{},summary);
        bool found=false;
        for(std::size_t i=0;i<result.count;++i) {
            const auto& item=result.items[i];
            if(item.label==Label::SeasonRating || item.label==Label::SeasonUnrated) {
                found=true; assert(item.value==FarmContestRatingText(grade));
                assert((item.label==Label::SeasonUnrated)==(grade==FarmContestRating::Unrated));
            }
            const float space=item.value.empty() ? item.rect.width-20 : item.valueOffset-30;
            assert(space/kLabels[static_cast<std::size_t>(item.label)].width>=20.f/26.f);
            if(!item.value.empty()) assert(item.valueOffset+14*(item.value.size()-1)+24<=item.rect.width);
            for(std::size_t j=i+1;j<result.count;++j) assert(separated(item.rect,result.items[j].rect));
        }
        assert(found);
    }
    {
        FarmEconomySystem::ContestResults results{};
        View end; BuildSeasonEndView(end,results,FarmContestSeasonSystem::Evaluate(31,results));
        assert(end.modal && end.Hit({900,150}).action==Action::FlowRecords);
        assert(end.Hit({400,640}).action==Action::FlowContinue);
        assert(end.Hit({800,640}).action==Action::Restart);
        for(std::size_t i=0;i<end.count;++i) {
            const auto& a=end.items[i];
            assert(a.rect.y+a.rect.height<=688);
            for(std::size_t j=i+1;j<end.count;++j) assert(separated(a.rect,end.items[j].rect));
        }
        for(int mode : {0,1,2}) {
            View entry; FarmHUDViewData data; data.contestSeason=mode==1; data.freeFarming=mode==2;
            BuildPlayFlowView(entry,FarmPlayFlow::Phase::Briefing,data);
            assert(entry.Hit({300,660}).action==Action::FlowContinue);
            if (mode==2) assert(entry.items[0].label==Label::FreeMode);
            for(std::size_t i=0;i<entry.count;++i) {
                const auto& a=entry.items[i];
                const float space=a.value.empty() ? a.rect.width-20 : a.valueOffset-30;
                assert(space/kLabels[static_cast<std::size_t>(a.label)].width>=20.f/26.f);
                for(std::size_t j=i+1;j<entry.count;++j) assert(separated(a.rect,entry.items[j].rect));
            }
        }
    }
    for(int day : {10,20,30}) {
        View view; BuildContestDayNoticeView(view,day);
        assert(view.modal && view.count==7);
        assert(view.Hit({400,445}).action==Action::ContestDayReview);
        assert(view.Hit({800,445}).action==Action::ContestDayPrepare);
        assert(view.Hit({400,520}).action==Action::ContestDayResume);
        assert(view.Hit({400,445}).argument==day);
        assert(view.Covers({500,300}) && view.Hit({500,300}).action==Action::None);
        for(std::size_t i=0;i<view.count;++i) {
            const auto& item=view.items[i]; const auto& r=item.rect;
            assert(r.x>=150 && r.x+r.width<=1130 && r.y>=120 && r.y+r.height<=616);
            const float space=item.value.empty() ? r.width-20 : item.valueOffset-30;
            assert(space/kLabels[static_cast<std::size_t>(item.label)].width>=20.f/26.f);
            for(std::size_t j=i+1;j<view.count;++j) assert(separated(r,view.items[j].rect));
        }
    }
    for (int message=0; message<=static_cast<int>(FarmHUDFeedback::InsufficientMoney); ++message)
        for (int protectedCount : {0, 2, 2147483647})
            for (auto crop : {farm::CropType::None, farm::CropType::TestCrop, farm::CropType::Carrot})
                for (bool planted : {false, true}) {
        const bool feedback = static_cast<FarmHUDFeedback>(message) != FarmHUDFeedback::None;
        const FarmCropSizeResult size{1.5f, true};
        View view;
        BuildPlayQuickView(view, false, true);
        BuildPlayCropStatusView(view, feedback, protectedCount, crop, planted ? &size : nullptr);
        const std::size_t metrics = (planted ? 1u : 0u) + (protectedCount > 0 ? 1u : 0u) +
            (crop != farm::CropType::None ? 1u : 0u);
        assert(view.feedback == feedback && view.count == 5 + (feedback ? 0 : metrics));
        const auto panel = View::kFeedbackPanel;
        assert(panel.x>=0 && panel.y>=0 && panel.x+panel.width<=1280 && panel.y+panel.height<=720);
        for (const auto& other : View::kFarmHudPanels) assert(separated(panel, other));
        for (std::size_t i=0; i<view.count; ++i) {
            if (feedback) assert(separated(panel, view.items[i].rect));
            for (std::size_t j=i+1; j<view.count; ++j) assert(separated(view.items[i].rect,view.items[j].rect));
        }
        if (feedback) {
            assert(view.Covers({panel.x,panel.y}));
            assert(view.Covers({panel.x+panel.width-1,panel.y+panel.height-1}));
            assert(!view.Covers({panel.x+panel.width,panel.y+panel.height}));
            assert(view.Hit({panel.x+10,panel.y+10}).action==Action::None);
            assert(view.Hit({280,40}).action==Action::TerrainField);
            assert(view.Hit({350,40}).action==Action::Pause);
        }
        // Each refresh starts a new View, restoring current data rather than cached pre-toast values.
        view = {};
        BuildPlayCropStatusView(view, false, 3, farm::CropType::Carrot, &size);
        assert(!view.feedback && view.count==3);
        assert(view.items[0].label==Label::SizeForecast && view.items[0].value=="1.50x");
        assert(view.items[1].label==Label::ProtectedCropCount && view.items[1].value=="3");
        assert(view.items[2].label==Label::ContestCarrot);
    }
    for (const auto issue : {FarmContestJudgeIssue::None, FarmContestJudgeIssue::NoReservation,
        FarmContestJudgeIssue::InvalidRecord, FarmContestJudgeIssue::InvalidRules}) {
        FarmContestJudgeResult result; result.issue=issue; result.crop=farm::CropType::Carrot;
        result.recordedQuality=100; result.recordedSize=8; result.qualityPoints=60; result.sizePoints=40; result.totalPoints=100;
        View view; BuildContestJudgeView(view,result);
        assert(view.Hit({800,150}).action==Action::ContestPreview && view.Hit({800,150}).argument==1);
        assert(view.Hit({800,200}).action==Action::HarvestInventory);
        std::size_t glyphs=0;
        bool total=false;
        for (std::size_t i=0;i<view.count;++i) {
            const auto& item=view.items[i]; const auto& r=item.rect;
            total |= item.label==Label::ContestTotal;
            assert(r.x>=150 && r.x+r.width<=1130 && r.y>=120 && r.y+r.height<=616);
            const float space=item.value.empty() ? r.width-20 : item.valueOffset-30;
            assert(space/kLabels[static_cast<std::size_t>(item.label)].width>=20.f/26.f);
            if(!item.value.empty()) assert(item.valueOffset+14*(item.value.size()-1)+24<=r.width);
            glyphs+=item.value.size();
            for(std::size_t j=i+1;j<view.count;++j) {
                const auto& other=view.items[j].rect;
                assert(r.x+r.width<=other.x || other.x+other.width<=r.x || r.y+r.height<=other.y || other.y+other.height<=r.y);
            }
        }
        assert(total==result.IsValid() && glyphs<=160 && view.count+7<=View::kCapacity);
    }
    for (auto issue : {FarmContestEntryIssue::Eligible, FarmContestEntryIssue::InvalidDay,
        FarmContestEntryIssue::SeasonEnded, FarmContestEntryIssue::NoReservation, FarmContestEntryIssue::InvalidRecord,
        FarmContestEntryIssue::UnknownHarvestDay, FarmContestEntryIssue::FutureHarvestDay, FarmContestEntryIssue::OutsidePeriod}) {
        FarmContestEntryResult result; result.issue=issue; result.currentDay=2147483647;
        result.contestDay=20; result.firstHarvestDay=11; result.daysRemaining=9;
        result.harvestedDay=2147483647; result.crop=farm::CropType::Carrot;
        View view; BuildContestEntryView(view,result);
        assert(view.Hit({800,150}).action==Action::ContestPreview && view.Hit({800,150}).argument==0);
        assert(view.Hit({800,380}).action==Action::HarvestInventory);
        std::size_t glyphs=0;
        for(std::size_t i=0;i<view.count;++i) {
            const auto& item=view.items[i]; const auto& r=item.rect;
            assert(r.x>=150 && r.x+r.width<=1130 && r.y>=120 && r.y+r.height<=616);
            const float space=item.value.empty() ? r.width-20 : item.valueOffset-30;
            assert(space/kLabels[static_cast<std::size_t>(item.label)].width>=20.f/26.f);
            if(!item.value.empty()) assert(item.valueOffset+14*(item.value.size()-1)+24<=r.width);
            glyphs+=item.value.size();
            for(std::size_t j=i+1;j<view.count;++j) assert(separated(r,view.items[j].rect));
        }
        assert(glyphs<=160 && view.count+7<=View::kCapacity);
    }
    for (auto status : {FarmContestSubmissionStatus::Ready, FarmContestSubmissionStatus::NotContestDay,
        FarmContestSubmissionStatus::AlreadySubmitted, FarmContestSubmissionStatus::Ineligible}) {
        View view; FarmContestEntryResult entry;
        BuildContestEntryView(view,entry,status,{Action::SubmitContest,7,9});
        const auto hit=view.Hit({400,532});
        assert(hit.action==(status==FarmContestSubmissionStatus::Ready ? Action::SubmitContest : Action::None));
        if(status==FarmContestSubmissionStatus::Ready) assert(hit.argument==7 && hit.inventoryGeneration==9);
        assert(view.Hit({800,532}).action==Action::ContestResults);
    }
    for (int day : {0,1,10,11,20,21,30,31,2147483647}) for (bool populated : {false,true}) {
        FarmEconomySystem::ContestResults results{};
        if(populated) for(std::size_t i=0; i<results.size(); ++i) {
            auto& result=results[i]; result.contestDay=10+static_cast<int>(i)*10;
            result.harvest.quality.crop=farm::CropType::Carrot;
            result.harvest.harvestedDay=result.contestDay;
            result.harvest.quality.harvestSize={8,true}; result.qualityPoints=60; result.sizePoints=40;
        }
        const auto summary=FarmContestSeasonSystem::Evaluate(day,results);
        View view; BuildContestResultsView(view,results,summary);
        assert(view.items[0].label==(summary.finalized ? Label::ContestSeasonFinal : Label::ContestResults));
        assert(view.Hit({900,150}).action==Action::ContestPreview);
        if (!populated && day>0) {
            for(std::size_t i=0; i<3; ++i)
                assert(view.items[3+i].label==ContestEventLabel(summary.events[i]));
        }
        std::size_t glyphs=0;
        for(std::size_t i=0;i<view.count;++i) {
            const auto& item=view.items[i]; const auto& r=item.rect;
            assert(r.x>=150 && r.x+r.width<=1130 && r.y>=120 && r.y+r.height<=616);
            const float space=item.value.empty() ? r.width-20 : item.valueOffset-30;
            assert(space/kLabels[static_cast<std::size_t>(item.label)].width>=20.f/26.f);
            if(!item.value.empty()) assert(item.valueOffset+14*(item.value.size()-1)+24<=r.width);
            glyphs+=item.value.size();
            for(std::size_t j=i+1;j<view.count;++j) assert(separated(r,view.items[j].rect));
        }
        assert(glyphs<=160 && view.count+7<=View::kCapacity);
    }
    for (int day : {-1, 0, 31, 2147483647}) {
        FarmContestEntryResult result; result.currentDay=day;
        result.issue=day<1 ? FarmContestEntryIssue::InvalidDay : FarmContestEntryIssue::SeasonEnded;
        View view; BuildContestEntryView(view,result);
        assert(view.items[3].value=="--" && view.items[4].value=="--" && view.items[5].value=="--");
    }
    for (int count : {0, 1, 2, 3, 128}) for (bool unknown : {false, true}) for(int day : {0,1,10,20,30,2147483647}) {
        HarvestInventoryViewState state;
        state.records = count; state.capacity = 128; state.rowCount = (std::min)(count, state.kRows);
        state.pages = (std::max)(1, (count + state.kRows - 1) / state.kRows); state.unknownCount = unknown ? 2147483647 : 0;
        state.inventoryGeneration = 9; state.canChangeProtection = true;
        int nextId = 101;
        for (auto& row : state.rows) {
            row.id = nextId++;
            row.quality.crop = farm::CropType::Carrot; row.quality.harvestSize = {2, true};
            row.quality.score = 100; row.quality.salePrice = 2147483647; row.quantity = 2147483647;
            row.harvestedDay = day;
        }
        View view; BuildHarvestInventoryView(view, state);
        assert(view.Hit({500,550}).action==Action::ContestPreview);
        for (int i=0; i<state.rowCount; ++i) {
            const auto request = view.Hit({250.f, 300.f+i*88.f});
            assert(request.action == Action::ProtectHarvest && request.argument == 101+i && request.inventoryGeneration==9);
        }
        assert(view.count < View::kCapacity);
        assert(view.Hit({200,450}).action == Action::None);
        assert(view.Hit({800,450}).action == (state.pages > 1 ? Action::HarvestPage : Action::None));
        std::size_t glyphs = 0;
        int dateLabels = 0;
        for (std::size_t i=0; i<view.count; ++i) {
            const auto& item = view.items[i]; const auto& rect = item.rect;
            if(item.label == Label::HarvestDay || item.label == Label::HarvestDayUnknown) {
                ++dateLabels;
                assert(day > 0 ? item.value == std::to_string(day) : item.label == Label::HarvestDayUnknown);
                assert(item.request.action == Action::None);
            }
            assert(rect.x >= 150 && rect.x+rect.width <= 1130 && rect.y >= 120 && rect.y+rect.height <= 616);
            const float space = item.value.empty() ? rect.width-20 : item.valueOffset-30;
            assert(space/kLabels[static_cast<std::size_t>(item.label)].width >= 20.f/26.f);
            if (!item.value.empty()) assert(item.valueOffset + 14*(item.value.size()-1) + 24 <= rect.width);
            glyphs += item.value.size();
            for (std::size_t j=i+1; j<view.count; ++j) {
                const auto& other = view.items[j].rect;
                assert(rect.x+rect.width <= other.x || other.x+other.width <= rect.x ||
                    rect.y+rect.height <= other.y || other.y+other.height <= rect.y);
            }
        }
        assert(glyphs <= 160);
        assert(dateLabels == state.rowCount);
    }
    {
        HarvestInventoryViewState state; state.records=state.rowCount=1; state.rows[0].id=42;
        state.rows[0].saleProtected=true; state.inventoryGeneration=7;
        for (bool enabled : {false,true}) {
            state.canChangeProtection=enabled;
            View view; BuildHarvestInventoryView(view,state);
            const auto request=view.Hit({250,300});
            assert(request.action==(enabled ? Action::UnprotectHarvest : Action::None));
            if(enabled) assert(request.argument==42 && request.inventoryGeneration==7);
        }
    }
    for (bool reserved : {false,true}) for (bool eligible : {false,true}) for (bool enabled : {false,true}) {
        HarvestInventoryViewState state; state.records=state.rowCount=1; state.rows[0].id=42;
        state.rows[0].saleProtected=true; state.rows[0].canReserve=eligible; state.inventoryGeneration=77;
        state.contestReservationId=reserved ? 42 : 0; state.canChangeProtection=enabled;
        View view; BuildHarvestInventoryView(view,state);
        const auto request=view.Hit({700,300});
        const auto expected=!enabled || (!reserved && !eligible) ? Action::None :
            reserved ? Action::CancelContestReservation : Action::ReserveContestHarvest;
        assert(request.action==expected);
        if(expected!=Action::None) assert(request.argument==42 && request.inventoryGeneration==77);
        if(reserved) assert(view.Hit({250,300}).action==Action::None);
    }
    assert(CropSizeText({}) == "--");
    {
        HarvestInventoryViewState state; state.records=128; state.pages=64; state.page=63;
        state.capacity=128; state.rowCount=2; state.inventoryGeneration=99; state.canChangeProtection=true;
        state.contestReservationId=1; state.reservedCrop=farm::CropType::Carrot;
        for(int i=0; i<2; ++i) { state.rows[i].id=127+i; state.rows[i].canReserve=true; }
        View view; BuildHarvestInventoryView(view,state);
        assert(view.Hit({800,450}).action==Action::None);
        assert(view.Hit({200,450}).action==Action::HarvestPage);
        assert(view.Hit({700,300}).argument==127 && view.Hit({700,388}).argument==128);
        bool label=false;
        for(std::size_t i=0;i<view.count;++i) label |= view.items[i].label==Label::ContestCarrot;
        assert(label);
    }
    assert(CropSizeText({1.25f, true}) == "1.25x");
    assert(CropSizeText({std::numeric_limits<float>::quiet_NaN(), true}) == "--");
    for (bool harvested : {false, true}) {
        FarmCropQualityResult quality;
        quality.crop = farm::CropType::TestCrop; quality.basePrice = quality.salePrice = 120;
        quality.harvestSize = {2.f, true};
        View view; BuildQualityView(view, quality, FarmCropQualitySystem::Analyze(quality), 0, harvested);
        bool found = false;
        for (std::size_t i = 0; i < view.count; ++i) {
            if (view.items[i].label == (harvested ? Label::SizeRecorded : Label::SizeForecast)) {
                found = true; assert(view.items[i].value == "2.00x");
                const auto& bottom = QualityRadar::axisLabels[2];
                assert(bottom.y + bottom.height + 8 <= view.items[i].rect.y);
            }
        }
        assert(found);
        for (const auto& label : QualityRadar::axisLabels) {
            assert(label.width == 24 && label.height == 36);
            for (std::size_t i = 0; i < view.count; ++i) {
                const auto& item = view.items[i].rect;
                assert(label.x + label.width <= item.x || item.x + item.width <= label.x ||
                    label.y + label.height <= item.y || item.y + item.height <= label.y);
            }
        }
    }
    for (bool preview : {false,true}) for (bool allowed : {false,true}) for (bool intake : {false,true})
    for (const auto issue : {farm::FarmCanalPathIssue::None, farm::FarmCanalPathIssue::NonStraight,
        farm::FarmCanalPathIssue::BlockedTile}) for (int blocked : {-1, 639}) {
        TerrainViewState state;
        state.preview = preview; state.canConfirm = allowed;
        state.canRaise = state.canLower = state.canCanal = state.canSource = allowed;
        state.canPath = state.canUndo = state.canRedo = state.canCompost = allowed;
        state.canSetIrrigation = allowed; state.irrigationEnabled = intake;
        state.tileValues = "639 / H3 / 100 / 100";
        state.changeCount = preview ? 640 : 0;
        state.pathIssue = issue;
        state.blockedTileIndex = blocked;
        View terrain;
        BuildTerrainView(terrain, state);
        assert(terrain.terrain && !terrain.modal && terrain.count == 18);
        assert(terrain.items[1].selected == (allowed && intake));
        assert(terrain.items[2].selected == (allowed && !intake));
        assert(terrain.Hit({700,40}).action == (!preview && allowed ? Action::SetIrrigation : Action::None));
        assert(terrain.Hit({830,40}).action == (!preview && allowed ? Action::SetIrrigation : Action::None));
        if (!preview && allowed) {
            assert(terrain.Hit({700,40}).argument == 1 && terrain.Hit({830,40}).argument == 0);
        }
        const bool rejected = preview && issue != farm::FarmCanalPathIssue::None;
        const Label expectedStatus = preview && !allowed ? Label::PreviewStale :
            !preview || issue == farm::FarmCanalPathIssue::None ? state.status :
            issue == farm::FarmCanalPathIssue::BlockedTile ? Label::PathBlocked : Label::PathNonStraight;
        assert(terrain.items[0].label == expectedStatus);
        if (expectedStatus == Label::PathBlocked)
            assert(terrain.items[0].value == (blocked < 0 ? "--" : "#639"));
        else assert(terrain.items[0].value.empty());
        assert(terrain.items[14].label == (rejected && allowed ? Label::ConfirmCandidates : Label::Confirm));
        assert(terrain.items[5].value == (preview ? "640" : "0"));
        assert(terrain.Hit({50,550}).action == (!preview && allowed ? Action::Raise : Action::None));
        assert(terrain.Hit({50,660}).action == (preview && allowed ? Action::Confirm : Action::None));
        assert(terrain.Hit({350,660}).action == (preview ? Action::Cancel : Action::None));
        assert(terrain.Hit({1050,40}).action == Action::TerrainExit);
        assert(terrain.Covers({20,530}) && terrain.Covers({335,550}) && terrain.Covers({20,108}));
        assert(!terrain.Covers({640,300}) && !terrain.Covers({640,519}));
        assert(terrain.Hit({335,550}).action == Action::None);
        assert(!terrain.Covers({1264,550}) && !terrain.Covers({640,704}));
        for (std::size_t i=0; i<terrain.count; ++i) {
            const auto& item = terrain.items[i];
            assert(item.rect.x >= 16 && item.rect.x+item.rect.width <= 1264);
            assert(item.rect.y >= 16 && item.rect.y+item.rect.height <= 704);
            const auto& uv = kLabels[static_cast<std::size_t>(item.label)];
            const float space = item.value.empty() ? item.rect.width-20 : item.valueOffset-30;
            assert(space/uv.width >= 20.0f/26.0f);
            if (!item.value.empty()) assert(item.valueOffset+14*(item.value.size()-1)+24 <= item.rect.width);
            for (std::size_t j=i+1; j<terrain.count; ++j) {
                const auto& other = terrain.items[j].rect;
                assert(item.rect.x+item.rect.width <= other.x || other.x+other.width <= item.rect.x ||
                    item.rect.y+item.rect.height <= other.y || other.y+other.height <= item.rect.y);
            }
        }
        View quick;
        BuildPlayQuickView(quick, preview, allowed);
        assert(quick.Hit({280,40}).action == (allowed ? Action::TerrainField : Action::None));
        assert(quick.Hit({350,40}).action == Action::Pause);
        assert(quick.items[1].label == (preview ? Label::Play : Label::Pause));
        for (std::size_t i=0; i<quick.count; ++i) {
            const auto& rect = quick.items[i].rect;
            assert(!View::FarmHUDCovers({rect.x,rect.y}));
            assert(!View::FarmHUDCovers({rect.x+rect.width-1,rect.y+rect.height-1}));
        }
    }
    assert(kAsciiY + 128 <= 4096);
    for(int speed : {1,2,4}) {
        View rail;
        BuildFieldShopEntry(rail,true);
        BuildFieldStorageEntry(rail,true);
        BuildSpeedChoices(rail,SpeedPlacement::RightRail,true,true,static_cast<float>(speed));
        assert(rail.count==5);
        for(std::size_t i=0;i<rail.count;++i) {
            const auto& item=rail.items[i];
            const auto box=HUDLayout::UtilitySlot(static_cast<int>(i));
            const auto hit=rail.Hit({box.x+box.width/2,box.y+box.height/2});
            assert(hit.action==(i==0 ? Action::OpenSeedShop : i==1 ? Action::HarvestDisplay : Action::Speed));
            if(i>=2) assert(hit.argument==(1<<static_cast<int>(i-2)) && item.selected==(hit.argument==speed));
            assert(separated(item.rect,HUDLayout::UtilitySlot(5)));
        }
    }
    for (bool paused : {false,true}) for (bool canEdit : {false,true})
    for (bool canControlTime : {false,true})
    for (float speed : {1.0f,2.0f,4.0f,3.0f,std::numeric_limits<float>::quiet_NaN()}) {
        View quick;
        BuildPlayQuickView(quick, paused, canEdit, canControlTime, speed);
        assert(quick.count == 5);
        assert(quick.Hit({350,40}).action == (canControlTime ? Action::Pause : Action::None));
        assert(quick.Hit({280,40}).action == (canEdit ? Action::TerrainField : Action::None));
        assert(quick.items[0].icon == HUDIcon::Terrain);
        assert(quick.items[1].icon == (paused ? HUDIcon::Play : HUDIcon::Pause));
        int selected = 0;
        for (std::size_t i = 0; i < quick.count; ++i) {
            const auto& item = quick.items[i];
            AssertReadable(item);
            AssertHalfOpenControl(item);
            for (const auto& panel : View::kFarmHudPanels) assert(separated(item.rect, panel));
            for (std::size_t j=i+1; j<quick.count; ++j) assert(separated(item.rect,quick.items[j].rect));
            if (i < 2) continue;
            const int expected = i == 2 ? 1 : i == 3 ? 2 : 4;
            assert(item.request.argument == expected);
            const Vector2 center{item.rect.x+item.rect.width/2,item.rect.y+item.rect.height/2};
            const auto hit = quick.Hit(center);
            assert(hit.action == (canControlTime ? Action::Speed : Action::None));
            if (canControlTime) assert(hit.argument == expected);
            assert(quick.Covers(center));
            assert(item.selected == (canControlTime && !paused && speed == expected));
            selected += item.selected ? 1 : 0;
        }
        assert(selected == (canControlTime && !paused && (speed==1 || speed==2 || speed==4) ? 1 : 0));
        assert(!quick.Covers({650,40}) && quick.Hit({650,40}).action == Action::None);
    }
    const Rect farmSafeArea{farm::kFarmOverviewFrame.left*1280, farm::kFarmOverviewFrame.top*720,
        (farm::kFarmOverviewFrame.right-farm::kFarmOverviewFrame.left)*1280,
        (farm::kFarmOverviewFrame.bottom-farm::kFarmOverviewFrame.top)*720};
    assert(separated(farmSafeArea, View::kWaterGuidancePanel));
    assert(farmSafeArea.x >= View::kWaterGuidancePanel.x+View::kWaterGuidancePanel.width+8);
    for (const auto [seedStatus, label] : {std::pair{FarmToolActionStatus::Applied,Label::WaterAdvicePlantShort},
        {FarmToolActionStatus::NoSeed,Label::ActionNoSeed}, {FarmToolActionStatus::Locked,Label::StageLocked},
        {FarmToolActionStatus::InvalidState,Label::ActionOtherTool}}) {
        View view;
        BuildWaterGuidanceView(view,{true,false,farm::FarmWaterStatus::None,FarmWaterAdvice::Plant},true,true,seedStatus);
        assert(view.items[1].label == label);
    }
    for (bool visible : {false,true}) for (bool closed : {false,true}) for (bool editable : {false,true})
    for (bool canSetIntake : {false,true})
    for (auto supply : {farm::FarmWaterStatus::None, farm::FarmWaterStatus::Available,
        farm::FarmWaterStatus::Retained, farm::FarmWaterStatus::Waiting, farm::FarmWaterStatus::Dry})
    for (auto advice : {FarmWaterAdvice::Unknown, FarmWaterAdvice::Till, FarmWaterAdvice::Plant,
        FarmWaterAdvice::Harvest, FarmWaterAdvice::Water, FarmWaterAdvice::CheckSupply,
        FarmWaterAdvice::CloseIntake, FarmWaterAdvice::AvoidWater, FarmWaterAdvice::Monitor}) {
        View status; BuildWaterGuidanceView(status, {visible,closed,supply,advice}, editable, canSetIntake);
        assert(status.count == (visible ? 3u : 0u));
        assert(status.waterGuidance == visible);
        assert(status.Hit({100,470}).action == (visible && editable ? Action::TerrainField : Action::None));
        assert(status.Hit({100,510}).action == Action::None);
        assert(status.Covers({100,490}) == visible);
        const auto intake = status.Hit({300,470});
        assert(intake.action == (visible && editable && canSetIntake ? Action::SetIrrigation : Action::None));
        if (intake.action == Action::SetIrrigation) assert(intake.argument == (closed ? 1 : 0));
        assert(status.Covers({300,470}) == visible);
        assert(status.Hit({280,470}).action == Action::None);
        assert(!status.Covers({500,490}) && !status.Covers({940,510}));
        if (visible) {
            assert(status.items[1].warning == (advice == FarmWaterAdvice::CloseIntake || advice == FarmWaterAdvice::AvoidWater));
            assert(status.items[2].label == (closed ? Label::IntakeOn : Label::IntakeOff));
            assert(status.items[2].icon == HUDIcon::Canal);
            AssertItemsDoNotOverlap(status);
        }
        if (visible && closed) assert(status.items[0].label == Label::IntakeClosedShort);
        for (std::size_t i=0; i<status.count; ++i) {
            const auto& item = status.items[i];
            assert(!View::FarmHUDCovers({item.rect.x,item.rect.y}));
            assert(!View::FarmHUDCovers({item.rect.x+item.rect.width-1,item.rect.y+item.rect.height-1}));
            AssertReadable(item);
            AssertHalfOpenControl(item);
        }
        if (visible) assert(status.items[0].rect.y+status.items[0].rect.height <= status.items[1].rect.y);
    }
    for (const Label label : {Label::RaiseBrush, Label::LowerBrush}) {
        TerrainViewState state;
        state.preview = state.canConfirm = true; state.status = label;
        View heightView; BuildTerrainView(heightView, state);
        assert(heightView.items[0].label == label && heightView.count == 18);
        assert((heightView.items[0].rect.width - 20) / kLabels[static_cast<std::size_t>(label)].width >= 20.0f/26.0f);
    }
    for (bool harvested : {false,true}) {
        View empty;
        BuildQualityView(empty, {}, {}, -1, harvested);
        assert(!empty.radar.visible && empty.count == 3);
        assert(empty.Hit({700,150}).action == Action::Quality);
        FarmCropQualityResult quality;
        quality.crop = farm::CropType::Carrot; quality.basePrice = 170; quality.salePrice = 210;
        quality.score = 85; quality.maturity = 0.75f; quality.waterBalance = 1;
        quality.terrainFit = 0.5f; quality.nutrientBalance = 0.25f; quality.nutrientKnown = true;
        View chart;
        BuildQualityView(chart, quality, FarmCropQualitySystem::Analyze(quality), 12, harvested);
        assert(chart.items[chart.count-1].label == Label::HintNutrients);
        assert(chart.radar.visible && chart.radar.known[3] && chart.radar.values[3] == 0.25f);
        assert(chart.count + 7 < View::kCapacity);
        assert(chart.items[0].selected != harvested && chart.items[1].selected == harvested);
        for (std::size_t i=0; i<chart.count; ++i) {
            const auto& item = chart.items[i];
            assert(item.rect.x >= 150 && item.rect.x+item.rect.width <= 1130);
            assert(item.rect.y >= 130 && item.rect.y+item.rect.height <= 618);
            const auto& uv = kLabels[static_cast<std::size_t>(item.label)];
            const float space = item.value.empty() ? item.rect.width-20 : item.valueOffset-30;
            assert(space/uv.width >= 20.0f/26.0f);
            if (!item.value.empty()) assert(item.valueOffset+14*(item.value.size()-1)+24 <= item.rect.width);
            for (std::size_t j=i+1; j<chart.count; ++j) {
                const auto& other = chart.items[j].rect;
                assert(item.rect.x+item.rect.width <= other.x || other.x+other.width <= item.rect.x ||
                    item.rect.y+item.rect.height <= other.y || other.y+other.height <= item.rect.y);
            }
        }
        quality.nutrientKnown = false;
        quality.waterBalance = std::numeric_limits<float>::quiet_NaN();
        quality.terrainFit = 3;
        View old;
        BuildQualityView(old, quality, FarmCropQualitySystem::Analyze(quality), -1, harvested);
        assert(old.items[old.count-3].label == (harvested ? Label::HintPartialRecord : Label::HintPartialEstimate));
        assert(!old.radar.known[3] && !old.radar.known[1] && old.radar.values[2] == 1);
    }
    assert(QualityRadar::Point(0,1).y == QualityRadar::center.y-QualityRadar::radius);
    assert(QualityRadar::Point(1,2).x == QualityRadar::center.x+QualityRadar::radius);
    assert(QualityRadar::Point(3,-1).x == QualityRadar::center.x);
    assert(QualityRadar::Point(99,1).x == QualityRadar::center.x);
    assert(QualityRadar::Point(0,std::numeric_limits<float>::infinity()).y == QualityRadar::center.y);
    for (auto focus : {FarmQualityFocus::Maturity, FarmQualityFocus::Water, FarmQualityFocus::Terrain,
        FarmQualityFocus::Nutrients, FarmQualityFocus::Balanced, FarmQualityFocus::Unknown}) {
        for (bool harvested : {false,true}) {
            const auto& uv = kLabels[static_cast<std::size_t>(QualityHintLabel(focus,harvested))];
            assert(uv.width <= 900 && uv.height <= 38);
        }
    }
    assert(View::FarmHUDCovers({24,24}) && View::FarmHUDCovers({239.99f,79.99f}));
    assert(!View::FarmHUDCovers({240,24}) && !View::FarmHUDCovers({24,80}));
    assert(View::FarmHUDCovers({1000,24}) && View::FarmHUDCovers({1255.99f,79.99f}));
    assert(View::FarmHUDCovers({24,554}) && View::FarmHUDCovers({390,648}));
    assert(!View::FarmHUDCovers({876,24}) && !View::FarmHUDCovers({24,520}));
    assert(!View::FarmHUDCovers({640,300}) && !View::FarmHUDCovers({1279,719}));
    for (const auto frame : {farm::kFarmOverviewFrame, farm::kObservationOverviewFrame, farm::kTerrainOverviewFrame}) {
        for (float aspect : {4.0f/3, 16.0f/9, 21.0f/9}) {
            for (float extent : {0.6f, 3.5f, 12.0f}) {
                for (float height : {0.0f, 1.16f, 4.0f}) {
                    const Vector3 minimum{-extent, 0.05f, 8-extent};
                    const Vector3 maximum{extent, 0.05f+height, 8+extent};
                    const float py = 1/std::tan(0.45f/2), px = py/aspect;
                    farm::OverviewPose pose;
                    assert(farm::FitOverviewCamera(minimum, maximum, px, py, 0.1f, 1000, frame, pose));
                    for (int corner = 0; corner < 8; ++corner) {
                        const float dx = ((corner&1) ? maximum.x : minimum.x)-pose.position.x;
                        const float dy = ((corner&2) ? maximum.y : minimum.y)-pose.position.y;
                        const float dz = ((corner&4) ? maximum.z : minimum.z)-pose.position.z;
                        const float cameraY = std::cos(pose.rotation.x)*dy+std::sin(pose.rotation.x)*dz;
                        const float cameraZ = -std::sin(pose.rotation.x)*dy+std::cos(pose.rotation.x)*dz;
                        const float screenX = (px*dx/cameraZ+1)*0.5f;
                        const float screenY = (1-py*cameraY/cameraZ)*0.5f;
                        assert(cameraZ > 0.1f && cameraZ < 1000);
                        assert(screenX >= frame.left-0.0001f && screenX <= frame.right+0.0001f);
                        assert(screenY >= frame.top-0.0001f && screenY <= frame.bottom+0.0001f);
                    }
                }
            }
        }
    }
    for (const auto frame : {farm::kFarmOverviewFrame, farm::kObservationOverviewFrame, farm::kTerrainOverviewFrame}) {
        for (float aspect : {4.f/3, 16.f/9, 21.f/9}) for (float x : {-8.f, 0.f, 8.f})
        for (float z : {-4.f, 8.f, 18.f}) for (float height : {0.f, 3.f}) {
            const Vector3 farmMin{-3,0,5}, farmMax{3,2,11};
            const Vector3 playerCenter{x,height+.9f,z}, playerHalf{.45f,.9f,.45f};
            const float py = 1/std::tan(.45f/2), px = py/aspect;
            farm::OverviewPose pose;
            assert(farm::FitFarmFollowCamera(farmMin, farmMax, playerCenter, playerHalf,
                px, py, .1f, 1000, frame, pose));
            const std::array minima{farmMin, Vector3{x-.70f,height-.25f,z-.70f}};
            const std::array maxima{farmMax, Vector3{x+.70f,height+2.05f,z+.70f}};
            for (std::size_t box=0; box<minima.size(); ++box) for (int corner=0; corner<8; ++corner) {
                const auto& low=minima[box]; const auto& high=maxima[box];
                const float dx=((corner&1)?high.x:low.x)-pose.position.x;
                const float dy=((corner&2)?high.y:low.y)-pose.position.y;
                const float dz=((corner&4)?high.z:low.z)-pose.position.z;
                const float cameraY=std::cos(pose.rotation.x)*dy+std::sin(pose.rotation.x)*dz;
                const float cameraZ=-std::sin(pose.rotation.x)*dy+std::cos(pose.rotation.x)*dz;
                const float screenX=(px*dx/cameraZ+1)*.5f, screenY=(1-py*cameraY/cameraZ)*.5f;
                assert(cameraZ>.1f && cameraZ<1000);
                assert(screenX>=frame.left-.0001f && screenX<=frame.right+.0001f);
                assert(screenY>=frame.top-.0001f && screenY<=frame.bottom+.0001f);
            }
        }
    }
    farm::OverviewPose unchanged{{123,456,789}, {0,0,0}};
    for (float invalid : {0.f,-1.f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()})
        assert(!farm::FitFarmFollowCamera({0,0,0},{1,1,1},{0,0,0},{invalid,1,1},2,4,.1f,100,
            farm::kFarmOverviewFrame,unchanged));
    assert(!farm::FitFarmFollowCamera({2,0,0},{1,1,1},{0,0,0},{1,1,1},2,4,.1f,100,farm::kFarmOverviewFrame,unchanged));
    assert(!farm::FitFarmFollowCamera({0,0,0},{1,1,1},{std::numeric_limits<float>::quiet_NaN(),0,0},
        {1,1,1},2,4,.1f,100,farm::kFarmOverviewFrame,unchanged));
    assert(!farm::FitFarmFollowCamera({0,0,0},{1,1,1},{0,0,0},{1,1,1},2,4,.1f,1,farm::kFarmOverviewFrame,unchanged));
    std::cout << "PASS: follow camera farm/player safe bounds, 162 poses, invalid input retains pose\n";
    for (float invalid : {0.0f, -1.0f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
        assert(!farm::FitOverviewCamera({0,0,0}, {1,1,1}, invalid, 4, 0.1f, 100, farm::kFarmOverviewFrame, unchanged));
    assert(!farm::FitOverviewCamera({2,0,0}, {1,1,1}, 2, 4, 0.1f, 100, farm::kFarmOverviewFrame, unchanged));
    assert(!farm::FitOverviewCamera({0,0,0}, {1,1,1}, 2, 4, 0.1f, 1, farm::kFarmOverviewFrame, unchanged));
    assert(!farm::FitOverviewCamera({0,0,0}, {1,1,1}, 2, 4, 0.1f, 100, {0,0,0,1}, unchanged));
    for (float pitch : {0.f, 1.4f, std::numeric_limits<float>::quiet_NaN()})
        assert(!farm::FitOverviewCamera({0,0,0}, {1,1,1}, 2, 4, .1f, 100,
            farm::kFarmOverviewFrame, unchanged, pitch));
    assert(unchanged.position.x == 123 && unchanged.position.y == 456 && unchanged.position.z == 789);
    for (bool follow : {false,true}) for (bool available : {false,true}) {
        View camera;
        BuildCameraView(camera, follow, available);
        assert(camera.count == (available ? 2u : 1u));
        assert(camera.Hit(Center(HUDLayout::UtilitySlot(2))).action == Action::Overview);
        assert(camera.Hit(Center(HUDLayout::UtilitySlot(3))).action == (available ? Action::Follow : Action::None));
        assert(camera.Covers(Center(HUDLayout::UtilitySlot(3))) == available);
        assert(!camera.Covers({1100,450}) && !camera.Covers({1100,500}));
        assert(camera.items[0].selected == !follow && camera.items[0].icon == HUDIcon::Overview);
        if (available) assert(camera.items[1].selected == follow && camera.items[1].icon == HUDIcon::Follow);
        AssertItemsDoNotOverlap(camera);
        for (std::size_t i=0; i<camera.count; ++i) {
            const auto& item = camera.items[i];
            AssertReadable(item);
            AssertHalfOpenControl(item);
            assert(item.rect.y+item.rect.height < View::kFieldActionsPanel.y);
        }
    }
    View view;
    for (int target : {-1, 0, 19, 639}) {
        FarmToolActionResult evaluation;
        View ended;
        BuildFieldActionView(ended, evaluation, false, true, FarmHUDNextAction::SelectTile, true);
        assert(ended.count == 2 && ended.items[0].label == Label::SeasonEnded && !ended.items[1].enabled);
        View stopped;
        BuildPlayQuickView(stopped, false, false, false);
        assert(stopped.items[1].label == Label::Paused && stopped.Hit({350,40}).action == Action::None);
        evaluation.tileIndex = target;
        evaluation.status = target < 0 ? FarmToolActionStatus::InvalidTarget : FarmToolActionStatus::Applied;
        View targetView;
        BuildFieldActionView(targetView, evaluation, false, false);
        assert(targetView.count == 2);
        const auto& reason = targetView.items[0];
        assert(reason.label == (target < 0 ? Label::ActionNoTile : Label::ActionReady));
        assert(reason.request.action == Action::None && reason.value.empty());
        assert(targetView.Covers(Center(reason.rect)) && targetView.Hit(Center(reason.rect)).action == Action::None);
        assert(!targetView.Covers({1100,550}));
        AssertReadable(reason);
        evaluation.status = FarmToolActionStatus::InvalidTarget;
        View invalid;
        BuildFieldActionView(invalid, evaluation, false, false);
        assert(invalid.items[0].label == Label::ActionNoTile && invalid.items[0].value.empty());
    }
    for (const auto next : {FarmHUDNextAction::Hoe, FarmHUDNextAction::WaterOrSeed,
        FarmHUDNextAction::Seed, FarmHUDNextAction::Water, FarmHUDNextAction::Harvest, FarmHUDNextAction::BuySeed,
        FarmHUDNextAction::Growing, FarmHUDNextAction::ReduceWater, FarmHUDNextAction::Canal,
        FarmHUDNextAction::WaterSource, FarmHUDNextAction::SelectTile}) {
        for (int blocked = 0; blocked < 4; ++blocked) {
            View field;
            FarmToolActionResult evaluation;
            evaluation.status = FarmToolActionStatus::InvalidState;
            evaluation.tool = next == FarmHUDNextAction::Hoe ? FarmTool::Seed : FarmTool::Hoe;
            BuildFieldActionView(field, evaluation, (blocked & 1) != 0, (blocked & 2) != 0, next);
            const auto hit = field.Hit({1100, 665});
            const int expectedTool = next == FarmHUDNextAction::Hoe ? 0 :
                (next == FarmHUDNextAction::Water || next == FarmHUDNextAction::WaterOrSeed) ? 1 :
                next == FarmHUDNextAction::Seed ? 2 : next == FarmHUDNextAction::Harvest ? 3 : -1;
            if (blocked & 2) assert(hit.action == Action::None);
            else if (expectedTool >= 0) { assert(hit.action == Action::Tool && hit.argument == expectedTool); }
            else assert(hit.action == (next == FarmHUDNextAction::BuySeed ? Action::OpenSeedShop : Action::None));
            assert(hit.action != Action::ApplyTool); // A next-tool shortcut never farms implicitly.
            assert(field.Covers({1100, 665}));
            for (std::size_t i = 0; i < field.count; ++i) {
                const auto& item = field.items[i];
                AssertReadable(item);
                AssertHalfOpenControl(item);
            }
        }
    }
    View sameTool;
    FarmToolActionResult unavailable;
    unavailable.status = FarmToolActionStatus::InvalidState;
    unavailable.tool = FarmTool::Hoe;
    BuildFieldActionView(sameTool, unavailable, false, false, FarmHUDNextAction::Hoe);
    assert(sameTool.Hit({1100, 665}).action == Action::None);
    for (const auto status : {FarmToolActionStatus::None, FarmToolActionStatus::Applied,
        FarmToolActionStatus::Harvested, FarmToolActionStatus::InvalidTarget, FarmToolActionStatus::InvalidState,
        FarmToolActionStatus::AlreadyWatered, FarmToolActionStatus::NoSeed, FarmToolActionStatus::NotReady,
        FarmToolActionStatus::UnsupportedTool, FarmToolActionStatus::InventoryFull}) {
        for (const auto tool : {FarmTool::Hoe, FarmTool::Water, FarmTool::Seed, FarmTool::Harvest}) {
            for (int blocked = 0; blocked < 4; ++blocked) {
                View field;
                FarmToolActionResult evaluation;
                evaluation.status = status; evaluation.tool = tool;
                BuildFieldActionView(field, evaluation, (blocked & 1) != 0, (blocked & 2) != 0);
                field.IconButton(Label::Menu, HUDIcon::Menu, HUDLayout::UtilitySlot(5), {Action::Menu});
                const auto expected = (blocked & 2) != 0 ? Action::None : status == FarmToolActionStatus::NoSeed
                    ? Action::OpenSeedShop : evaluation.Succeeded() ? Action::ApplyTool : Action::None;
                assert(field.Hit({1100, 665}).action == expected);
                assert(field.Covers({1100, 665}) && field.Covers({958, 586}));
                assert(field.Hit({1100, 610}).action == Action::None);
                assert(field.Hit(Center(HUDLayout::UtilitySlot(5))).action == Action::Menu);
                assert(!field.Covers({640, 300}));
                AssertItemsDoNotOverlap(field);
                for (std::size_t i = 0; i < field.count; ++i) {
                    const auto& a = field.items[i].rect;
                    assert(a.x >= 956 && a.x+a.width <= 1256 && a.y >= 584 && a.y+a.height <= 708);
                    AssertReadable(field.items[i]);
                    AssertHalfOpenControl(field.items[i]);
                    for (std::size_t j = i+1; j < field.count; ++j) {
                        const auto& b = field.items[j].rect;
                        assert(a.x+a.width <= b.x || b.x+b.width <= a.x || a.y+a.height <= b.y || b.y+b.height <= a.y);
                    }
                }
            }
        }
    }
    for (int mode : {0,1,2}) for (bool skip : {false,true}) {
        FarmHUDViewData data; data.day=2147483647; data.goalMoney=2147483647;
        data.contestSeason=mode==1; data.freeFarming=mode==2;
        FarmStartPresentationSystem::Frame frame;
        frame.canSkip=skip; frame.showGoal=true;
        View intro; BuildFarmStartView(intro,frame,data);
        assert(intro.starting && intro.modal && intro.Covers({640,360}));
        assert((intro.Hit({1100,675}).action==Action::StartSkip)==skip);
        for(std::size_t i=0;i<intro.count;++i) {
            const auto& a=intro.items[i];
            const float width=a.value.empty()?a.rect.width-20:a.valueOffset-30;
            assert(width/kLabels[static_cast<std::size_t>(a.label)].width>=20.f/26.f);
            if(!a.value.empty()) assert(a.valueOffset+14*(a.value.size()-1)+24<=a.rect.width);
            for(std::size_t j=i+1;j<intro.count;++j) assert(separated(a.rect,intro.items[j].rect));
        }
    }
    for (const auto phase : {FarmPlayFlow::Phase::Briefing, FarmPlayFlow::Phase::Result}) {
        View entry;
        FarmHUDViewData data;
        data.money = 300; data.goalMoney = 540;
        BuildPlayFlowView(entry, phase, data);
        assert(entry.modal && entry.Covers({640, 300}));
        if (phase == FarmPlayFlow::Phase::Briefing) {
            assert(entry.briefing);
            int choices=0;
            for (size_t i=0; i<entry.count; ++i) choices+=entry.items[i].request.action!=Action::None;
            assert(choices==1 && entry.Hit({200,650}).action==Action::FlowContinue);
            assert(entry.Hit({600, 300}).action == Action::None);
        } else {
            assert(entry.Hit({200, 510}).action == Action::FlowContinue);
            assert(entry.Hit({700, 510}).action == Action::Restart);
            assert(entry.Hit({200, 570}).action == Action::FlowRecords);
        }
        for (std::size_t i = 0; i < entry.count; ++i) {
            const auto& a = entry.items[i].rect;
            assert(a.x >= 0 && a.x+a.width <= 1280 && a.y >= 0 && a.y+a.height <= 688);
            for (std::size_t j = i+1; j < entry.count; ++j) {
                const auto& b = entry.items[j].rect;
                assert(a.x+a.width <= b.x || b.x+b.width <= a.x || a.y+a.height <= b.y || b.y+b.height <= a.y);
            }
        }
    }
    assert(view.Hit({0, 0}).action == Action::None);
    assert(view.NextActionable(-1, 1) == -1);
    view.Add(Label::Menu, {10, 20, 100, 40}, {Action::Menu});
    view.Add(Label::Save, {120, 20, 100, 40}, {Action::Save}, false);
    view.Add(Label::Ready, {10, 80, 100, 40});
    view.Add(Label::Cancel, {120, 80, 100, 40}, {Action::Cancel});
    assert(view.Hit({10, 20}).action == Action::Menu);
    assert(view.Hit({110, 20}).action == Action::None);
    assert(view.Hit({10, 60}).action == Action::None);
    assert(view.Hit({130, 30}).action == Action::None);
    assert(view.Covers({130, 30})); // Disabled buttons must not click through.
    {
        View overlay;
        overlay.Add(Label::Accept, {0, 0, 120, 50}, {Action::Accept});
        overlay.Add(Label::Cancel, {40, 0, 120, 50}, {Action::Cancel}, false);
        if (overlay.Hit({60, 25}).action != Action::None) {
            std::cerr << "FAIL: a disabled front button activates the action behind it\n";
            return 1;
        }
        assert(overlay.Covers({60, 25}));
        assert(overlay.Hit({20, 25}).action == Action::Accept);
        overlay.items[1].enabled = true;
        assert(overlay.Hit({60, 25}).action == Action::Cancel);
    }
    assert(view.Covers({20, 90})); // Noninteractive labels also own their area.
    assert(!view.Covers({500, 500}));
    assert(view.Hit({std::numeric_limits<float>::quiet_NaN(), 20}).action == Action::None);
    assert(view.Hit({std::numeric_limits<float>::infinity(), 20}).action == Action::None);
    assert(view.NextActionable(-1, 1) == 0);
    assert(view.NextActionable(0, 1) == 3);
    assert(view.NextActionable(3, 1) == 0);
    assert(view.NextActionable(0, -1) == 3);
    view.Add(Label::Accept, {10, 20, 100, 40}, {Action::Accept});
    assert(view.Hit({20, 30}).action == Action::Accept);
    for (int i = 0; i < 100; ++i) view.Add(Label::Menu, {}, {Action::Menu});
    assert(view.count == View::kCapacity);
    view.count = 1000;
    assert(view.Covers({130, 30}));
    assert(view.Hit({20, 30}).action == Action::Accept);
    for (auto& item : view.items) item.enabled = false;
    assert(view.NextActionable(1, 1) == -1);
    assert(view.Hit({20, 30}).action == Action::None);
    for (const auto& uv : kLabels) {
        assert(std::isfinite(uv.x) && std::isfinite(uv.y));
        assert(uv.width > 0 && uv.height > 0);
        assert(uv.x >= 0 && uv.x + uv.width <= kAtlasWidth && kAtlasWidth <= 4096);
        assert(uv.y >= 0 && uv.y + uv.height <= kAsciiY);
    }
    FarmComparisonView comparison{};
    for (const auto status : {FarmComparisonStatus::Idle, FarmComparisonStatus::Running,
        FarmComparisonStatus::Stopped, FarmComparisonStatus::Completed, FarmComparisonStatus::Invalidated}) {
        for (int picking = -1; picking < 2; ++picking) {
            View observation;
            comparison.status = status;
            comparison.startIssue = FarmComparisonIssue::None;
            comparison.rows[0].tileIndex = 12;
            comparison.rows[1].tileIndex = 13;
            BuildObservationView(observation, comparison, {true, false}, picking, 12, true, 2, true);
            assert(observation.count < View::kCapacity && observation.observation && !observation.modal);
            assert(observation.Covers({30, 30}) && observation.Covers({1250, 680}));
            assert(!observation.Covers({640, 300}));
            assert(observation.Hit({400, 445}).action == Action::JumpSlot);
            assert(observation.Hit({1000, 445}).action == Action::None);
            assert((observation.Hit({60, 516}).action == Action::PickSlot) == (status != FarmComparisonStatus::Running));
            assert((observation.Hit({60, 626}).action == Action::Start) == (status != FarmComparisonStatus::Running));
            assert((observation.Hit({300, 626}).action == Action::Stop) == (status == FarmComparisonStatus::Running));
            for (std::size_t i = 0; i < observation.count; ++i) {
                const auto& r = observation.items[i].rect;
                assert(r.x >= 0 && r.y >= 0 && r.x+r.width <= 1280 && r.y+r.height <= 688);
                for (std::size_t j = i+1; j < observation.count; ++j) {
                    const auto& b = observation.items[j].rect;
                    assert(r.x+r.width <= b.x || b.x+b.width <= r.x || r.y+r.height <= b.y || b.y+b.height <= r.y);
                }
            }
        }
    }
    for (auto status : {FarmComparisonStatus::Completed, FarmComparisonStatus::Stopped, FarmComparisonStatus::Invalidated}) {
        comparison.status = status;
        for (int redraw = 0; redraw < 5; ++redraw) {
            const bool paused = redraw == 0;
            View v{};
            BuildObservationView(v, comparison, {false, false}, -1, -1, paused, 1, true);
            assert(v.items[0].label == ComparisonStatusLabel(status));
            assert(v.items[1].label == (paused ? Label::Paused : Label::Play));
        }
    }
    for (const auto issue : {FarmComparisonIssue::PickTwo, FarmComparisonIssue::SameTile, FarmComparisonIssue::NotGrowing,
        FarmComparisonIssue::Crop, FarmComparisonIssue::Height, FarmComparisonIssue::Growth, FarmComparisonIssue::InvalidData}) {
        comparison.status = FarmComparisonStatus::Idle; comparison.startIssue = issue;
        View observation;
        BuildObservationView(observation, comparison, {false, false}, -1, -1, true, 1, false);
        assert(observation.Hit({60, 626}).action == Action::None);
        assert(ComparisonIssueLabel(issue) != Label::CompareReady);
    }
    std::cout << "PASS: hit boundaries, disabled actions, navigation, capacity, atlas bounds\n";
    TestCaptionLayout();
    assert(layoutValid && "HUD layout/readability regressions reported above");
}
