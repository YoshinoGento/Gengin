#pragma once
#include "base/InitializationTask.h"
#include "farm/ui/FarmRuntimeLabels.h"
#include "farm/ui/FarmHUDLayout.h"
#include "farm/ui/FarmHUDIcons.h"
#include "ui/FieldSurface.h"
#include "farm/system/FarmContestPresentationSystem.h"
#include "title/TitleAudioSettingsSystem.h"
#include "2d/Sprite.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>

namespace farmui {
enum class FieldFilm : std::uint8_t { Hoe, Seed, Water, Harvest, Count };
enum class Action {
    None, Menu, Close, Tab, Tool, Crop, Buy, Sell, SellAll,
    Raise, Lower, Canal, Source, Path, RemovePath, Confirm, Cancel, Undo, Redo, SetIrrigation,
    Save, SaveCopy, Load, Previous, Next, Restart, Accept, ReturnTitle,
    PinA, PinB, Start, Stop, Clear, Pause, Speed, Follow, Overview, Exit, LayoutLibrary, FarmScenery,
    ObserveField, ObserveExit, PickSlot, JumpSlot, FlowContinue, FlowRecords,
    ApplyTool, OpenSeedShop, BuyAndReturn, SoilCare, Compost, Quality, TerrainField, TerrainExit,
    HarvestInventory, HarvestPage, ProtectHarvest, UnprotectHarvest, ReserveContestHarvest, CancelContestReservation,
    ContestPreview, SubmitContest, ContestResults, ContestDayReview, ContestDayPrepare, ContestDayResume, ChangePlayMode,
    ShopSelect, ShopQuantity, ShopReview, ShopConfirm, ShopCancel, ShopClose,
    HarvestDisplay, HarvestDisplaySelect, HarvestDisplayPage, StartSkip, StageGuide,
    ContestDetail, ContestDetailClose, ContestReveal, ContestMissedContinue, ContestOutcome, SeasonRetry, ContestOutcomeReveal,
    ContestTab, ContestExplanation, ContestSizeTarget,
    ExhibitionOpen, ExhibitionSelect, ExhibitionWatch, ExhibitionHome, ExhibitionExit,
    MenuDetails, AudioSettings, ShopProduct,
    HarvestDetails, SaleSelect, SaleReview, SaleConfirm, SaleCancel,
    PestFocus, PestCure, TimeAdvance, TimeCancel, TimeFocus, Development, ExpandFarm, CropBook,
    Repellent, RepellentSelect, RepellentPlace, RepellentRemove, Recovery, RecoveryClaim,
    ExperiencePage, ExperienceSelect, ExperienceBegin, ExperienceConfirm, ExperienceCancel, ApplyFungicide,
    LessonPreview, LessonConnect, LessonUndo, LessonAgain, LessonIntake, LessonExit, GapDig, GapSkip, FieldDetails,
    HomeApply, HomeLeave, DismissFarmNews, MoldFocus, MoldStop,
    OpenControlGuide, GuideTab, GuideClose, WalkToggle, LessonStart, LessonField, LessonEquip,
    WaterDemoOpen, WaterDemoBack, AimFungicide, HoePracticeStart, EnterTour
};
struct Request {
    Action action = Action::None;
    int argument = 0;
    std::uint64_t inventoryGeneration = 0;
    std::uint64_t farmGeneration = 0;
    std::uint64_t healthRevision = 0;
};
struct Item {
    Label label = Label::Menu;
    Rect rect{};
    Request request{};
    bool enabled = true;
    bool selected = false;
    std::string value;
    bool focused = false;
    float valueOffset = 540;
    bool darkInk = false;
    bool warning = false;
    HUDIcon icon = HUDIcon::None;
    float opacity = 1;
    bool leadingIcon = false;
    bool lessonOutline = false;
    bool centerText = false;
    bool rightAlignedValue = false;
};
[[nodiscard]] inline Rect IconCaptionRect(Label label) noexcept {
    const auto index = static_cast<std::size_t>(label);
    if (index >= kLabels.size()) return {};
    const float width = (std::min)(360.0f, kLabels[index].width * 0.78f + 24);
    // One reserved caption line keeps hover names off the field and other controls.
    return {640.0f-width*0.5f, 576, width, 38};
}
[[nodiscard]] inline Rect IconCaptionRect(const Item& item) noexcept { return IconCaptionRect(item.label); }
struct QualityRadar {
    bool visible = false;
    bool numberedAxes = true;
    float opacity = 1;
    Vector2 offset{};
    float scale = 1;
    Vector4 color{1, .81f, .25f, 1};
    std::array<float, 4> values{};
    std::array<bool, 4> known{};
    inline static constexpr Vector2 center{366, 312};
    inline static constexpr float radius = 90;
    // Include the complete glyph rectangle when reserving space around the diagram.
    inline static constexpr std::array<Rect, 4> axisLabels{{
        {center.x-12, center.y-radius-40, 24, 36},
        {center.x+radius+12, center.y-18, 24, 36},
        {center.x-12, center.y+radius+4, 24, 36},
        {center.x-radius-36, center.y-18, 24, 36}
    }};
    inline static constexpr std::array<Vector2, 4> directions{{{0,-1}, {1,0}, {0,1}, {-1,0}}};
    [[nodiscard]] static Vector2 Point(std::size_t axis, float value) noexcept {
        if (axis >= directions.size() || !std::isfinite(value)) return center;
        const float distance = radius * std::clamp(value, 0.0f, 1.0f);
        return {center.x + directions[axis].x * distance, center.y + directions[axis].y * distance};
    }
};
struct SpeechBubble {
    bool visible = false;
    Rect rect{};
    bool tailLeft = true;
    float opacity = 0;
};
enum class WheelHint { Hidden, Tools, Seeds };
struct WheelItem { Label label; HUDIcon icon; };
struct View {
    // Decorations are not hit targets; the field remains clickable underneath.
    struct BedMark {
        Rect rect{}; HUDIcon icon = HUDIcon::None;
        float moisture = 0.f; bool excess = false;
        bool seedHeight = false;
        int tileIndex = -1;
        bool focusMeter = false;
        int growthStep = -1; // -1: no growth measurement; 0..kGrowthSteps: measured.
        bool harvestable = false;
        static constexpr float kMaxPadding = 12.f;
        [[nodiscard]] int Percent() const noexcept {
            return std::isfinite(moisture) ? static_cast<int>(std::clamp(moisture,0.f,1.f)*100.f+.5f) : 0;
        }
    };
    static constexpr std::size_t kMaxBedMarks=3;
    std::array<BedMark, kMaxBedMarks> bedMarks{};
    std::size_t bedMarkCount = 0;
    static constexpr std::size_t kCapacity = 40;
    std::array<Item, kCapacity> items{};
    std::size_t count = 0;
    bool modal = false;
    bool controlGuide = false;
    bool demoAvailable = false;
    int demoFrame = -1;
    int hoeTipFrame = -1;
    FieldFilm fieldFilm=FieldFilm::Hoe;
    bool hoePracticeField=false;
    std::optional<Label> equipHint;
    bool menuShell = false;
    bool menuNotice = false;
    bool audioSettings = false;
    title::AudioSettingsFrame audioFrame{};
    bool briefing = false;
    bool starting = false;
    float cinematicBars = 1.0f;
    float cinematicCover = 0.0f;
    bool seedShop = false;
    bool harvestDisplay = false;
    int counterSelection = -1;
    std::array<int, 2> harvestFigures{{-1, -1}};
    bool observation = false;
    bool terrain = false;
    bool irrigationForecast = false;
    bool fieldActions = false;
    bool feedback = false;
    bool waterGuidance = false;
    bool compactHUD = false;
    bool simpleField = false;
    bool hotbarVisible = false;
    bool fungicideSlot = false;
    WheelHint fieldWheelHint = WheelHint::Hidden;
    std::optional<WheelItem> wheelItem;
    bool hotbarAtFieldEdge = false;
    bool selectedTile = false;
    bool goalVisible = false;
    bool shortGoal = false;
    bool firstWaterReceipt = false;
    bool shortGoalDetail = false;
    QualityRadar radar{};
    QualityRadar referenceRadar{};
    bool contestDetail = false;
    FarmContestPresentationSystem::Frame contestFrame{};
    SpeechBubble cheerBubble{};
    bool contestOutcome = false;
    bool seasonOutcome = false;
    bool outcomePositive = false;
    float outcomeReveal = 0;
    float outcomeVerdictReveal = 1;
    std::array<float, 3> outcomeRowReveal{{1,1,1}};
    std::array<float, 3> outcomePoints{};
    std::array<float, 3> outcomeTargets{};
    std::array<bool, 3> outcomePassed{};
    inline static constexpr Rect kFeedbackPanel{352, 82, 504, 92};
    inline static constexpr Rect kFieldActionsPanel = HUDLayout::fieldActions;
    inline static constexpr Rect kWaterGuidancePanel = HUDLayout::waterGuidance;
    inline static constexpr Rect kObservationTop{16, 16, 1248, 52};
    inline static constexpr Rect kObservationBottom{16, 408, 1248, 280};
    inline static constexpr Rect kTerrainTop{16, 16, 1248, 96};
    inline static constexpr Rect kBriefingTop{0,0,1280,96}, kBriefingBottom{0,476,1280,244};
    inline static constexpr Rect kTerrainBottom{16, 520, 1248, 184};
    inline static constexpr auto kFarmHudPanels = HUDLayout::panels;
    std::array<std::string, 2> recordNames{};
    void Add(Label label, const Rect& rect, const Request& request = {}, bool enabled = true, bool selected = false) {
        if (count < items.size()) items[count++] = {label, rect, request, enabled, selected, {}};
    }
    void IconButton(Label label, HUDIcon icon, const Rect& rect, const Request& request,
        bool enabled = true, bool selected = false, std::string badge = {}) {
        if (count >= items.size()) return;
        Add(label, rect, request, enabled, selected);
        items[count - 1].icon = icon;
        items[count - 1].value = std::move(badge);
    }
    void Heading(Label label, const Rect& rect) {
        if (count>=items.size()) return;
        Add(label,rect);
        items[count-1].centerText=true;
    }
    void MarkFocused(int index) noexcept {
        if (index >= 0 && static_cast<std::size_t>(index) < (std::min)(count, items.size()))
            items[index].focused = true;
    }
    void Value(Label label, float y, std::string value) {
        if (count < items.size()) items[count++] = {label, {176, y, 900, 38}, {}, true, false, std::move(value)};
    }
    void Metric(Label label, const Rect& rect, float offset, std::string value, const Request& request = {}) {
        if (count >= items.size()) return;
        items[count++] = {label, rect, request, true, false, std::move(value), false, offset};
    }
    void Ledger(Label label,const Rect& rect,float offset,std::string value) {
        if(count>=items.size()) return;
        Metric(label,rect,offset,std::move(value));
        items[count-1].rightAlignedValue=true;
    }
    template<class Predicate>
    [[nodiscard]] bool AnyHUDRegion(Predicate hit) const noexcept {
        if (compactHUD && (hit(HUDLayout::status) || (!simpleField && hit(HUDLayout::economy)) ||
            (hotbarVisible && hit(HUDLayout::ToolTray(fungicideSlot))) || (selectedTile && hit(HUDLayout::selected)) ||
            (goalVisible && hit(HUDLayout::goal)))) return true;
        if (modal || (briefing && (hit(kBriefingTop) || hit(kBriefingBottom))) ||
            (observation && (hit(kObservationTop) || hit(kObservationBottom))) ||
            (terrain && (hit(kTerrainTop) || hit(kTerrainBottom))) ||
            (fieldActions && hit(kFieldActionsPanel)) || (waterGuidance && hit(kWaterGuidancePanel)) ||
            (feedback && hit(kFeedbackPanel))) return true;
        // Disabled controls and labels still own their screen area.
        for (std::size_t i = 0; i < count && i < items.size(); ++i)
            if (hit(items[i].rect) ||
                (compactHUD && ((items[i].selected && (items[i].request.action == Action::Tool || items[i].request.action == Action::AimFungicide)) ||
                    (items[i].focused && (items[i].request.action == Action::Tool || items[i].request.action == Action::Crop))) &&
                    IsValidIcon(items[i].icon) && hit(IconCaptionRect(items[i])))) return true;
        return false;
    }
    [[nodiscard]] bool Covers(Vector2 point) const noexcept {
        return AnyHUDRegion([point](const Rect& r) { return r.Contains(point); });
    }
    bool ShowsWaterRouteHint() const noexcept {
        for (std::size_t i=0; i<count && i<items.size(); ++i)
            if (items[i].label==Label::PracticalWaterGoal || items[i].label==Label::PracticalWaterEntry ||
                items[i].label==Label::FirstWaterGoal) return true;
        return false;
    }
    bool Outline(Action action, HUDIcon icon=HUDIcon::None) noexcept {
        for (std::size_t i=count < items.size() ? count : items.size(); i>0; --i) {
            auto& item=items[i-1];
            if (!item.enabled || item.request.action!=action || (icon!=HUDIcon::None && item.icon!=icon)) continue;
            item.lessonOutline=true;
            return true;
        }
        return false;
    }
    [[nodiscard]] Request Hit(Vector2 point) const noexcept {
        for (std::size_t i = count < items.size() ? count : items.size(); i > 0; --i) {
            const auto& item = items[i - 1];
            if (item.request.action != Action::None && item.rect.Contains(point))
                return item.enabled ? item.request : Request{};
        }
        return {};
    }
    [[nodiscard]] static bool FarmHUDCovers(Vector2 point) noexcept {
        for (const auto& panel : kFarmHudPanels) if (panel.Contains(point)) return true;
        return false;
    }
    [[nodiscard]] int NextActionable(int current, int direction) const noexcept {
        const int size = static_cast<int>(count < items.size() ? count : items.size());
        if (size == 0 || direction == 0) return -1;
        int index = current >= 0 && current < size ? current : (direction > 0 ? size - 1 : 0);
        for (int i = 0; i < size; ++i) {
            index = (index + (direction > 0 ? 1 : size - 1)) % size;
            if (items[index].enabled && items[index].request.action != Action::None) return index;
        }
        return -1;
    }
};

// Presentation only. Pools are allocated once; every submitted quad has distinct constants.
class RuntimeUI final {
public:
    bool Initialize(SpriteCommon* common);
    InitializationTask InitializeIncrementally(SpriteCommon* common);
    void PrepareNames(const View& view);
    bool PrepareWaterDemo();
    void PreparePracticeFilm(FieldFilm kind=FieldFilm::Hoe);
    bool HasWaterDemo() const noexcept { return demoReady_; }
    void Draw(const View& view, Vector2 pointer);
private:
    void Panel(const Rect& rect, const Vector4& color, const fieldsign::Region& surface = fieldsign::kFill);
    void InfoPanel(const Rect& rect, float alpha=1.f);
    void LabelQuad(Label label, const Rect& rect, const Vector4& color, TextAlign align=TextAlign::Center,float inset=10.f);
    void AtlasQuad(const AtlasRect& uv, const Rect& rect, const Vector4& color);
    void DrawGuideBoard();
    void DrawGuideSign(const Item& item, bool field, bool hover);
    void FitValue(const std::string_view& value, const Rect& slot, const Vector4& color, float maxScale,TextAlign align=TextAlign::Center);
    void ValueText(const std::string_view& value, Vector2 position, float right,
        const Vector4& color = {1.0f, 0.87f, 0.50f, 1}, float scale = 1.0f);
    void IconQuad(HUDIcon icon, const Rect& rect, const Vector4& color);
    void DrawBedMark(const View::BedMark& mark);
    void DrawRadar(const QualityRadar& radar);
    void DrawFieldWheelHint(const View& view, Vector2 pointer);
    std::array<Sprite, 84> panels_{};
    // Two atlas layers per bed; the caption and two wheel rows may share the frame.
    std::array<Sprite, View::kCapacity + 2 * View::kMaxBedMarks + 3> labels_{};
    std::array<Sprite, 160> digits_{};
    std::array<Sprite, 56> radarLines_{};
    std::array<Sprite, View::kCapacity + View::kMaxBedMarks + 2> icons_{};
    std::array<Sprite, 4> seedPackets_{};
    // Distinct per displayed slot: do not rewrite a submitted Sprite constant buffer.
    std::array<Sprite, 8> harvestFigures_{};
    Sprite names_;
    Sprite demoSprite_;
    struct PracticeFilm { Sprite sprite; bool checked=false,ready=false; };
    std::array<PracticeFilm,static_cast<std::size_t>(FieldFilm::Count)> practiceFilms_{};
    SpriteCommon* demoCommon_ = nullptr; // Same scene/device owner as the other sprites.
    bool demoChecked_ = false, demoReady_ = false;
    std::array<std::string, 2> cachedNames_{};
    bool namesReady_ = false;
    std::size_t panelCount_ = 0, labelCount_ = 0, digitCount_ = 0, iconCount_ = 0;
    std::size_t radarLineCount_ = 0;
    bool ready_ = false;
    float opacity_ = 1.0f;
};
}
