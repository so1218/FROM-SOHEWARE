#include "pch.h"
#include "ParameterStore.h"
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

// 見つからないときと型が違うときは、開発用のエラーを出してdefaultValueを返す
template <typename T>
T GetValueOrDefault(const ParameterStore& parameterStore, const std::vector<std::string>& groupPath, const std::string& key, T defaultValue)
{
    const ParameterStore::Group* group = parameterStore.FindGroup(groupPath);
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
// 長さに上限を作らないよう、足りなくなったらImGuiにstd::stringを広げさせて編集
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

ParameterStore& ParameterStore::GetInstance()
{
    static ParameterStore instance;
    return instance;
}

void ParameterStore::Update()
{
#ifdef ENABLE_IMGUI
    if (!ImGui::Begin(EditorWindowName::kParameterStore))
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
    for (auto& [groupName, group] : topLevelGroups_)
    {

        DrawGroupRecursive({ groupName }, group);

        ImGui::Separator();
    }

    ImGui::End();
#endif
}

void ParameterStore::DrawGroupRecursive(const std::vector<std::string>& groupPath, Group& group)
{
#ifdef ENABLE_IMGUI
    const std::string& groupName = groupPath.back();

    if (ImGui::TreeNode(groupName.c_str()))
    {
        std::string saveButtonLabel = std::format("セーブ");
        if (ImGui::Button(saveButtonLabel.c_str()))
        {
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

        for (auto& [itemName, value] : group.items)
        {
            std::string label = itemName;

            if (value.type() == typeid(int32_t))
            {
                int32_t* typedValue = std::any_cast<int32_t>(&value);
                ImGui::DragInt(label.c_str(), typedValue, static_cast<float>(dragSensitivity_));
            }
            else if (value.type() == typeid(float))
            {
                float* typedValue = std::any_cast<float>(&value);
                ImGui::DragFloat(label.c_str(), typedValue, dragSensitivity_);
            }
            else if (value.type() == typeid(bool))
            {
                bool* typedValue = std::any_cast<bool>(&value);
                ImGui::Checkbox(label.c_str(), typedValue);
            }
            else if (value.type() == typeid(Vector2))
            {
                Vector2* typedValue = std::any_cast<Vector2>(&value);
                ImGui::DragFloat2(label.c_str(), reinterpret_cast<float*>(typedValue), dragSensitivity_);
            }
            else if (value.type() == typeid(Vector3))
            {
                Vector3* typedValue = std::any_cast<Vector3>(&value);
                ImGui::DragFloat3(label.c_str(), reinterpret_cast<float*>(typedValue), dragSensitivity_);
            }
            else if (value.type() == typeid(Vector4))
            {
                Vector4* typedValue = std::any_cast<Vector4>(&value);
                ImGui::ColorEdit4(label.c_str(), reinterpret_cast<float*>(typedValue));
            }
            else if (value.type() == typeid(std::string))
            {
                std::string* typedValue = std::any_cast<std::string>(&value);
                InputString(label.c_str(), typedValue);
            }
        }

        ImGui::Spacing();

        for (auto& [subGroupName, subGroup] : group.subGroups)
        {
            std::vector<std::string> nextGroupPath = groupPath;
            nextGroupPath.push_back(subGroupName);
            DrawGroupRecursive(nextGroupPath, subGroup);
        }

        ImGui::TreePop();
    }
#endif
}

void ParameterStore::CreateGroup(const std::vector<std::string>& groupPath)
{
    if (groupPath.empty()) return;

    Group* current = &topLevelGroups_[groupPath[0]];
    for (size_t i = 1; i < groupPath.size(); ++i)
    {
        current = &current->subGroups[groupPath[i]];
    }
}

int32_t ParameterStore::GetIntValue(const std::vector<std::string>& groupPath, const std::string& key)
{
    return GetValueOrDefault<int32_t>(*this, groupPath, key, 0);
}

float ParameterStore::GetFloatValue(const std::vector<std::string>& groupPath, const std::string& key)
{
    return GetValueOrDefault<float>(*this, groupPath, key, 0.0f);
}

bool ParameterStore::GetBoolValue(const std::vector<std::string>& groupPath, const std::string& key)
{
    return GetValueOrDefault<bool>(*this, groupPath, key, false);
}

Vector2 ParameterStore::GetVector2Value(const std::vector<std::string>& groupPath, const std::string& key)
{
    return GetValueOrDefault<Vector2>(*this, groupPath, key, Vector2{});
}

Vector3 ParameterStore::GetVector3Value(const std::vector<std::string>& groupPath, const std::string& key)
{
    return GetValueOrDefault<Vector3>(*this, groupPath, key, Vector3{});
}

Vector4 ParameterStore::GetVector4Value(const std::vector<std::string>& groupPath, const std::string& key)
{
    return GetValueOrDefault<Vector4>(*this, groupPath, key, Vector4{});
}

std::string ParameterStore::GetStringValue(const std::vector<std::string>& groupPath, const std::string& key)
{
    const Group* group = FindGroup(groupPath);
    if (!group)
    {
        return "";
    }

    auto itItem = group->items.find(key);

    if (itItem == group->items.end())
    {
        return "";
    }

    try
    {
        return std::any_cast<std::string>(itItem->second);
    }
    catch (const std::bad_any_cast&)
    {
        return "";
    }
}

const ParameterStore::Group* ParameterStore::FindGroup(const std::vector<std::string>& groupPath) const
{
    if (groupPath.empty()) return nullptr;

    auto it = topLevelGroups_.find(groupPath[0]);
    if (it == topLevelGroups_.end()) return nullptr;

    const Group* current = &it->second;
    for (size_t i = 1; i < groupPath.size(); ++i)
    {
        auto subGroupIterator = current->subGroups.find(groupPath[i]);
        if (subGroupIterator == current->subGroups.end()) return nullptr;
        current = &subGroupIterator->second;
    }
    return current;
}

std::any ParameterStore::GetAnyValue(const std::vector<std::string>& groupPath, const std::string& key) const
{
    const Group* group = FindGroup(groupPath);
    if (!group)
    {
        return {};
    }
    auto itItem = group->items.find(key);
    return itItem != group->items.end() ? itItem->second : std::any{};
}

void ParameterStore::SetAnyValue(const std::vector<std::string>& groupPath, const std::string& key, const std::any& value)
{
    FindOrCreateGroup(groupPath).items[key] = value;
}

std::optional<std::any> ParameterStore::LoadSavedValue(const std::vector<std::string>& groupPath, const std::string& key) const
{
    const std::unordered_map<std::string, std::any> savedValues = LoadSavedGroup(groupPath);
    auto it = savedValues.find(key);
    if (it == savedValues.end())
    {
        return std::nullopt;
    }
    return it->second;
}

std::unordered_map<std::string, std::any> ParameterStore::LoadSavedGroup(const std::vector<std::string>& groupPath) const
{
    std::unordered_map<std::string, std::any> savedValues;
    if (groupPath.empty())
    {
        return savedValues;
    }

    std::ifstream ifs(kDirectoryPath + groupPath[0] + ".json");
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

    // LoadFileと同じく、先頭のグループ名が無ければルートに直接値があるものとして読む
    auto itTop = root.find(groupPath[0]);
    const json* node = itTop != root.end() ? &*itTop : &root;
    for (size_t i = 1; i < groupPath.size(); ++i)
    {
        auto subGroupIterator = node->find(groupPath[i]);
        if (subGroupIterator == node->end() || !subGroupIterator->is_object())
        {
            return savedValues;
        }
        node = &*subGroupIterator;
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

std::optional<std::any> ParameterStore::JsonToAny(const json& value)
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

ParameterStore::Group& ParameterStore::FindOrCreateGroup(const std::vector<std::string>& groupPath)
{
    assert(!groupPath.empty());
    Group* current = &topLevelGroups_[groupPath[0]];
    for (size_t i = 1; i < groupPath.size(); ++i)
    {
        current = &current->subGroups[groupPath[i]];
    }
    return *current;
}

void ParameterStore::SaveFile(const std::vector<std::string>& groupPath)
{
    if (groupPath.empty())
    {
        return;
    }

    // ファイル名は先頭のグループ名で決まり、{"Player", "Stage1"}ならPlayer.json
    const std::string& topLevelName = groupPath[0];
    std::string filePathString = kDirectoryPath + topLevelName + ".json";
    std::filesystem::path filePath = filePathString;

    Group* targetGroup = &topLevelGroups_[topLevelName];
    for (size_t i = 1; i < groupPath.size(); ++i)
    {
        auto it = targetGroup->subGroups.find(groupPath[i]);
        if (it == targetGroup->subGroups.end())
        {
            assert(false && "Group path not found in memory.");
            return;
        }
        targetGroup = &it->second;
    }

    // ほかのグループの値を消さないよう、今のファイルを読んでから一部だけ書きかえる
    json rootJson;
    std::ifstream ifs(filePath);
    if (ifs.is_open())
    {
        rootJson = json::parse(ifs, nullptr, false);
        ifs.close();

        // 読めないまま書くと、ファイルにあったほかのグループの値が消えるので、保存しない
        if (rootJson.is_discarded())
        {
            DevError::Report(std::format("{} の JSON が壊れているので、保存しなかった\nマージでぶつかった印などが残っていないか確認する", filePathString));
            return;
        }
    }

    // 途中の階層が無ければ、[]が作る
    json* currentJsonNode = &rootJson[topLevelName];
    for (size_t i = 1; i < groupPath.size(); ++i)
    {
        currentJsonNode = &(*currentJsonNode)[groupPath[i]];
    }

    *currentJsonNode = GroupToJson(*targetGroup);

    std::filesystem::path directory = filePath.parent_path();
    if (!std::filesystem::exists(directory))
    {
        std::filesystem::create_directories(directory);
    }

    std::ofstream ofs(filePath);

    if (ofs.fail())
    {
        DevError::Report(std::format("{} を開けなかったので、保存しなかった\n読み取り専用になっていないか、ほかのアプリで開いていないか確認する", filePathString));
        return;
    }
    ofs << std::setw(4) << rootJson << std::endl;
    ofs.close();
    LOG_INFO("調整値を保存した: {}", filePathString);
}

void ParameterStore::SaveAllFiles()
{
    for (const auto& [topLevelName, group] : topLevelGroups_)
    {
        SaveFile({ topLevelName });
    }

    statusMessage_ = std::format("全{}ファイルをセーブ(最終)", topLevelGroups_.size());
}

json ParameterStore::GroupToJson(const Group& group)
{
    json j;

    for (const auto& [key, value] : group.items)
    {
        if (value.type() == typeid(int32_t))
        {
            j[key] = std::any_cast<int32_t>(value);
        }
        else if (value.type() == typeid(float))
        {
            j[key] = std::any_cast<float>(value);
        }
        else if (value.type() == typeid(bool))
        {
            j[key] = std::any_cast<bool>(value);
        }
        else if (value.type() == typeid(Vector2))
        {
            Vector2 v = std::any_cast<Vector2>(value);
            j[key] = { v.x, v.y };
        }
        else if (value.type() == typeid(Vector3))
        {
            Vector3 v = std::any_cast<Vector3>(value);
            j[key] = { v.x, v.y, v.z };
        }
        else if (value.type() == typeid(Vector4))
        {
            Vector4 v = std::any_cast<Vector4>(value);
            j[key] = { v.x, v.y, v.z, v.w };
        }
        else if (value.type() == typeid(std::string))
        {
            j[key] = std::any_cast<std::string>(value);
        }
        else
        {
            DevError::Report(std::format("\"{}\" は保存できない型なので、保存しなかった\nGroupToJson にその型を足す", key));
        }
    }

    for (const auto& [subGroupName, subGroup] : group.subGroups)
    {
        j[subGroupName] = GroupToJson(subGroup);
    }

    return j;
}

void ParameterStore::LoadFiles()
{
    std::filesystem::path directory = kDirectoryPath;
    size_t loadedCount = 0;

    if (!std::filesystem::exists(directory))
    {
        return;
    }

    // フォルダの中も読む
    for (const auto& entry : std::filesystem::recursive_directory_iterator(directory))
    {
        if (!entry.is_regular_file()) continue;

        const std::filesystem::path& filePath = entry.path();
        if (filePath.extension() != ".json") continue;

        std::string filename = filePath.stem().string();

        // 名前に.があるときは、最初の.までをグループ名にする
        size_t dotIndex = filename.find('.');
        if (dotIndex != std::string::npos)
        {
            filename.resize(dotIndex);
        }

        const std::filesystem::path folder = std::filesystem::relative(filePath.parent_path(), directory);
        if (!folder.empty() && folder != ".")
        {
            filename = folder.generic_string() + "/" + filename;
        }

        LoadFile(filename);
        ++loadedCount;
    }

    LOG_INFO("調整値のファイルを {} 個読んだ", loadedCount);
}

void ParameterStore::LoadFile(const std::string& groupName)
{
    std::string filePath = kDirectoryPath + groupName + ".json";
    std::ifstream ifs(filePath);
    if (ifs.fail())
    {
        DevError::Report(std::format("{} を開けなかったので、読まなかった\nほかのアプリで開いていないか確認する", filePath));
        return;
    }

    // 壊れたJSONが1つあっても、起動は止めない
    const json root = json::parse(ifs, nullptr, false);
    ifs.close();
    if (root.is_discarded())
    {
        DevError::Report(std::format("{} の JSON が壊れているので、読まなかった\nマージでぶつかった印などが残っていないか確認する", filePath));
        return;
    }

    auto itGroup = root.find(groupName);
    // ファイル名のグループが無いときは、ルートに直接値が書いてあるものとして読む
    if (itGroup == root.end())
    {
        if (!root.empty())
        {
            LoadGroupRecursive({ groupName }, root);
        }
        return;
    }

    LoadGroupRecursive({ groupName }, *itGroup);
}

void ParameterStore::LoadGroupRecursive(const std::vector<std::string>& groupPath, const json& jGroup)
{
    for (auto it = jGroup.begin(); it != jGroup.end(); ++it)
    {
        const std::string& key = it.key();
        const json& value = it.value();

        if (value.is_object())
        {
            std::vector<std::string> nextGroupPath = groupPath;
            nextGroupPath.push_back(key);
            LoadGroupRecursive(nextGroupPath, value);
        }
        else if (std::optional<std::any> item = JsonToAny(value))
        {
            // 保存されている値を読むときも、同じJsonToAnyで型を決める
            SetAnyValue(groupPath, key, *item);
        }
    }
}

void ParameterStore::RemoveGroup(const std::string& groupName)
{
    auto it = topLevelGroups_.find(groupName);
    if (it != topLevelGroups_.end())
    {
        topLevelGroups_.erase(it);
    }
}

void ParameterStore::ClearGroup(const std::vector<std::string>& groupPath)
{
    if (groupPath.empty()) return;

    auto itTop = topLevelGroups_.find(groupPath[0]);
    if (itTop == topLevelGroups_.end()) return;

    Group* current = &itTop->second;

    for (size_t i = 1; i < groupPath.size(); ++i)
    {
        auto subGroupIterator = current->subGroups.find(groupPath[i]);
        if (subGroupIterator == current->subGroups.end()) return;
        current = &subGroupIterator->second;
    }

    current->items.clear();
    current->subGroups.clear();
}

}
