#pragma once

#include "editor/GamePlayEditorBridge.h"
#include "farm/system/FarmRuntimeContext.h"
#include "farm/system/FarmIrrigationPreviewSystem.h"

namespace farm::runtime {
// Committing a preview targets the quoted tile, not a selection changed in the meantime.
inline bool DispatchTileCommand(const FarmRuntimeContext& s, editor::GamePlayEditorCommandType type) {
    editor::GamePlayEditorCommand command{};
    command.type = type;
    command.farmGeneration = s.farmGrid.GetGeneration();
    command.farmTileIndex = type == editor::GamePlayEditorCommandType::ConfirmFarmIrrigationPreview
        ? s.farmIrrigationPreviewSystem.GetTileIndex() : s.farmGrid.GetSelectedIndex();
    return s.gamePlayEditorBridge.Execute(command);
}
}
