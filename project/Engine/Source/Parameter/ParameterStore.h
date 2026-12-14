#pragma once
#include "Vector.h"

namespace FS
{

using json = nlohmann::json;

/// 調整値をグループごとに持ち、Assets/Data/ParameterStore の JSON に読み書きする
class ParameterStore
{
public:
	/// 項目
	struct Item
	{
		/// 項目の値
		std::variant<int32_t, float, bool, Vector2, Vector3, Vector4> value;
	};

	/// グループ
	struct Group
	{
		std::unordered_map<std::string, std::any> items;
		std::unordered_map<std::string, Group> subGroups;

		Group() = default;
	};

	/// シングルトンのインスタンスを取得
	static ParameterStore& GetInstance();

	/// グループの作成
	void CreateGroup(const std::vector<std::string>& groupPath);

	// 値の取得
	int32_t GetIntValue(const std::vector<std::string>& groupPath, const std::string& key);
	float GetFloatValue(const std::vector<std::string>& groupPath, const std::string& key);
	bool GetBoolValue(const std::vector<std::string>& groupPath, const std::string& key);
	Vector2 GetVector2Value(const std::vector<std::string>& groupPath, const std::string& key);
	Vector3 GetVector3Value(const std::vector<std::string>& groupPath, const std::string& key);
	Vector4 GetVector4Value(const std::vector<std::string>& groupPath, const std::string& key);
	std::string GetStringValue(const std::vector<std::string>& groupPath, const std::string& key);

	/// グループ階層をたどる関数
	const Group* FindGroup(const std::vector<std::string>& groupPath) const;

	// 型を問わずに値を読み書き
	std::any GetAnyValue(const std::vector<std::string>& groupPath, const std::string& key) const;
	void SetAnyValue(const std::vector<std::string>& groupPath, const std::string& key, const std::any& value);
	/// ファイルに保存されている値を読む
	std::optional<std::any> LoadSavedValue(const std::vector<std::string>& groupPath, const std::string& key) const;
	/// そのグループに保存されている値を全部読む
	std::unordered_map<std::string, std::any> LoadSavedGroup(const std::vector<std::string>& groupPath) const;

	/// 値のセット
	template <typename T>
	void SetValue(const std::vector<std::string>& groupPath, const std::string& key, const T& value);

	/// 項目の追加
	template <typename T>
	void AddItem(const std::vector<std::string>& groupPath, const std::string& key, const T& value);

	/// 毎フレーム処理
	void Update();

	/// ファイルに書き出し
	/// 階層パスを受け取り、JSONファイルの一部だけを更新する
	void SaveFile(const std::vector<std::string>& groupPath);
	void SaveAllFiles();

	/// ディレクトリの全ファイル読み込み
	void LoadFiles();

	void RemoveGroup(const std::string& groupName);

	/// グループの内容をすべてクリアする関数
	void ClearGroup(const std::vector<std::string>& groupPath);

private:
	/// ネスとしたグループに対して値をセットさせる関数
	Group& FindOrCreateGroup(const std::vector<std::string>& groupPath);

	/// 再帰描画関数
	void DrawGroupRecursive(const std::vector<std::string>& groupPath, Group& group);

	/// GroupをJSON に変換する再帰関数を作る
	json GroupToJson(const Group& group);

	/// ファイルから読み込む
	void LoadFile(const std::string& groupName);

	/// 再帰的にグループを読み込む関数
	void LoadGroupRecursive(const std::vector<std::string>& groupPath, const json& jGroup);

	/// JSON の 1 つの値を、読み込みと同じ型の std::any にする
	/// 対応していない形なら std::nullopt
	static std::optional<std::any> JsonToAny(const json& value);

	/// コンストラクタをprivateにし、外部からの直接生成を禁止
	ParameterStore() = default;
	/// デストラクタをprivateにし、外部からの直接削除を禁止
	~ParameterStore() = default;

	/// コピーコンストラクタを禁止
	ParameterStore(const ParameterStore&) = delete;
	/// コピー代入演算子を禁止
	ParameterStore& operator=(const ParameterStore&) = delete;

	/// 全データ
	std::map<std::string, Group> datas_;

	/// グローバル変数の保存先ファイルパス
	const std::string kDirectoryPath_ = "Assets/Data/ParameterStore/";

	// ドラッグの感度
	int dragSensitivityInt_ = 1;
	float dragSensitivity_ = 0.1f;
	float dragSensitivityVector3_ = 0.1f;

	/// 画面表示用のステータスメッセージ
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

	Group* current = &datas_[groupPath[0]];

	for (size_t i = 1; i < groupPath.size(); ++i) {
		current = &current->subGroups[groupPath[i]];
	}

	if (current->items.find(key) == current->items.end())
	{
		current->items[key] = value;
	}
}

}