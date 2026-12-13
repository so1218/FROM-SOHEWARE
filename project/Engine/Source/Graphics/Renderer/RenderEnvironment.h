#pragma once

namespace FS
{

class GraphicsDevice;
class CommandManager;
class PSOManager;
class RootSignatureManager;
class TextureLoader;
class SRVManager;
class LightManager;
class GlobalConstants;
class PostEffectManager; 
class RenderStatistics;

struct RenderEnvironment
{
    GraphicsDevice* device = nullptr;
    CommandManager* commandManager = nullptr;
    PSOManager* psoManager = nullptr;
    RootSignatureManager* rootSignatureManager = nullptr;
    TextureLoader* textureLoader = nullptr;
    SRVManager* srvManager = nullptr;
    LightManager* lightManager = nullptr;
    GlobalConstants* globalConstants = nullptr;
    PostEffectManager* postEffectManager = nullptr;
    // 描画の数を数える
    // null なら数えない
    RenderStatistics* statistics = nullptr;
};

}
