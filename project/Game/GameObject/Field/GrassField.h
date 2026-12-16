#pragma once
#include "Engine.h"
#include "GameObject.h"
#include "PropertyBinder.h"
#include "GrassSystem.h"
#include "Terrain.h"

/// 地形の上に草を生やし、延焼の設定を渡して、その位置に草があるかを答える
class GrassField : public FS::GameObject
{
public:
    GrassField(FS::Engine* engine, FS::Terrain* terrain, const std::string& groupName);

    void Initialize() override;
    void Update() override;
    void Draw() override;
    void DebugGui() override;

    /// その位置に草が生えているか
    bool IsGrassAt(float worldX, float worldZ) const;

private:
    void GenerateGrass();
    /// 密度マップをCPUでも読めるように持っておく
    void LoadDensityMapForQuery();
    float SampleQueryDensity(float u, float v) const;

private:
    FS::Engine* engine_;
    FS::Terrain* terrain_ = nullptr;

    std::unique_ptr<FS::GrassSystem> grassSystem_;
    std::unique_ptr<FS::PropertyBinder> binder_;

    // 生成に使う設定
    int maxGrassCount_ = 300000;
    float gridSpacing_ = 0.5f;
    float baseScale_ = 1.0f;

    float minHeight_ = 0.8f;
    float maxHeight_ = 1.5f;
    float minWidth_ = 0.8f;
    float maxWidth_ = 1.5f;

    std::string densityMapName_ = "white1x1";
    /// 密度マップがこの値以上の所に生やす
    float densityThreshold_ = 0.5f;
    uint32_t densityMapHandle_ = 0;

    std::string windMapName_ = "noise_39";
    uint32_t windMapHandle_ = 0;

    bool needsRegenerate_ = true;

    GrassGenerationData generatedData_{};
    std::vector<float> queryDensities_;
    uint32_t queryWidth_ = 0;
    uint32_t queryHeight_ = 0;
    /// 最後に生成したときの地形の形
    uint32_t generatedTerrainVersion_ = 0;
};