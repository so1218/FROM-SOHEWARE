#include "pch.h"
#include "ParticleConfigManager.h" 
#include "ParticleSystem.h" 
#include "Logger.h"
#include "DevError.h"

namespace FS
{

ParticleConfigManager::ParticleConfigManager(ParticleSystem* particleSystem)
    : particleSystem_(particleSystem)
{
}

namespace
{
// JSONからプリセット1つ分を読む
void ReadDefinition(nlohmann::json& j, ParticleDefinition& definition)
{
    if (j.contains("ParticleConfig"))
    {
        auto& configJson = j["ParticleConfig"];
        auto& config = definition.particleConfig; 

        config.intensity = configJson.value("intensity", 1.0f);

        config.blendMode = static_cast<BlendMode>(configJson.value("blendMode", static_cast<int>(BlendMode::kBlendModeAdd)));

        if (configJson.contains("velocityModule"))
        {
            auto& velocityJson = configJson["velocityModule"];
            config.velocity.enabled = velocityJson.value("enabled", false);
            config.velocity.speed = velocityJson.value("speed", 1.0f);
            config.velocity.randomDirection = velocityJson.value("randomDirection", false);
            config.velocity.angleRange = velocityJson.value("angleRange", 90.0f);
            if (velocityJson.contains("direction") && velocityJson["direction"].is_array() && velocityJson["direction"].size() == 3)
            {
                config.velocity.direction = {
                    velocityJson["direction"][0].get<float>(),
                    velocityJson["direction"][1].get<float>(),
                    velocityJson["direction"][2].get<float>()
                };
            }
        }
        if (configJson.contains("physicsModule"))
        {
            auto& physJson = configJson["physicsModule"];
            config.physics.enabled = physJson.value("enabled", false);
            if (physJson.contains("gravity") && physJson["gravity"].is_array())
            {
                config.physics.gravity =
                {
                    physJson["gravity"][0].get<float>(),
                    physJson["gravity"][1].get<float>(),
                    physJson["gravity"][2].get<float>()
                };
            }
            config.physics.drag = physJson.value("drag", 0.0f);
            config.physics.affectedByWind = physJson.value("affectedByWind", false);
            config.physics.windInfluence = physJson.value("windInfluence", 1.0f);
        }

        if (configJson.contains("rotationModule"))
        {
            auto& rotationJson = configJson["rotationModule"];
            config.rotation.enabled = rotationJson.value("enabled", false);
            config.rotation.isBillboard = rotationJson.value("isBillboard", true);

            config.rotation.minAngularVelocity2D = rotationJson.value("minAngularVelocity2D", 0.0f);
            config.rotation.maxAngularVelocity2D = rotationJson.value("maxAngularVelocity2D", 0.0f);

            if (rotationJson.contains("minAngularVelocity3D")) {
                auto& values = rotationJson["minAngularVelocity3D"];
                config.rotation.minAngularVelocity3D = { values[0], values[1], values[2] };
            }
            if (rotationJson.contains("maxAngularVelocity3D")) {
                auto& values = rotationJson["maxAngularVelocity3D"];
                config.rotation.maxAngularVelocity3D = { values[0], values[1], values[2] };
            }

            if (rotationJson.contains("minStartRotation")) {
                auto& values = rotationJson["minStartRotation"];
                config.rotation.minStartRotation = { values[0], values[1], values[2] };
            }
            if (rotationJson.contains("maxStartRotation")) {
                auto& values = rotationJson["maxStartRotation"];
                config.rotation.maxStartRotation = { values[0], values[1], values[2] };
            }
        }

        if (configJson.contains("shapeModule"))
        {
            auto& shapeJson = configJson["shapeModule"];
            config.shape.enabled = shapeJson.value("enabled", true);
            config.shape.type = static_cast<ShapeModule::Type>(shapeJson.value("type", static_cast<int>(ShapeModule::Type::Point)));
            if (shapeJson.contains("radius") && shapeJson["radius"].is_array())
            {
                config.shape.radius = {
                    shapeJson["radius"][0].get<float>(),
                    shapeJson["radius"][1].get<float>(),
                    shapeJson["radius"][2].get<float>()
                };
            }
            config.shape.emitFromEdge = shapeJson.value("emitFromEdge", false);
            if (shapeJson.contains("boxSize") && shapeJson["boxSize"].is_array())
            {
                config.shape.boxSize = {
                    shapeJson["boxSize"][0].get<float>(),
                    shapeJson["boxSize"][1].get<float>(),
                    shapeJson["boxSize"][2].get<float>()
                };
            }
        }

        if (configJson.contains("textureSheetModule"))
        {
            auto& textureJson = configJson["textureSheetModule"];
            config.texture.enabled = textureJson.value("enabled", false);
            config.texture.textureName = textureJson.value("textureName", "white1x1");
        }

        if (configJson.contains("colorOverLifetimeModule"))
        {
            auto& colorJson = configJson["colorOverLifetimeModule"];
            config.colorOverLifetime.enabled = colorJson.value("enabled", false);
            config.colorOverLifetime.mode = static_cast<ColorOverLifetimeModule::Mode>(
                colorJson.value("mode", static_cast<int>(ColorOverLifetimeModule::Mode::Single))
                );
            config.colorOverLifetime.startColor = colorJson.value("startColor", 0xFFFFFFFF);
            config.colorOverLifetime.endColor = colorJson.value("endColor", 0xFFFFFF00);

            config.colorOverLifetime.startColor2 = colorJson.value("startColor2", config.colorOverLifetime.startColor);
            config.colorOverLifetime.endColor2 = colorJson.value("endColor2", config.colorOverLifetime.endColor);
        }

        if (configJson.contains("sizeOverLifetimeModule"))
        {
            auto& sizeJson = configJson["sizeOverLifetimeModule"];
            config.sizeOverLifetime.enabled = sizeJson.value("enabled", false);
            if (sizeJson.contains("startScale")) {
                config.sizeOverLifetime.startScale = { sizeJson["startScale"][0], sizeJson["startScale"][1], sizeJson["startScale"][2] };
            }
            if (sizeJson.contains("endScale")) {
                config.sizeOverLifetime.endScale = { sizeJson["endScale"][0], sizeJson["endScale"][1], sizeJson["endScale"][2] };
            }
            config.sizeOverLifetime.oscillate = sizeJson.value("oscillate", false);
            config.sizeOverLifetime.frequency = sizeJson.value("frequency", 1.0f);
        }
        if (configJson.contains("attractionModule"))
        {
            auto& attractionJson = configJson["attractionModule"];
            config.attraction.enabled = attractionJson.value("enabled", false);
            if (attractionJson.contains("target")) {
                config.attraction.target = { attractionJson["target"][0], attractionJson["target"][1], attractionJson["target"][2] };
            }
            if (attractionJson.contains("offset") && attractionJson["offset"].is_array()) {
                config.attraction.offset = {
                    attractionJson["offset"][0], attractionJson["offset"][1], attractionJson["offset"][2]
                };
            }
            config.attraction.strength = attractionJson.value("strength", 1.0f);
        }
        if (configJson.contains("trailModule"))
        {
            auto& trailJson = configJson["trailModule"];
            config.trail.enabled = trailJson.value("enabled", false);
            config.trail.lifetime = trailJson.value("lifetime", 0.5f);
            config.trail.width = trailJson.value("width", 1.0f);
            config.trail.emissiveIntensity = trailJson.value("emissiveIntensity", 1.0f);
            config.trail.minVertexDistance = trailJson.value("minVertexDistance", 0.1f);
            config.trail.textureName = trailJson.value("textureName", "white1x1");
            config.trail.jitterMode = static_cast<JitterMode>(trailJson.value("jitterMode", 0));
            config.trail.jitterStrength = trailJson.value("jitterStrength", 0.0f);
            config.trail.jitterFrequency = trailJson.value("jitterFrequency", 10.0f);
            config.trail.jitterSpeed = trailJson.value("jitterSpeed", 0.0f);
            config.trail.jitterPhase = trailJson.value("jitterPhase", 0.0f);

            config.trail.headWidthScale = trailJson.value("headWidthScale", 1.0f);
            config.trail.tailWidthScale = trailJson.value("tailWidthScale", 1.0f);

            config.trail.alignment = static_cast<TrailAlignment>(trailJson.value("alignment", 0));
            if (trailJson.contains("startColor") && trailJson["startColor"].is_array())
            {
                config.trail.startColor = {
                    trailJson["startColor"][0].get<float>(),
                    trailJson["startColor"][1].get<float>(),
                    trailJson["startColor"][2].get<float>(),
                    trailJson["startColor"][3].get<float>()
                };
            }
            if (trailJson.contains("endColor") && trailJson["endColor"].is_array())
            {
                config.trail.endColor = {
                    trailJson["endColor"][0].get<float>(),
                    trailJson["endColor"][1].get<float>(),
                    trailJson["endColor"][2].get<float>(),
                    trailJson["endColor"][3].get<float>()
                };
            }
        }
        if (configJson.contains("noiseModule"))
        {
            auto& noiseJson = configJson["noiseModule"];
            config.noise.enabled = noiseJson.value("enabled", false);
            config.noise.type = static_cast<NoiseModule::NoiseType>(noiseJson.value("type", 0));
            config.noise.strength = noiseJson.value("strength", 1.0f);
            config.noise.frequency = noiseJson.value("frequency", 0.05f);
            config.noise.scrollSpeed = noiseJson.value("scrollSpeed", 0.5f);
            config.noise.separateAxes = noiseJson.value("separateAxes", true);
        }
    }

    if (j.contains("EmitterConfig"))
    {
        auto& emitterJson = j["EmitterConfig"];
        auto& emitterConfig = definition.emitterConfig; 

        if (emitterJson.contains("position") && emitterJson["position"].is_array())
        {
            emitterConfig.position =
            {
                emitterJson["position"][0].get<float>(),
                emitterJson["position"][1].get<float>(),
                emitterJson["position"][2].get<float>()
            };
        }
        if (emitterJson.contains("followOffset") && emitterJson["followOffset"].is_array())
        {
            emitterConfig.followOffset =
            {
                emitterJson["followOffset"][0].get<float>(),
                emitterJson["followOffset"][1].get<float>(),
                emitterJson["followOffset"][2].get<float>()
            };
        }
        emitterConfig.spawnInterval = emitterJson.value("spawnInterval", 0.1f);
        emitterConfig.lifetime = emitterJson.value("lifetime", 5.0f);
        emitterConfig.amount = emitterJson.value("amount", 1);
        emitterConfig.duration = emitterJson.value("duration", 5.0f);
        emitterConfig.looping = emitterJson.value("looping", true);
        emitterConfig.playOnAwake = emitterJson.value("playOnAwake", true);
    }
}
}

void ParticleConfigManager::LoadAllParticleDefinitions()
{
    const std::string& directoryPath = particleSystem_->kConfigDirectoryPath;

    if (!std::filesystem::exists(directoryPath)) {
        LOG_WARN("パーティクルの設定のフォルダが無い: {}", directoryPath);
        return;
    }

    for (const auto& entry : std::filesystem::directory_iterator(directoryPath))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".json")
        {
            std::string presetName = entry.path().stem().string(); // ファイル名がプリセット名
            std::ifstream file(entry.path());

            if (!file.is_open()) continue;

            // 読めなかったときもプリセットは作っておく
            auto& definition = particleSystem_->definitions_[presetName];

            // 書き間違えたJSONでも落とさずに知らせる
            nlohmann::json j = nlohmann::json::parse(file, nullptr, false);
            if (j.is_discarded())
            {
                DevError::Report(std::format("パーティクルの設定を JSON として読めなかったので、初期値を使う: {}\nマージでぶつかった印などが残っていないか確認する", entry.path().generic_string()));
                continue;
            }

            try
            {
                ReadDefinition(j, definition);
            }
            catch (const nlohmann::json::exception& exception)
            {
                DevError::Report(std::format("パーティクルの設定の値が正しくない: {}\n{}", entry.path().generic_string(), exception.what()));
            }
        }
    }

    LOG_INFO("パーティクルの設定を {} 個読んだ", particleSystem_->definitions_.size());
}

void ParticleConfigManager::SaveParticleDefinitionToJson(const std::string& presetName)
{
    const auto& definition = particleSystem_->definitions_.at(presetName);
    const auto& config = definition.particleConfig;
    const auto& emitterConfig = definition.emitterConfig;

    nlohmann::json particleConfigJson =
    {
        { "intensity", config.intensity },
        { "blendMode", static_cast<int>(config.blendMode) },

        { "velocityModule",
        {
            { "enabled", config.velocity.enabled },
            { "speed", config.velocity.speed },
            { "randomDirection", config.velocity.randomDirection },
            { "angleRange", config.velocity.angleRange },
            { "direction", { config.velocity.direction.x, config.velocity.direction.y, config.velocity.direction.z }}
        }},
        { "physicsModule",
        {
            { "enabled", config.physics.enabled },
            { "gravity", { config.physics.gravity.x, config.physics.gravity.y, config.physics.gravity.z }},
            { "drag", config.physics.drag },
            { "affectedByWind", config.physics.affectedByWind },
            { "windInfluence", config.physics.windInfluence }
        }},
        { "rotationModule",
        {
            { "enabled", config.rotation.enabled },
            { "isBillboard", config.rotation.isBillboard },

            { "minAngularVelocity2D", config.rotation.minAngularVelocity2D },
            { "maxAngularVelocity2D", config.rotation.maxAngularVelocity2D },

            { "minAngularVelocity3D", { config.rotation.minAngularVelocity3D.x, config.rotation.minAngularVelocity3D.y, config.rotation.minAngularVelocity3D.z } },
            { "maxAngularVelocity3D", { config.rotation.maxAngularVelocity3D.x, config.rotation.maxAngularVelocity3D.y, config.rotation.maxAngularVelocity3D.z } },

            { "minStartRotation", { config.rotation.minStartRotation.x, config.rotation.minStartRotation.y, config.rotation.minStartRotation.z } },
            { "maxStartRotation", { config.rotation.maxStartRotation.x, config.rotation.maxStartRotation.y, config.rotation.maxStartRotation.z } },
        }},
        { "shapeModule",
        {
            { "enabled", config.shape.enabled },
            { "type", static_cast<int>(config.shape.type) },
            { "radius", { config.shape.radius.x, config.shape.radius.y, config.shape.radius.z }},
            { "emitFromEdge", config.shape.emitFromEdge },
            { "boxSize", { config.shape.boxSize.x, config.shape.boxSize.y, config.shape.boxSize.z }}
        }},
        { "textureSheetModule",
        {
            { "enabled", config.texture.enabled },
            { "textureName", config.texture.textureName },
        }},
        { "colorOverLifetimeModule",
        {
            { "enabled", config.colorOverLifetime.enabled },
            { "mode", static_cast<int>(config.colorOverLifetime.mode) },

            { "startColor", config.colorOverLifetime.startColor },
            { "endColor", config.colorOverLifetime.endColor },

            { "startColor2", config.colorOverLifetime.startColor2 },
            { "endColor2", config.colorOverLifetime.endColor2 },
        }},
        { "sizeOverLifetimeModule",
        {
            { "enabled", config.sizeOverLifetime.enabled },
            { "startScale", { config.sizeOverLifetime.startScale.x, config.sizeOverLifetime.startScale.y, config.sizeOverLifetime.startScale.z }},
            { "endScale", { config.sizeOverLifetime.endScale.x, config.sizeOverLifetime.endScale.y, config.sizeOverLifetime.endScale.z }},
            { "oscillate", config.sizeOverLifetime.oscillate },
            { "frequency", config.sizeOverLifetime.frequency }
        }},
        { "attractionModule",
        {
            { "enabled", config.attraction.enabled },
            { "target", { config.attraction.target.x, config.attraction.target.y, config.attraction.target.z }},
            { "offset", { config.attraction.offset.x, config.attraction.offset.y, config.attraction.offset.z } },
            { "strength", config.attraction.strength }
        }},
        { "trailModule",
        {
            { "enabled", config.trail.enabled },
            { "lifetime", config.trail.lifetime },
            { "width", config.trail.width },
            { "emissiveIntensity", config.trail.emissiveIntensity },
            { "minVertexDistance", config.trail.minVertexDistance },
            { "textureName", config.trail.textureName },
            { "jitterMode", static_cast<int>(config.trail.jitterMode) },
            { "jitterStrength", config.trail.jitterStrength },
            { "jitterFrequency", config.trail.jitterFrequency },
            { "jitterSpeed", config.trail.jitterSpeed },
            { "jitterPhase", config.trail.jitterPhase },
            { "headWidthScale", config.trail.headWidthScale },
            { "tailWidthScale", config.trail.tailWidthScale },
            { "alignment", static_cast<int>(config.trail.alignment) },

            { "startColor", {
                config.trail.startColor.x,
                config.trail.startColor.y,
                config.trail.startColor.z,
                config.trail.startColor.w
            }},
            { "endColor", {
                config.trail.endColor.x,
                config.trail.endColor.y,
                config.trail.endColor.z,
                config.trail.endColor.w
            }}
        }},
        { "noiseModule",
        {
            { "enabled", config.noise.enabled },
            { "type", static_cast<int>(config.noise.type) },
            { "strength", config.noise.strength },
            { "frequency", config.noise.frequency },
            { "scrollSpeed", config.noise.scrollSpeed },
            { "separateAxes", config.noise.separateAxes }
        }}
    };

    nlohmann::json emitterConfigJson =
    {
        { "position", { emitterConfig.position.x, emitterConfig.position.y, emitterConfig.position.z }},
        { "followOffset", { emitterConfig.followOffset.x, emitterConfig.followOffset.y, emitterConfig.followOffset.z }},
        { "spawnInterval", emitterConfig.spawnInterval },
        { "lifetime", emitterConfig.lifetime },
        { "amount", emitterConfig.amount },
        { "duration", emitterConfig.duration },
        { "looping", emitterConfig.looping },
        { "playOnAwake", emitterConfig.playOnAwake },
    };

    nlohmann::json rootJson =
    {
        { "ParticleConfig", particleConfigJson },
        { "EmitterConfig", emitterConfigJson }
    };

    std::string filename = particleSystem_->kConfigDirectoryPath + presetName + ".json";
    std::ofstream ofs(filename);
    if (!ofs)
    {
        DevError::Report(std::format("パーティクルの設定を保存できなかった: {}\nファイルが読み取り専用になっていないか確認する", filename));
        return;
    }

    ofs << rootJson.dump(4);
}

}