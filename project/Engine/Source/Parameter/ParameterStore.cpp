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

void ParameterStore::DrawWindow(bool* isOpen)
{
#ifdef ENABLE_IMGUI
    if (!isOpen || !*isOpen) return;

    if (!ImGui::Begin(EditorWindowName::kParameterStore, isOpen))
    {
        ImGui::End();
        return;
    }

    if (ImGui::Button("すべての変更を保存"))
    {
        SaveChangedFiles();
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

    if (ImGui::TreeNode("ドラッグの感度"))
    {
        ImGui::DragFloat("感度", &dragSensitivity_, 0.01f, 0.001f, 10.0f, "%.3f");
        ImGui::TreePop();
    }
    ImGui::Separator();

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

    const bool isUnsaved = groupPath.size() == 1 && HasUnsavedChanges(groupName);
    const std::string nodeLabel = isUnsaved ? groupName + " *###" + groupName : groupName + "###" + groupName;
    if (ImGui::TreeNode(nodeLabel.c_str()))
    {
        if (ImGui::Button("保存"))
        {
            SaveFile(groupPath);
            statusMessage_ = std::format("{}.json を保存した", groupPath[0]);
        }
        ImGui::SameLine();
        PropertyBinder::DrawRevertToSavedButton(groupPath, "最後に保存した値に戻す");
        if (!statusMessage_.empty())
        {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.5f, 1.0f), "%s", statusMessage_.c_str());
        }

        // onChangeが項目を足すとこのループが壊れるので、変えた項目はループのあとで変数に入れる
        std::vector<std::pair<std::string, std::any>> editedItems;
        for (auto& [itemName, value] : group.items)
        {
            std::string label = itemName;
            const std::any valueBefore = value;
            bool isItemEdited = false;

            if (value.type() == typeid(int32_t))
            {
                int32_t* typedValue = std::any_cast<int32_t>(&value);
                isItemEdited = ImGui::DragInt(label.c_str(), typedValue, static_cast<float>(dragSensitivity_));
            }
            else if (value.type() == typeid(float))
            {
                float* typedValue = std::any_cast<float>(&value);
                isItemEdited = ImGui::DragFloat(label.c_str(), typedValue, dragSensitivity_);
            }
            else if (value.type() == typeid(bool))
            {
                bool* typedValue = std::any_cast<bool>(&value);
                isItemEdited = ImGui::Checkbox(label.c_str(), typedValue);
            }
            else if (value.type() == typeid(Vector2))
            {
                Vector2* typedValue = std::any_cast<Vector2>(&value);
                isItemEdited = ImGui::DragFloat2(label.c_str(), reinterpret_cast<float*>(typedValue), dragSensitivity_);
            }
            else if (value.type() == typeid(Vector3))
            {
                Vector3* typedValue = std::any_cast<Vector3>(&value);
                isItemEdited = ImGui::DragFloat3(label.c_str(), reinterpret_cast<float*>(typedValue), dragSensitivity_);
            }
            else if (value.type() == typeid(Vector4))
            {
                Vector4* typedValue = std::any_cast<Vector4>(&value);
                isItemEdited = ImGui::ColorEdit4(label.c_str(), reinterpret_cast<float*>(typedValue));
            }
            else if (value.type() == typeid(std::string))
            {
                std::string* typedValue = std::any_cast<std::string>(&value);
                isItemEdited = InputString(label.c_str(), typedValue);
            }

            if (isItemEdited)
            {
                editedItems.emplace_back(itemName, valueBefore);
            }
        }

        if (!editedItems.empty())
        {
            MarkChanged(groupPath);
        }
        // ここではParameterStoreの値しか変わらないので、Bindしている変数にも入れる
        for (const auto& [itemName, valueBefore] : editedItems)
        {
            PropertyBinder::ApplyEditFromParameterStore(groupPath, itemName, valueBefore);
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
    MarkChanged(groupPath);
}

bool ParameterStore::IsSameValue(const std::any& a, const std::any& b)
{
    if (a.type() != b.type()) return false;
    if (const int32_t* intValue = std::any_cast<int32_t>(&a)) return *intValue == std::any_cast<int32_t>(b);
    if (const float* floatValue = std::any_cast<float>(&a)) return *floatValue == std::any_cast<float>(b);
    if (const bool* boolValue = std::any_cast<bool>(&a)) return *boolValue == std::any_cast<bool>(b);
    if (const Vector2* vector2 = std::any_cast<Vector2>(&a)) return *vector2 == std::any_cast<Vector2>(b);
    if (const Vector3* vector3 = std::any_cast<Vector3>(&a)) return *vector3 == std::any_cast<Vector3>(b);
    if (const Vector4* vector4 = std::any_cast<Vector4>(&a)) return *vector4 == std::any_cast<Vector4>(b);
    if (const std::string* text = std::any_cast<std::string>(&a)) return *text == std::any_cast<std::string>(b);
    return false;
}

void ParameterStore::MarkChanged(const std::vector<std::string>& groupPath)
{
    if (groupPath.empty()) return;
    unsavedCache_.erase(groupPath[0]);
}

bool ParameterStore::HasDifference(const Group& current, const Group* saved)
{
    for (const auto& [key, value] : current.items)
    {
        if (!saved)
        {
            return true;
        }
        auto savedIt = saved->items.find(key);
        if (savedIt == saved->items.end() || !IsSameValue(value, savedIt->second))
        {
            return true;
        }
    }
    for (const auto& [subGroupName, subGroup] : current.subGroups)
    {
        const Group* savedSubGroup = nullptr;
        if (saved)
        {
            auto savedIt = saved->subGroups.find(subGroupName);
            savedSubGroup = savedIt != saved->subGroups.end() ? &savedIt->second : nullptr;
        }
        if (HasDifference(subGroup, savedSubGroup))
        {
            return true;
        }
    }
    return false;
}

std::optional<std::any> ParameterStore::GetSavedValue(const std::vector<std::string>& groupPath, const std::string& key) const
{
    if (groupPath.empty()) return std::nullopt;

    auto it = savedTopLevelGroups_.find(groupPath[0]);
    if (it == savedTopLevelGroups_.end()) return std::nullopt;

    const Group* current = &it->second;
    for (size_t i = 1; i < groupPath.size(); ++i)
    {
        auto subGroupIterator = current->subGroups.find(groupPath[i]);
        if (subGroupIterator == current->subGroups.end()) return std::nullopt;
        current = &subGroupIterator->second;
    }
    auto itemIterator = current->items.find(key);
    if (itemIterator == current->items.end()) return std::nullopt;
    return itemIterator->second;
}

bool ParameterStore::IsValueSaved(const std::vector<std::string>& groupPath, const std::string& key) const
{
    const std::optional<std::any> savedValue = GetSavedValue(groupPath, key);
    return savedValue && IsSameValue(GetAnyValue(groupPath, key), *savedValue);
}

bool ParameterStore::HasUnsavedChanges(const std::string& fileName) const
{
    if (auto cacheIt = unsavedCache_.find(fileName); cacheIt != unsavedCache_.end())
    {
        return cacheIt->second;
    }

    auto currentIt = topLevelGroups_.find(fileName);
    if (currentIt == topLevelGroups_.end())
    {
        return false;
    }
    auto savedIt = savedTopLevelGroups_.find(fileName);
    const bool hasUnsaved = HasDifference(currentIt->second, savedIt != savedTopLevelGroups_.end() ? &savedIt->second : nullptr);
    unsavedCache_[fileName] = hasUnsaved;
    return hasUnsaved;
}

std::vector<std::string> ParameterStore::GetUnsavedFileNames() const
{
    std::vector<std::string> fileNames;
    for (const auto& [fileName, group] : topLevelGroups_)
    {
        if (HasUnsavedChanges(fileName))
        {
            fileNames.push_back(fileName);
        }
    }
    return fileNames;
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

    // 書いている途中で止まっても元のファイルが残るよう、別のファイルに書いてから置きかえる
    std::filesystem::path temporaryPath = filePath;
    temporaryPath += ".tmp";
    std::error_code errorCode;
    {
        std::ofstream ofs(temporaryPath);
        if (ofs.fail())
        {
            DevError::Report(std::format("{}.tmp を開けなかったので、保存しなかった\nフォルダが読み取り専用になっていないか確認する", filePathString));
            return;
        }
        ofs << std::setw(4) << rootJson << std::endl;
        ofs.close();
        if (ofs.fail())
        {
            DevError::Report(std::format("{}.tmp に書き込めなかったので、保存しなかった\nディスクの空きを確認する", filePathString));
            std::filesystem::remove(temporaryPath, errorCode);
            return;
        }
    }

    std::filesystem::rename(temporaryPath, filePath, errorCode);
    if (errorCode)
    {
        DevError::Report(std::format("{} を置きかえられなかったので、保存しなかった\n読み取り専用になっていないか、ほかのアプリで開いていないか確認する", filePathString));
        std::filesystem::remove(temporaryPath, errorCode);
        return;
    }
    LOG_INFO("調整値を保存した: {}", filePathString);

    // 保存した階層だけ、保存した値として覚え直す
    Group* savedGroup = &savedTopLevelGroups_[topLevelName];
    for (size_t i = 1; i < groupPath.size(); ++i)
    {
        savedGroup = &savedGroup->subGroups[groupPath[i]];
    }
    *savedGroup = *targetGroup;
    MarkChanged(groupPath);
}

void ParameterStore::SaveAllFiles()
{
    for (const auto& [topLevelName, group] : topLevelGroups_)
    {
        SaveFile({ topLevelName });
    }

    statusMessage_ = std::format("{} 個のファイルを保存した", topLevelGroups_.size());
}

int ParameterStore::SaveChangedFiles()
{
    const std::vector<std::string> fileNames = GetUnsavedFileNames();
    for (const std::string& fileName : fileNames)
    {
        SaveFile({ fileName });
    }

    const int savedCount = static_cast<int>(fileNames.size());
    statusMessage_ = savedCount > 0 ? std::format("{} 個のファイルを保存した", savedCount) : "保存していない変更はない";
    return savedCount;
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
    }
    else
    {
        LoadGroupRecursive({ groupName }, *itGroup);
    }

    // 読んだ直後の値を、保存した値として覚える
    savedTopLevelGroups_[groupName] = topLevelGroups_[groupName];
    MarkChanged({ groupName });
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
    unsavedCache_.erase(groupName);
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
    MarkChanged(groupPath);
}

}
