#pragma once
#include "ParameterStore.h"
#include "MathUtils.h"
#include "Structures.h"
#include "ModelManager.h"
#include "TextureManager.h"

namespace FS
{

class Model;
class AnimationModel;
class Sprite;
class Text;
class Engine;

/// メンバー変数をParameterStoreの値につなぎ、保存とImGuiの表示をまとめて扱う
class PropertyBinder
{
public:
    template <typename... Args>
    PropertyBinder(Engine* engine, Args&&... args)
        : engine_(engine),
        groupPath_{ std::string(std::forward<Args>(args))... }
    {
        ParameterStore::GetInstance().CreateGroup(groupPath_);
        // まとめて元に戻すときに探せるよう、作られているPropertyBinderを覚えておく
        GetInstances().push_back(this);
    }
    ~PropertyBinder();

    /// 覚えているアドレスがずれないよう、コピーと移動はしない
    PropertyBinder(const PropertyBinder&) = delete;
    PropertyBinder& operator=(const PropertyBinder&) = delete;

    /// 保存先がgroupPathから始まる項目を、まとめて最後に保存した値に戻すボタン
    static void DrawRevertToSavedButton(const std::vector<std::string>& groupPath, const char* label);
    /// ボタンを使わずに、まとめて戻す確認を開く
    /// 開いたあとは、同じgroupPathでDrawRevertToSavedPopupを毎フレーム呼ぶ
    static void OpenRevertToSavedPopup(const std::vector<std::string>& groupPath);
    static void DrawRevertToSavedPopup(const std::vector<std::string>& groupPath);
    /// まとめて戻したのを取り消すボタンで、取り消せるものがあるときだけ出す
    static void DrawUndoBulkRevertButton();
    /// すべてを戻す確認に、PropertyBinderの外で保存している物の名前を並べ、「戻す」でrevertを呼ぶ
    /// 外すときは空の関数を渡す
    static void SetRevertAllExtension(std::function<std::vector<std::string>()> collectNames, std::function<void()> revert);
    /// 保存データのウィンドウで値を変えたあとに呼び、同じ項目をBindしている変数に入れて元に戻す履歴にも入れる
    static void ApplyEditFromParameterStore(const std::vector<std::string>& groupPath, const std::string& key, const std::any& valueBefore);

    // Drawで変えた値を、変えた順に戻したりやり直したりする
    static void Undo();
    static void Redo();
    static bool CanUndo();
    static bool CanRedo();

    // 保存した値があれば、defaultValueではなくその値をptrに入れる
    // minとmaxが両方0なら、範囲を決めない
    void Bind(const std::string& key, int32_t* target, int32_t defaultValue, float speed = 1.0f, int32_t min = 0, int32_t max = 0);
    void Bind(const std::string& key, uint32_t* target, uint32_t defaultValue, float speed = 1.0f, uint32_t min = 0, uint32_t max = 0);
    void Bind(const std::string& key, float* target, float defaultValue, float speed = 0.01f, float min = 0.0f, float max = 0.0f);
    void Bind(const std::string& key, float* target, float defaultValue, float speed, float min, float max, std::function<void()> onChange);
    void Bind(const std::string& key, bool* target, bool defaultValue);
    void Bind(const std::string& key, Vector2* target, const Vector2& defaultValue, float speed = 0.01f, float min = 0.0f, float max = 0.0f);
    void Bind(const std::string& key, Vector3* target, const Vector3& defaultValue, float speed = 0.01f, float min = 0.0f, float max = 0.0f);
    void Bind(const std::string& key, Vector3* target, const Vector3& defaultValue, float speed, float min, float max, std::function<void()> onChange);
    void Bind(const std::string& key, Vector3* target, const Vector3& defaultValue, float speed, std::function<void()> onChange);
    void Bind(const std::string& key, Vector4* target, const Vector4& defaultValue, float speed = 0.01f, float min = 0.0f, float max = 0.0f);

    void BindColor(const std::string& key, Vector3* target, const Vector3& defaultValue);
    void BindColor(const std::string& key, Vector4* target, const Vector4& defaultValue);
    void BindColor(const std::string& key, uint32_t* target, uint32_t defaultValue);

    void BindBool(const std::string& key, int32_t* target, bool defaultValue);
    void BindBool(const std::string& key, uint32_t* target, bool defaultValue);
    void BindCombo(const std::string& key, int32_t* target, int32_t defaultValue, const char* items);
    /// 回転はクォータニオンで持ち、ImGuiでの編集と保存はオイラー角で行う
    void BindRotation(const std::string& key, Quaternion* rotation, float speed = 0.01f, std::function<void()> onChange = nullptr);

    void BindModelName(const std::string& key, std::string* currentModelName, const std::string& defaultName, std::function<void(const std::string&)> onChange = nullptr);
    void BindTexture(const std::string& key, const std::string& initialValue, std::function<void(const std::string&)> onValueChanged, const std::string& defaultName = "white1x1", TextureType filterType = TextureType::Albedo);
    void BindTexture(const std::string& key, std::string* currentTextureName, uint32_t* currentTextureHandle, const std::string& defaultName, TextureType filterType = TextureType::Albedo, std::function<void()> callback = nullptr);

    void BindString(const std::string& key, const std::string& defaultValue, std::function<void(const std::string&)> onChange, bool isMultiline = false);
    /// FontList.csvで読み込んだフォントから選ぶ
    void BindFontName(const std::string& key, const std::string& defaultName, std::function<void(const std::string&)> onChange);

    // groupNameを頭に付けたキーで、まとめて登録する
    void BindModel(const std::string& groupName, Model* model);
    void BindAnimationModel(const std::string& groupName, AnimationModel* model);
    void BindSprite(const std::string& groupName, Sprite* sprite);
    /// スコアのように、コードが毎フレーム書きかえる文字は、bindContentをfalseにして保存しない
    void BindTextElement(const std::string& groupName, Text* text, bool shouldBindContent = true);

    /// 値を変えたフレームはtrueを返し、項目を右クリックすると最後に保存した値か初期値に戻すメニューが出る
    bool Draw(const std::string& key, const std::string& name = "", std::source_location location = std::source_location::current());
    /// Bindした順にすべて描く
    void DrawAll();
    bool DrawModel(const std::string& groupName, const std::string& customLabel = "");
    void DrawAnimationModel(const std::string& groupName, const std::string& customLabel = "");
    void DrawSprite(const std::string& groupName, const std::string& customLabel = "");
    void DrawTextElement(const std::string& groupName, const std::string& customLabel = "");

    /// eraseDataをtrueにすると、ParameterStoreの値も消す
    void Clear(bool shouldEraseData = false);
    const std::vector<std::string>& GetGroupPath() const { return groupPath_; }

private:
    template<typename T, typename GetFunc>
    void RegisterAndLoad(const std::string& key, const T& defaultValue, T* target, GetFunc&& getFunc)
    {
        RegisterItem(key, defaultValue, target);
        *target = getFunc(&ParameterStore::GetInstance(), groupPath_, key);
    }

    template<typename T>
    void RegisterItem(const std::string& key, const T& defaultValue, T* target);

    /// keyが保存されている場所を表す文字列
    std::string DescribeKey(const std::string& key) const;

    /// ImGuiの項目に渡すラベルで、Drawが項目名を左に描いているときはIDだけにする
    std::string MakeLabel(const std::string& key, const std::string& nameOverride) const
    {
        if (isLabelDrawnSeparately_)
        {
            return "###" + key;
        }
        return (nameOverride.empty() ? key : nameOverride) + "###" + key;
    }

    void RegisterRevert(const std::string& key, std::any defaultValue, std::function<void()> applyFromStore);
    /// 右クリックのメニューを出す
    bool DrawRevertMenu(const std::string& key);
    /// ParameterStoreに値を入れ、変数にも反映する
    void ApplyStoredValue(const std::string& key, const std::any& value, bool shouldRecordUndo);
    /// 直前に描いた項目を触り始めた値と、触り終えた値を、元に戻す履歴に入れる
    void TrackEdit(const std::string& key, const std::any& valueBefore, bool isChanged);
    void PushEdit(const std::string& key, const std::any& valueBefore, const std::any& valueAfter);
    void DrawItemTooltip(const std::string& key, const std::string& displayName, bool isTruncated) const;

    void BindBoolInternal(const std::string& key, int32_t* target, bool defaultValue);
    void BindVector3Internal(const std::string& key, Vector3* target, const Vector3& defaultValue, float speed, float min, float max, std::function<void()> onChange);
    void BindMaterialProperties(const std::string& prefix, MaterialInstance* handle);

    /// 9方向のボタンで画面基準と基準点をまとめて設定する
    bool DrawAnchorPreset(const std::string& screenAnchorKey, Vector2* screenAnchor, const std::string& pivotKey, Vector2* pivot);

    template <typename ModelType>
    bool DrawMaterialUI(ModelType* targetModel, const std::string& prefix, ParameterStore* parameterStore, const std::vector<std::string>& groupPath);

private:
    Engine* engine_ = nullptr;
    std::vector<std::string> groupPath_;
    std::vector<std::string> keys_;
    std::unordered_map<std::string, std::function<bool(const std::string&)>> items_;
    /// BindRotationで、ImGuiの編集と保存に使うオイラー角
    std::map<std::string, Vector3> rotationEulers_;

    struct ModelBindInfo { Model* model = nullptr; };
    struct AnimationBindInfo { AnimationModel* model = nullptr; };
    struct TextBindInfo { Text* text = nullptr; bool shouldBindContent = true; };

    std::unordered_map<std::string, ModelBindInfo> modelBindMap_;
    std::unordered_map<std::string, AnimationBindInfo> animationBindMap_;
    std::unordered_map<std::string, Sprite*> spriteBindMap_;
    std::unordered_map<std::string, TextBindInfo> textBindMap_;

    // まとめて元に戻す
    struct SavedValueChange
    {
        PropertyBinder* binder = nullptr;
        std::string key;
        std::any savedValue;
        std::any currentValue;
    };
    static std::vector<PropertyBinder*>& GetInstances();
    /// 確認の一覧に出している、戻す予定の値
    static std::vector<SavedValueChange>& GetPendingChanges();
    /// まとめて戻す前の値
    static std::vector<SavedValueChange>& GetBulkUndo();
    static std::vector<SavedValueChange> CollectChangesFromSaved(const std::vector<std::string>& groupPath);

    // 元に戻す履歴
    struct ValueEdit
    {
        PropertyBinder* binder = nullptr;
        std::string key;
        std::any valueBefore;
        std::any valueAfter;
        /// 続けて変えた分を1つにまとめるのに使う
        int frame = 0;
    };
    static std::vector<ValueEdit>& GetUndoHistory();
    static std::vector<ValueEdit>& GetRedoHistory();
    /// 古いものから捨てる
    static constexpr size_t kMaxUndoCount = 200;
    /// ドラッグなどを始めたときの値
    std::unordered_map<std::string, std::any> editStartValues_;

    /// Drawが項目名を左に描いている間はtrue
    bool isLabelDrawnSeparately_ = false;
    /// テクスチャの選択のように自分で項目名を描く項目で、Drawはこの項目の名前を左に描かない
    std::unordered_set<std::string> selfLabeledKeys_;

    // 1つの項目を元に戻す
    struct RevertInfo
    {
        std::any defaultValue;
        std::function<void()> applyFromStore;
    };
    std::unordered_map<std::string, RevertInfo> revertInfos_;
    /// 戻す前の値
    std::unordered_map<std::string, std::any> undoValues_;
    /// 元に戻すなどで変えた項目で、次のDrawで変わったとして返す
    std::unordered_set<std::string> changedOutsideDrawKeys_;
    // メニューを開いたときにファイルから読んだ値
    std::string revertMenuKey_;
    std::optional<std::any> revertMenuSavedValue_;
};

}
