#pragma once
#include "math/Struct.h"
namespace farm::land {
inline constexpr Vector4 skyHorizon{.79f,.83f,.69f,1},skyZenith{.19f,.48f,.69f,1};
inline constexpr Vector3 sunlight{-.36f,.91f,.21f};
struct LandscapeLight {Vector4 horizon=skyHorizon,zenith=skyZenith;Vector3 sun=sunlight;float exposure=1.f;bool markTarget=false;};
}
