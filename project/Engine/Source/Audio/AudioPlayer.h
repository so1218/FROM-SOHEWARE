#pragma once
#include "Vector3.h"
#include "AudioDefinition.h"

namespace FS
{

struct AudioInstance
{
    IXAudio2SourceVoice* voice = nullptr;
    std::string name;

    uint32_t channels = 0;       // 1 はモノラル、2 はステレオ
    bool is3D = false;
    Vector3 position = {};
    float maxDistance = 100.0f;  // これより離れると聞こえない
    bool isLoop = false;
    bool isWorldSound = true;    // false は UI の音で、世界の音の大きさとこもり具合の影響を受けない
};

struct Sound3DSettings
{
    float volume = 1.0f;         // 1 が元の大きさ
    float maxDistance = 100.0f;  // これより離れると聞こえない
    bool isLoop = false;
};

class AudioPlayer
{
public:
    static AudioPlayer& GetInstance()
    {
        static AudioPlayer instance;
        return instance;
    }

    AudioPlayer(const AudioPlayer&) = delete;
    AudioPlayer& operator=(const AudioPlayer&) = delete;

    // 同じ名前がもうあるときは何もしない
    void Load(const std::string& name, const std::wstring& filePath);

    // 鳴らす関数の戻り値は Stop などに渡すハンドルで、鳴らせなかったときは -1
    // volume は 1 が元の大きさ

    // 1 回だけ鳴らす
    int Play(const std::string& name, float volume = 1.0f, std::source_location location = std::source_location::current());
    // 止めるまで繰り返し鳴らす
    int PlayLoop(const std::string& name, float volume = 1.0f, std::source_location location = std::source_location::current());
    // 世界の音の大きさやこもり具合の影響を受けない、UI の音を鳴らす
    int PlayUI(const std::string& name, float volume = 1.0f, std::source_location location = std::source_location::current());
    // UI の音を止めるまで繰り返し鳴らす
    int PlayUILoop(const std::string& name, float volume = 1.0f, std::source_location location = std::source_location::current());

    // UI 以外の音の大きさ (0 ~ 1)
    void SetWorldVolume(float volume);
    // UI 以外の音のこもり具合 (0 は元のまま、1 で一番こもる)
    void SetWorldMuffle(float amount);
    float GetWorldVolume() const { return worldVolume_; }
    float GetWorldMuffle() const { return worldMuffle_; }

    // もう止まっているハンドルを渡しても何もしない
    void Stop(int handleID);

    void StopAll();
    // 世界の音のうち、1 回だけ鳴らしている音を止める
    void StopWorldOneShotSounds();

    // 世界の音として BGM を繰り返し鳴らす
    // 同じ名前の BGM がもう鳴っていれば、鳴らし直さずにそのハンドルを返す
    int PlayBgm(const std::string& name, float volume = 1.0f, std::source_location location = std::source_location::current());
    void StopBgm(const std::string& name);

    bool IsPlaying(int handleID);
    bool HasSound(const std::string& name) const { return audioDataMap_.contains(name); }

    // 毎フレーム呼び、鳴り終わった音を消して、3D の音の左右と大きさを付け直す
    void Update();

    // 聞く位置と向き (ふつうはカメラ)
    void SetListener(const Vector3& pos, const Vector3& front, const Vector3& up);
    // シーンを切り替えたときに呼び、新しいカメラの位置が来るまで 3D の音を鳴らさない
    void InvalidateListener() { hasListener_ = false; }

    // position から聞こえるように鳴らす (聞く位置は SetListener で渡したもの)
    int Play3D(const std::string& name, const Vector3& position, const Sound3DSettings& settings = {},
        std::source_location location = std::source_location::current());

    // 鳴らしたあとに音源を動かす
    void SetEmitterPosition(int handleID, const Vector3& position);

    void SetVolume(int handleID, float volume);

private:
    AudioPlayer() {}
    ~AudioPlayer() { StopAll(); }

    // ボイスを作ってバッファを積み、鳴らさずに登録する
    int CreateInstance(const std::string& name, bool isLoop, float volume, const std::source_location& location, bool isWorldSound = true);
    // 鳴らし始め、失敗したら登録ごと消す
    int StartInstance(int handleID);
    // リスナーとの位置関係から、左右の振り分けと距離による減衰を掛ける
    void Apply3D(AudioInstance& instance);

    std::unordered_map<std::string, AudioData> audioDataMap_;

    // キーはハンドル
    std::map<int, AudioInstance> activeVoices_;

    // BGM の名前ごとの、鳴っているハンドル
    std::unordered_map<std::string, int> uniqueHandles_;

    int nextHandleID_ = 0;

    float worldVolume_ = 1.0f;
    float worldMuffle_ = 0.0f;

    X3DAUDIO_LISTENER listener_ = {};
    // カメラの位置を受け取るまでは、前のシーンの位置や向きのない状態で 3D の音を計算しない
    bool hasListener_ = false;
};

}