#pragma once
#include "Common/ShaderConstants.hlsli"

namespace FS
{

struct FoliageLayer
{
    std::string name; 

    std::string modelName;
    std::string albedoName = "white1x1";
    uint32_t albedoHandle = 0;

    std::string densityMapName = "white1x1"; 
    uint32_t densityMapHandle = 0;

    FoliageMaterialData material{};
    FoliageGenerationData genData{};

    /// エディターで決める上限で、実際は範囲を埋めるのに要る数を超えない
    int uiMaxInstances = 50000;
};

}
