#pragma once

namespace FS
{
class Engine;
class BaseScene;
class Fade;

/// シーンを名前で登録し、フェードを挟んで切り替える
class SceneManager
{
public:
    /// Fade と BaseScene は前方宣言だけなので、コンストラクタとデストラクタは中身が見える .cpp で作る
    SceneManager();
    ~SceneManager();

    void Initialize(Engine* engine);
    void Finalize();
    void Update();
    void Draw();
    void DebugGui();

    /// シーンを作る関数を、シーンの名前で登録する
    void RegisterScene(const std::string& sceneName, std::function<std::unique_ptr<BaseScene>()> factory);
    /// コンストラクタが Engine* だけを受け取るシーンを登録する
    template <typename SceneType>
    void RegisterScene(const std::string& sceneName)
    {
        RegisterScene(sceneName, [this]() { return std::make_unique<SceneType>(engine_); });
    }

    /// 最初のシーンを作り、フェードインで始める
    void SetInitialScene(const std::string& sceneName);

    /// 画面を暗くしてから、sceneName のシーンを新しく作って切り替える
    void RequestSceneChange(const std::string& sceneName);
    /// 今のシーンを作り直す
    void RequestSceneReload();
    /// 切り替えを頼まれてから、暗転して明るくなりきるまで true
    bool IsTransitioning() const { return transition_ != Transition::None || nextSceneName_.has_value(); }

    /// 登録順のシーン名一覧 (デバッグ UI 用)
    const std::vector<std::string>& GetSceneNames() const { return sceneOrder_; }
    BaseScene* GetCurrentScene() const { return currentScene_.get(); }

private:
    enum class Transition
    {
        None,
        FadeOut,
        FadeIn,
    };

    /// 古いシーンを終わらせ、sceneName のシーンを作って始める
    void ChangeScene(const std::string& sceneName);

    Engine* engine_ = nullptr;

    std::map<std::string, std::function<std::unique_ptr<BaseScene>()>> sceneFactories_;
    std::vector<std::string> sceneOrder_;

    std::unique_ptr<BaseScene> currentScene_;
    /// 前のフレームの描画が古いシーンの物を使っているかもしれないので、捨てるのは次のフレームの頭
    std::unique_ptr<BaseScene> retiredScene_;
    std::optional<std::string> nextSceneName_;

    Transition transition_ = Transition::None;
    std::unique_ptr<Fade> fade_;
};

}
