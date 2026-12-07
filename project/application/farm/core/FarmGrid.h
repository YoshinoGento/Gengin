#pragma once

#include "farm/core/FarmTypes.h"

#include <vector>
#include <cstdint>

namespace farm {

// Owns the board. Systems submit candidate tiles here so irrigation and health caches
// are invalidated at the same point as the edit, including when an edit is undone.
class FarmGrid {
public:
	struct Snapshot {
		int width = 0;
		int height = 0;
		int selectedX = 0;
		int selectedY = 0;
		std::vector<FarmTile> tiles;
		bool pondBank = false;
	};

	bool Initialize(int width, int height);
	[[nodiscard]] bool HasPondBank() const noexcept { return pondBank_; }
	void MoveSelection(int dx, int dy);
	bool SetSelectedIndex(int index);
	int GetWidth() const { return width_; }
	int GetHeight() const { return height_; }
	int GetTileCount() const { return static_cast<int>(tiles_.size()); }
	int GetSelectedIndex() const;

	void UpdateGrowth(float deltaTime);
	bool SelectTile(int index);

	// Null outside the board. Do not retain the borrow across initialization or snapshot restore.
	const FarmTile* GetTile(int index) const;
	const FarmTile* GetSelectedTile() const;
	// An invalid index or tile returns false without updating the board or its revisions.
	bool SetTile(int index, const FarmTile& tile);
	[[nodiscard]] static bool IsValidTile(const FarmTile& tile) noexcept;
	void CaptureSnapshot(Snapshot& output) const;
	// Undo may restore contents but not dimensions; all tiles are validated before mutation.
	bool RestoreSnapshot(const Snapshot& snapshot);
	// Explicit document/development replacement; ordinary Undo remains dimension-strict.
	bool ReplaceSnapshot(const Snapshot& snapshot);
	[[nodiscard]] uint64_t GetGeneration() const noexcept { return generation_; }
	[[nodiscard]] uint64_t GetIrrigationRevision() const noexcept { return irrigationRevision_; }
	[[nodiscard]] uint64_t GetHealthRevision() const noexcept { return healthRevision_; }

private:
	bool IsValid() const;

private:
	int width_ = 0;
	int height_ = 0;
	int selectedX_ = 0;
	int selectedY_ = 0;
	std::vector<FarmTile> tiles_;
	uint64_t generation_ = 0;
	uint64_t irrigationRevision_ = 0;
	uint64_t healthRevision_ = 0;
	bool pondBank_ = false;
};

} // namespace farm
