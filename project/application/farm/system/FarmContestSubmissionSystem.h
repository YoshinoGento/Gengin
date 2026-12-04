#pragma once
#include "farm/system/FarmContestEntrySystem.h"
#include "farm/system/FarmContestJudgeSystem.h"

enum class FarmContestSubmissionStatus { Ready, NotContestDay, AlreadySubmitted, Ineligible };

class FarmContestSubmissionSystem {
public:
    enum class EntryStage { None, Held, Nominated, Submitted };
    struct Desk {
        EntryStage stage = EntryStage::None;
        FarmContestEntryResult entry{};
        int recordId = 0;
        int previousFiledDay = 0;
    };
    [[nodiscard]] static Desk InspectDesk(const FarmEconomySystem& economy, int day) noexcept {
        const auto* reserved = economy.GetContestReservation();
        Desk desk{EntryStage::None,FarmContestEntrySystem::Evaluate(day,reserved)};
        // On filing day the desk can already hold a later harvest for the next event.
        if (!reserved) for (std::size_t i=0;i<economy.GetHarvestRecordCount();++i) {
            const auto* row=economy.GetHarvestRecord(i);
            if (row && row->saleProtected && row->afterSubmission && row->harvestedDay==day) {
                desk.entry=FarmContestEntrySystem::Evaluate(day,row); break;
            }
        }
        for (const auto& result : economy.GetContestResults()) {
            if (result.contestDay<=0 || result.contestDay>day) continue;
            if (result.contestDay!=desk.entry.contestDay)
                desk.previousFiledDay=(std::max)(desk.previousFiledDay,result.contestDay);
            if (result.contestDay != desk.entry.contestDay) continue;
            desk.stage=EntryStage::Submitted;
            desk.entry.crop=result.harvest.quality.crop;
            desk.entry.harvestedDay=result.harvest.harvestedDay;
            desk.entry.size=result.harvest.quality.harvestSize;
            return desk;
        }
        if (!desk.entry.HasContest()) return desk;
        if (reserved && desk.entry.issue==FarmContestEntryIssue::Eligible)
            return {EntryStage::Nominated,desk.entry,reserved->id,desk.previousFiledDay};
        for (std::size_t i=0;i<economy.GetHarvestRecordCount();++i) {
            const auto* row=economy.GetHarvestRecord(i);
            if (!row || !row->saleProtected) continue;
            auto entry=FarmContestEntrySystem::Evaluate(day,row);
            if (entry.contestDay==desk.entry.contestDay && entry.issue==FarmContestEntryIssue::Eligible)
                return {EntryStage::Held,entry,row->id,desk.previousFiledDay};
        }
        return desk;
    }
    [[nodiscard]] static FarmContestSubmissionStatus Evaluate(const FarmEconomySystem& economy, int day) noexcept {
        const int slot = Slot(day);
        if (slot < 0) return FarmContestSubmissionStatus::NotContestDay;
        if (economy.GetContestResults()[slot].contestDay != 0) return FarmContestSubmissionStatus::AlreadySubmitted;
        const auto entry=FarmContestEntrySystem::Evaluate(day,economy.GetContestReservation());
        return entry.contestDay==day && entry.issue == FarmContestEntryIssue::Eligible
            ? FarmContestSubmissionStatus::Ready : FarmContestSubmissionStatus::Ineligible;
    }

    [[nodiscard]] static const FarmEconomySystem::HarvestRecord* MatchReservation(
        const FarmEconomySystem& economy,int id,std::uint64_t generation) noexcept {
        const auto* row=economy.GetContestReservation();
        return row && row->id==id && generation==economy.GetInventoryGeneration() ? row : nullptr;
    }

    // Validate a value transaction before replacing live inventory and bumping its generation.
    [[nodiscard]] static bool Submit(FarmEconomySystem& economy, int day, int expectedRecordId,
        std::uint64_t expectedGeneration) noexcept {
        if (expectedGeneration != economy.GetInventoryGeneration() || expectedRecordId <= 0 ||
            expectedRecordId != economy.GetContestReservationId() || Evaluate(economy,day) != FarmContestSubmissionStatus::Ready)
            return false;
        const auto* record = economy.GetContestReservation();
        const auto judge = FarmContestJudgeSystem::Evaluate(record, kFarmContestSubmissionRulesV1);
        if (!judge.IsValid()) return false;
        auto next = economy.CaptureSnapshot();
        const int crop = farm::ToCropSlot(record->quality.crop);
        if (crop < 0 || next.cropCounts[crop] < 1 || next.cropValues[crop] < record->quality.salePrice) return false;
        next.contestResults[Slot(day)] = {*record, day, judge.qualityPoints, judge.sizePoints};
        --next.cropCounts[crop];
        next.cropValues[crop] -= record->quality.salePrice;
        std::size_t index = 0;
        while (index < next.harvestRecordCount && next.harvestRecords[index].id != expectedRecordId) ++index;
        if (index == next.harvestRecordCount) return false;
        for (std::size_t i = index + 1; i < next.harvestRecordCount; ++i) next.harvestRecords[i-1] = next.harvestRecords[i];
        next.harvestRecords[--next.harvestRecordCount] = {};
        next.contestReservationId = 0;
        return economy.RestoreSnapshot(next);
    }
private:
    static int Slot(int day) noexcept {
        for (std::size_t i = 0; i < FarmContestEntrySystem::kContestDays.size(); ++i)
            if (day == FarmContestEntrySystem::kContestDays[i]) return static_cast<int>(i);
        return -1;
    }
};
