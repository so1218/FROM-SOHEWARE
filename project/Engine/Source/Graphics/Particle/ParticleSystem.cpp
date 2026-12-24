#include "pch.h"
#include "ParticleSystem.h"
#include "DevError.h"
#include "Engine.h"
#include "MathUtils.h"
#include "TimeManager.h"
#include "ParticleEmitter.h"
#include "ParticleEditor.h"
#include "ParticleConfigManager.h"
#include "TextureManager.h"
#include "ImGuiManager.h"
#include "EnvironmentManager.h"

#include "externals/FastNoiseLite.h"

namespace FS
{

namespace
{
    FastNoiseLite gNoiseGen;
}

ParticleSystem::ParticleSystem(Engine* engine)
{
    engine_ = engine;

    editor_ = std::make_unique<ParticleEditor>(this, engine_);
    configManager_ = std::make_unique<ParticleConfigManager>(this);
}

ParticleSystem::~ParticleSystem() = default;

void ParticleSystem::Initialize()
{
    configManager_->LoadAllParticleDefinitions();

    for (auto& [name, definition] : definitions_)
    {
        definition.particleConfig.RefreshResources();
    }
}

void ParticleSystem::SpawnParticle(
    const WorldTransform& transform,
    const std::string& presetName,
    float lifetime,
    const WorldTransform* attractionTarget)
{
    if (particles_.size() >= engine_->GetRendererManager()->GetMaxParticleCount()) return;

    const auto& config = GetConfig(presetName);

    // 見えない粒は出さず、粒の上限を使わない
    uint32_t startA = (config.colorOverLifetime.startColor) & 0xFF;
    uint32_t endA = (config.colorOverLifetime.endColor) & 0xFF;
    bool isAlphaInvisible = (startA < 5 && endA < 5);

    bool isStartScaleZero = (config.sizeOverLifetime.startScale.x <= 0.0f || config.sizeOverLifetime.startScale.y <= 0.0f);
    bool isEndScaleZero = (config.sizeOverLifetime.endScale.x <= 0.0f || config.sizeOverLifetime.endScale.y <= 0.0f);
    bool isScaleInvisible = (isStartScaleZero && isEndScaleZero);

    if (!config.trail.enabled && (isAlphaInvisible || isScaleInvisible)) return;

    ParticleState particle;
    particle.config = &config;

    Vector3 localOffset = config.shape.GetInitialPositionOffset();
    Matrix4x4 transformMatrix = Matrix4x4::MakeAffine(transform.scale_, transform.rotation_, { 0.0f, 0.0f, 0.0f });
    Vector3 worldOffset = transformMatrix.TransformVector(localOffset);

    particle.transform.translation_ = transform.translation_ + worldOffset;
    particle.initialPosition = particle.transform.translation_;

    if (config.velocity.enabled)
    {
        Vector3 localVelocity = config.velocity.GetInitialVelocity();
        particle.velocity = transform.rotation_.RotateVector(localVelocity);
    }

    particle.color = config.colorOverLifetime.enabled ? config.colorOverLifetime.Evaluate(0.0f) : config.baseColor;
    particle.transform.scale_ = config.sizeOverLifetime.enabled ? config.sizeOverLifetime.Evaluate(0.0f) : Vector3{ 1.0f, 1.0f, 1.0f };

    if (config.rotation.enabled)
    {
        const auto& rotationConfig = config.rotation;
        Vector3 startRotation = {
            Math::RandomFloat(rotationConfig.minStartRotation.x, rotationConfig.maxStartRotation.x),
            Math::RandomFloat(rotationConfig.minStartRotation.y, rotationConfig.maxStartRotation.y),
            Math::RandomFloat(rotationConfig.minStartRotation.z, rotationConfig.maxStartRotation.z)
        };

        particle.rotation = {
            Math::ToRadians(startRotation.x),
            Math::ToRadians(startRotation.y),
            Math::ToRadians(startRotation.z)
        };

        if (rotationConfig.isBillboard)
        {
            float angularVelocityZ = Math::RandomFloat(rotationConfig.minAngularVelocity2D, rotationConfig.maxAngularVelocity2D);
            particle.currentAngularVelocity = { 0.0f, 0.0f, angularVelocityZ };
        }
        else
        {
            // 最初のフレームから初期角度の向きで描く
            particle.transform.rotation_ = Quaternion::FromEuler(particle.rotation);
            particle.currentAngularVelocity = {
                Math::RandomFloat(rotationConfig.minAngularVelocity3D.x, rotationConfig.maxAngularVelocity3D.x),
                Math::RandomFloat(rotationConfig.minAngularVelocity3D.y, rotationConfig.maxAngularVelocity3D.y),
                Math::RandomFloat(rotationConfig.minAngularVelocity3D.z, rotationConfig.maxAngularVelocity3D.z)
            };
        }
    }

    particle.lifetime = lifetime;
    particle.age = 0.0f;
    particle.attractionTarget = attractionTarget;
    particle.trailSeed = Math::RandomFloat(0.0f, 1000.0f);

    particles_.push_back(std::move(particle));
}

std::unique_ptr<ParticleEmitter> ParticleSystem::CreateEmitter(const std::string& presetName, std::source_location location)
{
    if (definitions_.find(presetName) == definitions_.end())
    {
        // 名前を打ち間違えても新しいプリセットができるだけで動いてしまうので、気付けるように知らせる
        DevError::Report(std::format("パーティクルのプリセット \"{}\" がないので、初期設定で新しく作った\n名前を打ち間違えていないか確認する", presetName), location);
        definitions_[presetName] = ParticleDefinition();
        configManager_->SaveParticleDefinitionToJson(presetName);
    }

    const auto& definition = definitions_.at(presetName);
    const auto& emitterConfig = definition.emitterConfig;

    auto emitter = std::make_unique<ParticleEmitter>();
    emitter->presetName_ = presetName;
    emitter->Initialize(emitterConfig);

    return emitter;
}

void ParticleSystem::Update()
{
    auto it = emitters_.begin();
    while (it != emitters_.end())
    {
        auto& emitter = *it;
        if (emitter->isDead_)
        {
            it = emitters_.erase(it);
            continue;
        }
        emitter->Update(*this);
        ++it;
    }

    float deltaTime = TimeManager::GetInstance().GetDeltaTime();
    float totalTime = TimeManager::GetInstance().GetTotalTime();

    auto envManager = &EnvironmentManager::GetInstance();
    Vector2 globalWindDirection = envManager->GetWindDirection();
    float globalWindSpeed = envManager->GetWindSpeed();
    Vector3 baseWindVelocity = { globalWindDirection.x * globalWindSpeed, 0.0f, globalWindDirection.y * globalWindSpeed };

    gNoiseGen.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);

    for (size_t i = 0; i < particles_.size(); )
    {
        ParticleState& particleState = particles_[i];

        if (!particleState.config)
        {
            particles_[i] = std::move(particles_.back());
            particles_.pop_back();
            continue;
        }

        const ParticleConfig& config = *particleState.config;

        particleState.age += deltaTime;

        bool isExpired = (particleState.age >= particleState.lifetime);
        bool isTrailEmpty = particleState.trailHistory.empty();
        bool shouldDelete = config.trail.enabled ? (isExpired && isTrailEmpty) : isExpired;

        // 最後の粒と入れかえて消すので、順番は変わる
        if (shouldDelete)
        {
            particles_[i] = std::move(particles_.back());
            particles_.pop_back();
            continue;
        }

        if (!isExpired)
        {
            float lifeRatio = particleState.lifetime > 0.0f ? (particleState.age / particleState.lifetime) : 1.0f;

            if (config.noise.enabled)
            {
                const auto& noiseConfig = config.noise;
                gNoiseGen.SetFrequency(noiseConfig.frequency);

                float scroll = totalTime * noiseConfig.scrollSpeed;
                Vector3 samplePosition = particleState.transform.translation_;
                samplePosition.y -= scroll;

                Vector3 noiseForce = { 0.0f, 0.0f, 0.0f };

                if (noiseConfig.type == NoiseModule::NoiseType::Curl)
                {
                    const float sampleOffset = 0.01f;
                    float n1 = gNoiseGen.GetNoise(samplePosition.x, samplePosition.y + sampleOffset, samplePosition.z);
                    float n2 = gNoiseGen.GetNoise(samplePosition.x, samplePosition.y - sampleOffset, samplePosition.z);
                    float n3 = gNoiseGen.GetNoise(samplePosition.x, samplePosition.y, samplePosition.z + sampleOffset);
                    float n4 = gNoiseGen.GetNoise(samplePosition.x, samplePosition.y, samplePosition.z - sampleOffset);
                    float n5 = gNoiseGen.GetNoise(samplePosition.x + sampleOffset, samplePosition.y, samplePosition.z);
                    float n6 = gNoiseGen.GetNoise(samplePosition.x - sampleOffset, samplePosition.y, samplePosition.z);

                    noiseForce.x = (n1 - n2) - (n3 - n4);
                    noiseForce.y = (n3 - n4) - (n5 - n6);
                    noiseForce.z = (n5 - n6) - (n1 - n2);
                }
                else
                {
                    if (noiseConfig.separateAxes)
                    {
                        noiseForce.x = gNoiseGen.GetNoise(samplePosition.x, samplePosition.y, samplePosition.z);
                        noiseForce.y = gNoiseGen.GetNoise(samplePosition.x + 100.0f, samplePosition.y + 100.0f, samplePosition.z + 100.0f);
                        noiseForce.z = gNoiseGen.GetNoise(samplePosition.x + 200.0f, samplePosition.y + 200.0f, samplePosition.z + 200.0f);
                    }
                    else
                    {
                        float noiseValue = gNoiseGen.GetNoise(samplePosition.x, samplePosition.y, samplePosition.z);
                        noiseForce = { noiseValue, noiseValue, noiseValue };
                    }
                }

                particleState.velocity += noiseForce * noiseConfig.strength * deltaTime;
            }

            if (config.physics.enabled)
            {
                particleState.velocity += config.physics.gravity * deltaTime;

                if (config.physics.affectedByWind && globalWindSpeed > 0.0f)
                {
                    particleState.velocity += baseWindVelocity * config.physics.windInfluence * deltaTime;
                }

                particleState.velocity *= (1.0f - config.physics.drag * deltaTime);
            }

            if (config.attraction.enabled)
            {
                Vector3 targetPosition = particleState.attractionTarget ?
                    (particleState.attractionTarget->translation_ + config.attraction.offset) :
                    config.attraction.target;

                Vector3 directionToTarget = targetPosition - particleState.transform.translation_;
                particleState.velocity += directionToTarget.Normalize() * config.attraction.strength * deltaTime;
            }

            particleState.transform.translation_ += particleState.velocity * deltaTime;

            if (config.rotation.enabled)
            {
                Vector3 angularVelocity = particleState.currentAngularVelocity;

                if (config.rotation.isBillboard)
                {
                    particleState.rotation.x = 0.0f;
                    particleState.rotation.y = 0.0f;
                    particleState.rotation.z += Math::ToRadians(angularVelocity.z) * deltaTime;
                }
                else
                {
                    Vector3 velocityRadians = {
                        Math::ToRadians(angularVelocity.x),
                        Math::ToRadians(angularVelocity.y),
                        Math::ToRadians(angularVelocity.z)
                    };
                    particleState.rotation += velocityRadians * deltaTime;

                    particleState.transform.rotation_ = Quaternion::FromEuler(particleState.rotation);
                }
            }

            if (config.colorOverLifetime.enabled)
            {
                particleState.color = config.colorOverLifetime.Evaluate(lifeRatio);
            }

            if (config.sizeOverLifetime.enabled)
            {
                particleState.transform.scale_ = config.sizeOverLifetime.Evaluate(lifeRatio);
            }
        }

        if (config.trail.enabled)
        {
            Vector3 currentPosition = particleState.transform.translation_;

            if (!isExpired)
            {
                bool shouldAdd = particleState.trailHistory.empty();
                if (!shouldAdd)
                {
                    Vector3 lastPosition = particleState.trailHistory.back().position;
                    float distanceSquared = (currentPosition - lastPosition).LengthSq();
                    if (distanceSquared >= config.trail.minVertexDistance * config.trail.minVertexDistance)
                    {
                        shouldAdd = true;
                    }
                }

                if (shouldAdd)
                {
                    TrailPoint newPoint;
                    newPoint.position = currentPosition;
                    newPoint.rotation = particleState.transform.rotation_;
                    newPoint.time = particleState.age;
                    particleState.trailHistory.push_back(newPoint);
                }
            }

            while (!particleState.trailHistory.empty())
            {
                float timeAlive = particleState.age - particleState.trailHistory.front().time;
                if (timeAlive > config.trail.lifetime)
                {
                    particleState.trailHistory.pop_front();
                }
                else
                {
                    break;
                }
            }
        }

        if (!isExpired && !ShouldSkipDraw(particleState))
        {
            engine_->GetRendererManager()->SubmitParticleInstance(
                particleState.transform,
                Math::ColorVectorToUint32(particleState.color),
                config.texture.textureHandle,
                particleState.rotation.z,
                config.blendMode,
                config.rotation.isBillboard,
                config.intensity
            );
        }

        ++i;
    }
}

ParticleEmitter* ParticleSystem::SpawnEmitter(const std::string& presetName, std::source_location location)
{
    std::unique_ptr<ParticleEmitter> emitter = CreateEmitter(presetName, location);
    ParticleEmitter* rawEmitter = emitter.get();
    AddEmitter(std::move(emitter));
    return rawEmitter;
}

void ParticleSystem::AddEmitter(std::unique_ptr<ParticleEmitter> emitter)
{
    emitters_.push_back(std::move(emitter));
}

void ParticleSystem::Draw()
{
    for (const auto& particle : particles_)
    {
        if (!particle.config || !particle.config->trail.enabled) continue;
        if (particle.trailHistory.size() < 2) continue;

        std::vector<TrailPoint> drawPoints;
        drawPoints.reserve(particle.trailHistory.size() + 1);

        for (const auto& tp : particle.trailHistory)
        {
            drawPoints.push_back(tp);
        }

        // 跡の点は少し動いてから足すので、今の位置もつないで先端を粒に合わせる
        if (particle.age < particle.lifetime)
        {
            drawPoints.push_back({ particle.transform.translation_, particle.transform.rotation_, particle.age });
        }

        engine_->GetRendererManager()->SubmitTrail(drawPoints, particle.config->trail, particle.trailSeed);
    }

}

void ParticleSystem::DebugGui(bool* isOpen)
{
    editor_->ShowEditor(isOpen);
}

void ParticleSystem::ReleaseAttractionTarget(const WorldTransform* target)
{
    if (!target) return;

    // 寿命を終わらせて次の更新で消す
    for (ParticleState& particle : particles_)
    {
        if (particle.attractionTarget == target)
        {
            particle.attractionTarget = nullptr;
            particle.age = particle.lifetime;
        }
    }
}

void ParticleSystem::Clear()
{
    particles_.clear();

    emitters_.clear();

    // エディターのプレビューも一緒に消えたので、覚えているポインターを捨てる
    editor_->OnEmittersCleared();
}

std::vector<std::string> ParticleSystem::GetPresetNames() const
{
    std::vector<std::string> names;
    names.reserve(definitions_.size());
    for (const auto& [name, def] : definitions_)
    {
        names.push_back(name);
    }
    return names;
}

bool ParticleSystem::ShouldSkipDraw(const ParticleState& particle) const
{
    if (!particle.config) return true;

    const auto& config = *particle.config;

    uint32_t startA = (config.colorOverLifetime.startColor) & 0xFF;
    uint32_t endA = (config.colorOverLifetime.endColor) & 0xFF;
    if (startA < 5 && endA < 5) return true;

    bool isStartScaleZero = (config.sizeOverLifetime.startScale.x == 0.0f || config.sizeOverLifetime.startScale.y == 0.0f);
    bool isEndScaleZero = (config.sizeOverLifetime.endScale.x == 0.0f || config.sizeOverLifetime.endScale.y == 0.0f);
    if (isStartScaleZero && isEndScaleZero) return true;

    return false;
}

}
