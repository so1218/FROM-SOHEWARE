#include "pch.h"
#include "GlobalVariables.h"
#include "EditorWindowName.h"
#include "PropertyBinder.h"
#include "DevError.h"
#include "Logger.h"

namespace FS
{

namespace
{

std::string JoinPath(const std::vector<std::string>& groupPath, const std::string& key)
{
	std::string path;
	for (const std::string& name : groupPath)
	{
		path += name + "/";
	}
	return path + key;
}

// 見つからないときと型が違うときは、開発用のエラーを出して defaultValue を返す
template <typename T>
T GetValueOrDefault(const GlobalVariables& globalVariables, const std::vector<std::string>& groupPath, const std::string& key, T defaultValue)
{
	const GlobalVariables::Group* group = globalVariables.FindGroup(groupPath);
	if (!group || !group->items.contains(key))
	{
		DevError::Report(std::format("パラメータ \"{}\" が無いので、コードの初期値を使う\nJSON にその項目があるか、名前が合っているか確認する", JoinPath(groupPath, key)));
		return defaultValue;
	}

	const std::any& stored = group->items.at(key);
	if (const T* value = std::any_cast<T>(&stored))
	{
		return *value;
	}

	if constexpr (std::is_same_v<T, float>)
	{
		if (const int32_t* value = std::any_cast<int32_t>(&stored))
		{
			return static_cast<float>(*value);
		}
	}
	DevError::Report(std::format("パラメータ \"{}\" の型がコードと JSON で違うので、コードの初期値を使う\nJSON の値をコードと同じ型にする", JoinPath(groupPath, key)));
	return defaultValue;
}

#ifdef ENABLE_IMGUI
// 長さに上限を作らないよう、足りなくなったら ImGui に std::string を広げさせて編集
bool InputString(const char* label, std::string* text)
{
	auto resize = [](ImGuiInputTextCallbackData* data) -> int
		{
			if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
			{
				auto* resizedText = static_cast<std::string*>(data->UserData);
				resizedText->resize(data->BufTextLen);
				data->Buf = resizedText->data();
			}
			return 0;
		};
	return ImGui::InputText(label, text->data(), text->capacity() + 1, ImGuiInputTextFlags_CallbackResize, resize, text);
}
#endif

}

GlobalVariables& GlobalVariables::GetInstance()
{
	static GlobalVariables instance;
	return instance;
}

void GlobalVariables::Update()
{
#ifdef ENABLE_IMGUI
	if (!ImGui::Begin(EditorWindowName::kGlobalVariables))
	{
		ImGui::End();
		return;
	}

	if (ImGui::Button("すべての変更を保存"))
	{
		SaveAllFiles();
	}
	ImGui::SameLine();
	PropertyBinder::DrawRevertToSavedButton({}, "すべてを最後に保存した値に戻す");
	PropertyBinder::DrawUndoBulkRevertButton();

	if (!statusMessage_.empty())
	{
		ImGui::SameLine();
		ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.5f, 1.0f), "%s", statusMessage_.c_str());
	}

	ImGui::Separator();

	if (ImGui::TreeNode("ドラッグの感度設定"))
	{
		ImGui::DragFloat("感度", &dragSensitivity_, 0.01f, 0.001f, 10.0f, "%.3f");
		ImGui::TreePop();
	}
	ImGui::Separator();

	// トップレベルグループをツリーとして表示
	for (auto& [groupName, group] : datas_)
	{

		DrawGroupRecursive({ groupName }, group);

		ImGui::Separator();
	}

	ImGui::End();
#endif
}

void GlobalVariables::DrawGroupRecursive(const std::vector<std::string>& groupPath, Group& group)
{
#ifdef ENABLE_IMGUI
	// groupPathの末尾が現在のグループ名
	const std::string& groupName = groupPath.back();

	if (ImGui::TreeNode(groupName.c_str()))
	{
		// セーブボタン
		// このグループ階層だけを保存
		std::string saveButtonLabel = std::format("セーブ");
		if (ImGui::Button(saveButtonLabel.c_str()))
		{
			// 新しい階層パスで保存するSaveFileを呼び出す
			SaveFile(groupPath);
			statusMessage_ = std::format("{}.json をセーブ(最終)", groupPath[0]);
		}
		ImGui::SameLine();
		PropertyBinder::DrawRevertToSavedButton(groupPath, "最後に保存した値に戻す");
		if (!statusMessage_.empty())
		{
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.5f, 1.0f), "%s", statusMessage_.c_str());
		}

		// items を表示
		for (auto& [itemName, value] : group.items)
		{
			std::string label = itemName;

			if (value.type() == typeid(int32_t)) {
				int32_t* ptr = std::any_cast<int32_t>(&value);
				ImGui::DragInt(label.c_str(), ptr, (float)dragSensitivity_);
			}
			else if (value.type() == typeid(float)) {
				float* ptr = std::any_cast<float>(&value);
				ImGui::DragFloat(label.c_str(), ptr, dragSensitivity_);
			}
			else if (value.type() == typeid(bool)) {
				bool* ptr = std::any_cast<bool>(&value);
				ImGui::Checkbox(label.c_str(), ptr);
			}
			else if (value.type() == typeid(Vector2)) {
				Vector2* ptr = std::any_cast<Vector2>(&value);
				ImGui::DragFloat2(label.c_str(), reinterpret_cast<float*>(ptr), dragSensitivity_);
			}
			else if (value.type() == typeid(Vector3)) {
				Vector3* ptr = std::any_cast<Vector3>(&value);
				ImGui::DragFloat3(label.c_str(), reinterpret_cast<float*>(ptr), dragSensitivity_);
			}
			else if (value.type() == typeid(Vector4)) {
				Vector4* ptr = std::any_cast<Vector4>(&value);
				ImGui::ColorEdit4(label.c_str(), reinterpret_cast<float*>(ptr));
			}
			else if (value.type() == typeid(std::string)) {
				std::string* ptr = std::any_cast<std::string>(&value);
				InputString(label.c_str(), ptr);
			}
		}

		ImGui::Spacing();

		// サブグループを再帰的に描画
		for (auto& [subGroupName, subGroup] : group.subGroups)
		{
			// 次の階層パスを作成して再帰呼び出し
			std::vector<std::string> nextGroupPath = groupPath;
			nextGroupPath.push_back(subGroupName);
			DrawGroupRecursive(nextGroupPath, subGroup);
		}

		ImGui::TreePop();
	}
#endif
}

void GlobalVariables::CreateGroup(const std::vector<std::string>& groupPath)
{
	if (groupPath.empty()) return;

	Group* current = &datas_[groupPath[0]];
	for (size_t i = 1; i < groupPath.size(); ++i)
	{
		current = &current->subGroups[groupPath[i]];
	}
}

int32_t GlobalVariables::GetIntValue(const std::vector<std::string>& groupPath, const std::string& key)
{
	return GetValueOrDefault<int32_t>(*this, groupPath, key, 0);
}

float GlobalVariables::GetFloatValue(const std::vector<std::string>& groupPath, const std::string& key)
{
	return GetValueOrDefault<float>(*this, groupPath, key, 0.0f);
}

bool GlobalVariables::GetBoolValue(const std::vector<std::string>& groupPath, const std::string& key)
{
	return GetValueOrDefault<bool>(*this, groupPath, key, false);
}

Vector2 GlobalVariables::GetVector2Value(const std::vector<std::string>& groupPath, const std::string& key)
{
	return GetValueOrDefault<Vector2>(*this, groupPath, key, Vector2{});
}

Vector3 GlobalVariables::GetVector3Value(const std::vector<std::string>& groupPath, const std::string& key)
{
	return GetValueOrDefault<Vector3>(*this, groupPath, key, Vector3{});
}

Vector4 GlobalVariables::GetVector4Value(const std::vector<std::string>& groupPath, const std::string& key)
{
	return GetValueOrDefault<Vector4>(*this, groupPath, key, Vector4{});
}

std::string GlobalVariables::GetStringValue(const std::vector<std::string>& groupPath, const std::string& key)
{
	// グループ検索
	const Group* group = FindGroup(groupPath);
	// グループ自体がない場合は空文字を返す
	if (!group) 
	{
		return "";
	}

	// アイテム検索
	auto itItem = group->items.find(key);

	// アイテムが見つからない場合も空文字を返す
	if (itItem == group->items.end()) {
		return "";
	}

	// 値のキャスト
	try
	{
		return std::any_cast<std::string>(itItem->second);
	}
	catch (const std::bad_any_cast&)
	{
		return "";
	}
}

const GlobalVariables::Group* GlobalVariables::FindGroup(const std::vector<std::string>& groupPath) const
{
	if (groupPath.empty()) return nullptr;

	auto it = datas_.find(groupPath[0]);
	if (it == datas_.end()) return nullptr;

	const Group* current = &it->second;
	for (size_t i = 1; i < groupPath.size(); ++i)
	{
		auto itSub = current->subGroups.find(groupPath[i]);
		if (itSub == current->subGroups.end()) return nullptr;
		current = &itSub->second;
	}
	return current;
}

std::any GlobalVariables::GetAnyValue(const std::vector<std::string>& groupPath, const std::string& key) const
{
	const Group* group = FindGroup(groupPath);
	if (!group)
	{
		return {};
	}
	auto itItem = group->items.find(key);
	return itItem != group->items.end() ? itItem->second : std::any{};
}

void GlobalVariables::SetAnyValue(const std::vector<std::string>& groupPath, const std::string& key, const std::any& value)
{
	FindOrCreateGroup(groupPath).items[key] = value;
}

std::optional<std::any> GlobalVariables::LoadSavedValue(const std::vector<std::string>& groupPath, const std::string& key) const
{
	const std::unordered_map<std::string, std::any> savedValues = LoadSavedGroup(groupPath);
	auto it = savedValues.find(key);
	if (it == savedValues.end())
	{
		return std::nullopt;
	}
	return it->second;
}

std::unordered_map<std::string, std::any> GlobalVariables::LoadSavedGroup(const std::vector<std::string>& groupPath) const
{
	std::unordered_map<std::string, std::any> savedValues;
	if (groupPath.empty())
	{
		return savedValues;
	}

	std::ifstream ifs(kDirectoryPath_ + groupPath[0] + ".json");
	if (!ifs.is_open())
	{
		return savedValues;
	}
	// 書きかけのファイルなどで読めなくても、ゲームは止めない
	const json root = json::parse(ifs, nullptr, false);
	if (root.is_discarded())
	{
		return savedValues;
	}

	// LoadFile と同じく、先頭のグループ名が無ければルートに直接値があるものとして読む
	auto itTop = root.find(groupPath[0]);
	const json* node = itTop != root.end() ? &*itTop : &root;
	for (size_t i = 1; i < groupPath.size(); ++i)
	{
		auto itSub = node->find(groupPath[i]);
		if (itSub == node->end() || !itSub->is_object())
		{
			return savedValues;
		}
		node = &*itSub;
	}

	for (auto it = node->begin(); it != node->end(); ++it)
	{
		if (it->is_object())
		{
			continue;
		}
		if (std::optional<std::any> value = JsonToAny(*it))
		{
			savedValues[it.key()] = *value;
		}
	}
	return savedValues;
}

std::optional<std::any> GlobalVariables::JsonToAny(const json& value)
{
	if (value.is_number_integer())
	{
		return std::any(value.get<int32_t>());
	}
	if (value.is_number_float())
	{
		return std::any(static_cast<float>(value.get<double>()));
	}
	if (value.is_boolean())
	{
		return std::any(value.get<bool>());
	}
	if (value.is_string())
	{
		return std::any(value.get<std::string>());
	}
	if (value.is_array())
	{
		if (value.size() == 2)
		{
			return std::any(Vector2{ value[0], value[1] });
		}
		if (value.size() == 3)
		{
			return std::any(Vector3{ value[0], value[1], value[2] });
		}
		if (value.size() == 4)
		{
			return std::any(Vector4{ value[0], value[1], value[2], value[3] });
		}
	}
	return std::nullopt;
}

GlobalVariables::Group& GlobalVariables::FindOrCreateGroup(const std::vector<std::string>& groupPath)
{
	assert(!groupPath.empty());
	Group* current = &datas_[groupPath[0]];
	for (size_t i = 1; i < groupPath.size(); ++i)
	{
		current = &current->subGroups[groupPath[i]];
	}
	return *current;
}

void GlobalVariables::SaveFile(const std::vector<std::string>& groupPath)
{
	if (groupPath.empty()) {
		return; // パスが空なら何もしない
	}

	// ファイル名はパスの先頭要素から決まる ({"Player", "Stage1"} -> "Player.json")
	const std::string& topLevelName = groupPath[0];
	std::string filePathStr = kDirectoryPath_ + topLevelName + ".json";
	std::filesystem::path filePath = filePathStr;

	// プログラム内のメモリから更新対象のGroupオブジェクトを見つける
	Group* targetGroup = &datas_[topLevelName];
	for (size_t i = 1; i < groupPath.size(); ++i) {
		auto it = targetGroup->subGroups.find(groupPath[i]);
		if (it == targetGroup->subGroups.end())
		{
			assert(false && "Group path not found in memory.");
			return;
		}
		targetGroup = &it->second;
	}

	// 既存のJSONファイルを読み込む（なければ新しく作る）
	json rootJson;
	std::ifstream ifs(filePath);
	if (ifs.is_open()) {
		// ファイルが存在すれば、その内容を読み込む
		rootJson = json::parse(ifs, nullptr, false);
		ifs.close();

		// 読めないまま書くと、ファイルにあったほかのグループの値が消えるので、保存しない
		if (rootJson.is_discarded())
		{
			DevError::Report(std::format("{} の JSON が壊れているので、保存しなかった\nマージでぶつかった印などが残っていないか確認する", filePathStr));
			return;
		}
	}

	// JSONデータ内で、更新したい階層まで移動する
	//    (途中の階層がなければ自動的に作られる)
	json* currentJsonNode = &rootJson[topLevelName];
	for (size_t i = 1; i < groupPath.size(); ++i) {
		currentJsonNode = &(*currentJsonNode)[groupPath[i]];
	}

	// メモリ上のGroupをJSONに変換し、対象の階層を丸ごと上書きする
	*currentJsonNode = GroupToJson(*targetGroup);

	// パスからディレクトリ部分を取得し、存在しなければ作成する
	std::filesystem::path dir = filePath.parent_path();
	if (!std::filesystem::exists(dir))
	{
		std::filesystem::create_directories(dir);
	}

	// ファイルを開く
	std::ofstream ofs(filePath);

	if (ofs.fail()) {
		DevError::Report(std::format("{} を開けなかったので、保存しなかった\n読み取り専用になっていないか、ほかのアプリで開いていないか確認する", filePathStr));
		return;
	}
	ofs << std::setw(4) << rootJson << std::endl;
	ofs.close();
	LOG_INFO("調整値を保存した: {}", filePathStr);
}

void GlobalVariables::SaveAllFiles()
{
	// datas_の内容をすべて処理する
	for (const auto& [topLevelName, group] : datas_)
	{
		// 各ファイルを丸ごと保存する
		SaveFile({ topLevelName });
	}

	// ユーザーに完了を通知
	statusMessage_ = std::format("全{}ファイルをセーブ(最終)", datas_.size());
}

json GlobalVariables::GroupToJson(const Group& group)
{
	json j;

	// items を JSON に変換
	for (const auto& [key, value] : group.items)
	{
		if (value.type() == typeid(int32_t)) {
			j[key] = std::any_cast<int32_t>(value);
		}
		else if (value.type() == typeid(float)) {
			j[key] = std::any_cast<float>(value);
		}
		else if (value.type() == typeid(bool)) {
			j[key] = std::any_cast<bool>(value);
		}
		else if (value.type() == typeid(Vector2)) {
			Vector2 v = std::any_cast<Vector2>(value);
			j[key] = { v.x, v.y };
		}
		else if (value.type() == typeid(Vector3)) {
			Vector3 v = std::any_cast<Vector3>(value);
			j[key] = { v.x, v.y, v.z };
		}
		else if (value.type() == typeid(Vector4)) {
			Vector4 v = std::any_cast<Vector4>(value);
			j[key] = { v.x, v.y, v.z, v.w };
		}
		else if (value.type() == typeid(std::string)) {
			j[key] = std::any_cast<std::string>(value);
		}
		else {
			DevError::Report(std::format("\"{}\" は保存できない型なので、保存しなかった\nGroupToJson にその型を足す", key));
		}
	}

	// subGroups を再帰的に JSON に変換
	for (const auto& [subGroupName, subGroup] : group.subGroups)
	{
		j[subGroupName] = GroupToJson(subGroup);
	}

	return j;
}

void GlobalVariables::LoadFiles()
{
	std::filesystem::path dir = kDirectoryPath_;
	size_t loadedCount = 0;

	if (!std::filesystem::exists(dir))
	{
		return;
	}

	// フォルダの中も読む
	for (const auto& entry : std::filesystem::recursive_directory_iterator(dir))
	{
		if (!entry.is_regular_file()) continue;

		const std::filesystem::path& filePath = entry.path();
		if (filePath.extension() != ".json") continue;

		std::string filename = filePath.stem().string();

		// ドットがある場合、最初のドット以降はカット
		size_t dotPos = filename.find('.');
		if (dotPos != std::string::npos)
		{
			filename = filename.substr(0, dotPos);
		}

		const std::filesystem::path folder = std::filesystem::relative(filePath.parent_path(), dir);
		if (!folder.empty() && folder != ".")
		{
			filename = folder.generic_string() + "/" + filename;
		}

		LoadFile(filename);
		++loadedCount;
	}

	LOG_INFO("調整値のファイルを {} 個読んだ", loadedCount);
}

void GlobalVariables::LoadFile(const std::string& groupName)
{
	std::string filePath = kDirectoryPath_ + groupName + ".json";
	std::ifstream ifs(filePath);
	if (ifs.fail())
	{
		DevError::Report(std::format("{} を開けなかったので、読まなかった\nほかのアプリで開いていないか確認する", filePath));
		return;
	}

	// 壊れた JSON が 1 つあっても、起動は止めない
	const json root = json::parse(ifs, nullptr, false);
	ifs.close();
	if (root.is_discarded())
	{
		DevError::Report(std::format("{} の JSON が壊れているので、読まなかった\nマージでぶつかった印などが残っていないか確認する", filePath));
		return;
	}

	auto itGroup = root.find(groupName);
	// グループが見つからない場合は、ルート全体を読み込む
	if (itGroup == root.end())
	{
		// JSONファイルのルートに直接データがある場合
		if (!root.empty())
		{
			LoadGroupRecursive({ groupName }, root);
		}
		return;
	}

	// 最上位グループ名から再帰的に読み込み開始
	LoadGroupRecursive({ groupName }, *itGroup);
}

void GlobalVariables::LoadGroupRecursive(const std::vector<std::string>& groupPath, const json& jGroup)
{
	for (auto it = jGroup.begin(); it != jGroup.end(); ++it)
	{
		const std::string& key = it.key();
		const json& value = it.value();

		if (value.is_object())
		{
			// サブグループの場合は再帰的に処理
			std::vector<std::string> nextGroupPath = groupPath;
			nextGroupPath.push_back(key);
			LoadGroupRecursive(nextGroupPath, value);
		}
		else if (std::optional<std::any> item = JsonToAny(value))
		{
			// 値は型に合わせて入れる
			// 保存されている値を読むときも同じ変換を使う
			SetAnyValue(groupPath, key, *item);
		}
	}
}

void GlobalVariables::RemoveGroup(const std::string& groupName)
{
	// datas_から該当するグループを削除
	auto it = datas_.find(groupName);
	if (it != datas_.end()) {
		datas_.erase(it);
	}
}

void GlobalVariables::ClearGroup(const std::vector<std::string>& groupPath)
{
	if (groupPath.empty()) return;

	// トップレベルの検索
	auto itTop = datas_.find(groupPath[0]);
	if (itTop == datas_.end()) return; // 存在しなければ何もしない

	Group* current = &itTop->second;

	// 指定された階層まで潜る
	for (size_t i = 1; i < groupPath.size(); ++i)
	{
		auto itSub = current->subGroups.find(groupPath[i]);
		if (itSub == current->subGroups.end()) return; // 途中で見つからなければ終了
		current = &itSub->second;
	}

	// 対象グループの中身をすべて消去
	current->items.clear();
	current->subGroups.clear();
}

}