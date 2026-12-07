#pragma once
#include "farm/system/FarmContestJudgeSystem.h"
#include "farm/system/FarmContestEntrySystem.h"

// Temporary browsing state only. Record pointers are never retained across inventory changes.
class FarmHarvestDisplaySystem final {
public:
    static constexpr int kSlots = 2;
    struct Snapshot {
        std::array<FarmEconomySystem::HarvestRecord, kSlots> records{};
        int count = 0, page = 0, pages = 1, selectedSlot = -1, unknownCount = 0;
        int reservationId = 0;
        std::uint64_t generation = 0;
        FarmContestJudgeResult judge{};
        FarmContestEntryResult entry{};
    };
    void Reset() noexcept { page_ = 0; selectedId_ = 0; }
    void MovePage(const FarmEconomySystem& economy, int step) noexcept {
        if (step != -1 && step != 1) return;
        const int next = std::clamp(page_ + step, 0, PageCount(economy) - 1);
        if (next != page_) { page_ = next; selectedId_ = 0; }
    }
    bool Select(const FarmEconomySystem& economy, int id, std::uint64_t generation) noexcept {
        if (id <= 0 || generation != economy.GetInventoryGeneration()) return false;
        for (int i = 0; i < kSlots; ++i) {
            const auto* record = economy.GetHarvestRecord(page_ * kSlots + i);
            if (record && record->id == id) { selectedId_ = id; return true; }
        }
        return false;
    }
    enum class Selection { FirstAvailable, Explicit };
    void Sync(const FarmEconomySystem& economy, Selection mode=Selection::FirstAvailable) noexcept {
        page_ = std::clamp(page_, 0, PageCount(economy) - 1);
        const int slot = SelectedSlot(economy, page_, mode);
        selectedId_ = slot >= 0 ? economy.GetHarvestRecord(page_ * kSlots + slot)->id : 0;
    }
    [[nodiscard]] Snapshot Read(const FarmEconomySystem& economy, int day, Selection mode=Selection::FirstAvailable) const noexcept {
        Snapshot result;
        result.pages = PageCount(economy);
        result.page = std::clamp(page_, 0, result.pages - 1);
        result.selectedSlot = SelectedSlot(economy, result.page, mode);
        result.generation = economy.GetInventoryGeneration();
        result.reservationId = economy.GetContestReservationId();
        result.unknownCount = economy.GetUnrecordedCropCount();
        for (int i = 0; i < kSlots; ++i) {
            if (const auto* record = economy.GetHarvestRecord(result.page * kSlots + i)) {
                result.records[result.count++] = *record;
            }
        }
        const auto* selected = result.selectedSlot >= 0 ? &result.records[result.selectedSlot] : nullptr;
        result.judge = FarmContestJudgeSystem::Evaluate(selected);
        result.entry = FarmContestEntrySystem::Evaluate(day, selected);
        return result;
    }
private:
    int SelectedSlot(const FarmEconomySystem& economy, int page, Selection mode) const noexcept {
        int fallback = -1;
        for (int i = 0; i < kSlots; ++i) {
            const auto* record = economy.GetHarvestRecord(page * kSlots + i);
            if (!record) break;
            if (record->id == selectedId_) return i;
            if (i == 0 && mode == Selection::FirstAvailable) fallback = i;
        }
        return fallback;
    }
    static int PageCount(const FarmEconomySystem& economy) noexcept {
        return (std::max)(1, (static_cast<int>(economy.GetHarvestRecordCount()) + kSlots - 1) / kSlots);
    }
    int page_ = 0, selectedId_ = 0;
};
