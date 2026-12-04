#pragma once
#include "farm/core/FarmTypes.h"

#include "farm/system/FarmToolSystem.h"

namespace farm {
class FarmGrid;
}

class FarmToolActionSystem;
class FarmEconomySystem;

namespace farm {

class FarmDebugWindow {
public:
	void Draw(
		FarmGrid& grid,
		FarmToolActionSystem& toolActionSystem, FarmEconomySystem& economySystem, CropType selectedCrop);
};

} // namespace farm
