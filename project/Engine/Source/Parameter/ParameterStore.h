#pragma once
#include "Vector.h"

namespace FS
{

using json = nlohmann::json;

/// 調整値をグループごとに持ち、Assets/Data/ParameterStoreのJSONに読み書きする
class ParameterStore
{
public:
    struct Item
    {
        std::variant<int32_t, float, bool, Vector2, Vector3, Vector4> value;
    };

    /// JSONのオブジェクト1つに当たり、値と子のグループを持つ
    struct Group
    {
        std::unordered_map<std::string, std::any> items;
        std::unordered_map<std::string, Group> subGroups;

        Group() = default;
    };

    static ParameterStore& GetInstance();

    void CreateGroup(const std::vector<std::string>& groupPath);

    // 無いときと型が違うときは、開発用のエラーを出して0を返す
    // GetStringValueだけは、エラーを出さずに空の文字列を返す
    int32_t GetIntValue(const std::vector<std::string>& groupPath, const std::string& key);
    float GetFloatValue(const std::vector<std::string>& groupPath, const std::string& key);
    bool GetBoolValue(const std::vector<std::string>& groupPath, const std::string& key);
    Vector2 GetVector2Value(const std::vector<std::string>& groupPath, const std::string& key);
    Vector3 GetVector3Value(const std::vector<std::string>& groupPath, const std::string& key);
    Vector4 GetVector4Value(const std::vector<std::string>& groupPath, const std::string& key);
    std::string GetStringValue(const std::vector<std::string>& groupPath, const std::string& key);

    /// 見つからないときはnullptrを返す
    const Group* FindGroup(const std::vector<std::string>& groupPath) const;

    // 型を問わずに値を読み書き
    std::any GetAnyValue(const std::vector<std::string>& groupPath, const std::string& key) const;
    void SetAnyValue(const std::vector<std::string>& groupPath, const std::string& key, const std::any& value);
    /// 今の値ではなく、JSONファイルに保存されている値を読む
    std::optional<std::any> LoadSavedValue(const std::vector<std::string>& groupPath, const std::string& key) const;
    /// そのグループに保存されている値を全部読む
    std::unordered_map<std::string, std::any> LoadSavedGroup(const std::vector<std::string>& groupPath) const;

    /// 項目が無ければ作り、あれば上書きする
    template <typename T>
    void SetValue(const std::vector<std::string>& groupPath, const std::string& key, const T& value);

    /// 項目が無いときだけ足し、読み込んだ値は上書きしない
    template <typename T>
    void AddItem(const std::vector<std::string>& groupPath, const std::string& key, const T& value);

    /// パラメータの保存ウィンドウを出す
    void Update();

    /// 先頭のグループ名のJSONファイルのうち、groupPathの階層だけを書きかえる
    void SaveFile(const std::vector<std::string>& groupPath);
    void SaveAllFiles();

    /// 保存先のフォルダのJSONを、中のフォルダも含めてすべて読む
    void LoadFiles();

    void RemoveGroup(const std::string& groupName);

    /// 値と子のグループを消し、グループそのものは残す
    void ClearGroup(const std::vector<std::string>& groupPath);

private:
    /// 途中のグループが無ければ作る
    Group& FindOrCreateGroup(const std::vector<std::string>& groupPath);

    void DrawGroupRecursive(const std::vector<std::string>& groupPath, Group& group);

    json GroupToJson(const Group& group);

    /// groupNameは保存先のフォルダからのパスで、拡張子は付けない
    void LoadFile(const std::string& groupName);

    void LoadGroupRecursive(const std::vector<std::string>& groupPath, const json& jGroup);

    /// JSONの1つの値を読み込みと同じ型のstd::anyにし、対応していない形ならstd::nulloptを返す
    static std::optional<std::any> JsonToAny(const json& value);

    ParameterStore() = default;
    ~ParameterStore() = default;

    ParameterStore(const ParameterStore&) = delete;
    ParameterStore& operator=(const ParameterStore&) = delete;

    /// キーはJSONのファイル名
    std::map<std::string, Group> topLevelGroups_;

    static constexpr const char* kDirectoryPath = "Assets/Data/ParameterStore/";

    // ドラッグの感度
    int dragSensitivityInt_ = 1;
    float dragSensitivity_ = 0.1f;
    float dragSensitivityVector3_ = 0.1f;

    /// 保存したあとにウィンドウに出す文
    std::string statusMessage_;
};

template <typename T>
void ParameterStore::SetValue(const std::vector<std::string>& groupPath, const std::string& key, const T& value)
{
    Group& group = FindOrCreateGroup(groupPath);
    group.items[key] = value;
}

template <typename T>
void ParameterStore::AddItem(const std::vector<std::string>& groupPath, const std::string& key, const T& value)
{
    if (groupPath.empty()) return;

    Group* current = &topLevelGroups_[groupPath[0]];

    for (size_t i = 1; i < groupPath.size(); ++i)
    {
        current = &current->subGroups[groupPath[i]];
    }

    current->items.try_emplace(key, value);
}

}
