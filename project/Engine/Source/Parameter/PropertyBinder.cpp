#include "pch.h"
#include "PropertyBinder.h"
#include "DevError.h"
#include "Inspector.h"
#include "EditorGui.h"

namespace FS
{
namespace
{
    // メニューに出す値の文字列
    std::string FormatAnyValue(const std::any& value)
    {
        if (const int32_t* intValue = std::any_cast<int32_t>(&value)) return std::to_string(*intValue);
        if (const uint32_t* uintValue = std::any_cast<uint32_t>(&value)) return std::to_string(*uintValue);
        if (const float* floatValue = std::any_cast<float>(&value)) return std::format("{:.3f}", *floatValue);
        if (const bool* boolValue = std::any_cast<bool>(&value)) return *boolValue ? "オン" : "オフ";
        if (const Vector2* vector2 = std::any_cast<Vector2>(&value)) return std::format("{:.3f}, {:.3f}", vector2->x, vector2->y);
        if (const Vector3* vector3 = std::any_cast<Vector3>(&value)) return std::format("{:.3f}, {:.3f}, {:.3f}", vector3->x, vector3->y, vector3->z);
        if (const Vector4* vector4 = std::any_cast<Vector4>(&value)) return std::format("{:.3f}, {:.3f}, {:.3f}, {:.3f}", vector4->x, vector4->y, vector4->z, vector4->w);
        if (const std::string* text = std::any_cast<std::string>(&value)) return "\"" + *text + "\"";
        return "?";
    }

    // 型も値も同じか
    // 型が違うものは戻せないので、別のものとして扱う
    bool IsSameAnyValue(const std::any& a, const std::any& b)
    {
        return ParameterStore::IsSameValue(a, b);
    }

    // 0~1の値は、ドラッグよりつまみの位置で割合が分かるスライダーにする
    bool IsRatioRange(float min, float max)
    {
        return min == 0.0f && max == 1.0f;
    }

    // 終了時、静的変数は作られた逆の順で壊れる
    bool isRegistryDestroyed = false;

    template<typename T>
    struct RegistryList
    {
        std::vector<T> items;
        ~RegistryList() { isRegistryDestroyed = true; }
    };
}

    PropertyBinder::~PropertyBinder()
    {
        // 一覧がもう壊れていたら、外す先が無い
        if (isRegistryDestroyed) return;

        std::erase(GetInstances(), this);
        // 消えたPropertyBinderの変数には書き込めないので、戻す予定と取り消しからも外す
        auto isMine = [this](const SavedValueChange& change) { return change.binder == this; };
        std::erase_if(GetPendingChanges(), isMine);
        std::erase_if(GetBulkUndo(), isMine);
        auto isMyEdit = [this](const ValueEdit& edit) { return edit.binder == this; };
        std::erase_if(GetUndoHistory(), isMyEdit);
        std::erase_if(GetRedoHistory(), isMyEdit);
    }

    std::vector<PropertyBinder*>& PropertyBinder::GetInstances()
    {
        static RegistryList<PropertyBinder*> instances;
        return instances.items;
    }

    namespace
    {
        struct RevertAllExtension
        {
            std::function<std::vector<std::string>()> collectNames;
            std::function<void()> revert;
            // 確認を開いたときに集めた名前
            std::vector<std::string> pendingNames;
        };

        RevertAllExtension& GetRevertAllExtension()
        {
            static RevertAllExtension extension;
            return extension;
        }
    }

    void PropertyBinder::SetRevertAllExtension(std::function<std::vector<std::string>()> collectNames, std::function<void()> revert)
    {
        RevertAllExtension& extension = GetRevertAllExtension();
        extension.collectNames = std::move(collectNames);
        extension.revert = std::move(revert);
        extension.pendingNames.clear();
    }

    std::vector<PropertyBinder::SavedValueChange>& PropertyBinder::GetPendingChanges()
    {
        static RegistryList<SavedValueChange> pendingChanges;
        return pendingChanges.items;
    }

    std::vector<PropertyBinder::SavedValueChange>& PropertyBinder::GetBulkUndo()
    {
        static RegistryList<SavedValueChange> bulkUndo;
        return bulkUndo.items;
    }

    std::vector<PropertyBinder::ValueEdit>& PropertyBinder::GetUndoHistory()
    {
        static RegistryList<ValueEdit> undoHistory;
        return undoHistory.items;
    }

    std::vector<PropertyBinder::ValueEdit>& PropertyBinder::GetRedoHistory()
    {
        static RegistryList<ValueEdit> redoHistory;
        return redoHistory.items;
    }

    bool PropertyBinder::CanUndo()
    {
        return !GetUndoHistory().empty();
    }

    bool PropertyBinder::CanRedo()
    {
        return !GetRedoHistory().empty();
    }

    void PropertyBinder::Undo()
    {
        std::vector<ValueEdit>& undoHistory = GetUndoHistory();
        if (undoHistory.empty()) return;

        ValueEdit edit = std::move(undoHistory.back());
        undoHistory.pop_back();
        edit.binder->ApplyStoredValue(edit.key, edit.valueBefore, false);
        GetRedoHistory().push_back(std::move(edit));
    }

    void PropertyBinder::Redo()
    {
        std::vector<ValueEdit>& redoHistory = GetRedoHistory();
        if (redoHistory.empty()) return;

        ValueEdit edit = std::move(redoHistory.back());
        redoHistory.pop_back();
        edit.binder->ApplyStoredValue(edit.key, edit.valueAfter, false);
        GetUndoHistory().push_back(std::move(edit));
    }

    void PropertyBinder::PushEdit(const std::string& key, const std::any& valueBefore, const std::any& valueAfter)
    {
#ifdef ENABLE_IMGUI
        if (!valueBefore.has_value() || IsSameAnyValue(valueBefore, valueAfter))
        {
            return;
        }

        std::vector<ValueEdit>& undoHistory = GetUndoHistory();
        const int frame = ImGui::GetFrameCount();
        // 色のポップアップのように毎フレーム変わり続けるものは、続いている間を1つにまとめる
        if (!undoHistory.empty())
        {
            ValueEdit& lastEdit = undoHistory.back();
            if (lastEdit.binder == this && lastEdit.key == key && lastEdit.frame >= frame - 1)
            {
                lastEdit.valueAfter = valueAfter;
                lastEdit.frame = frame;
                return;
            }
        }

        undoHistory.push_back({ this, key, valueBefore, valueAfter, frame });
        if (undoHistory.size() > kMaxUndoCount)
        {
            undoHistory.erase(undoHistory.begin());
        }
        GetRedoHistory().clear();
#else
        (void)key;
        (void)valueBefore;
        (void)valueAfter;
#endif
    }

    void PropertyBinder::TrackEdit(const std::string& key, const std::any& valueBefore, bool isChanged)
    {
#ifdef ENABLE_IMGUI
        // 戻し方の分からない項目は、履歴に入れても戻せない
        if (!revertInfos_.contains(key))
        {
            return;
        }

        if (ImGui::IsItemActivated())
        {
            editStartValues_[key] = valueBefore;
        }

        const std::any valueAfter = ParameterStore::GetInstance().GetAnyValue(groupPath_, key);
        auto startIt = editStartValues_.find(key);
        if (startIt == editStartValues_.end())
        {
            // チェックや選択のように、触った1回で変わる項目
            if (isChanged)
            {
                PushEdit(key, valueBefore, valueAfter);
            }
            return;
        }

        // ドラッグなどは、離したときに触り始めからの変化を1つにして入れる
        if (!ImGui::IsItemActive())
        {
            PushEdit(key, startIt->second, valueAfter);
            editStartValues_.erase(startIt);
        }
#else
        (void)key;
        (void)valueBefore;
        (void)isChanged;
#endif
    }

    void PropertyBinder::DrawItemTooltip(const std::string& key, const std::string& displayName, bool isTruncated) const
    {
#ifdef ENABLE_IMGUI
        ParameterStore& parameterStore = ParameterStore::GetInstance();
        ImGui::BeginTooltip();
        if (isTruncated)
        {
            ImGui::TextUnformatted(displayName.c_str());
        }
        ImGui::TextDisabled("%s", DescribeKey(key).c_str());

        if (auto revertIt = revertInfos_.find(key); revertIt != revertInfos_.end())
        {
            ImGui::Text("初期値: %s", FormatAnyValue(revertIt->second.defaultValue).c_str());
        }
        if (!parameterStore.IsValueSaved(groupPath_, key))
        {
            const std::optional<std::any> savedValue = parameterStore.GetSavedValue(groupPath_, key);
            ImGui::PushStyleColor(ImGuiCol_Text, EditorGui::kUnsavedColor);
            if (savedValue)
            {
                ImGui::Text("保存した値: %s (まだ保存していない)", FormatAnyValue(*savedValue).c_str());
            }
            else
            {
                ImGui::TextUnformatted("まだファイルに無い項目");
            }
            ImGui::PopStyleColor();
        }
        ImGui::TextDisabled("右クリックで、保存した値か初期値に戻す");
        ImGui::EndTooltip();
#else
        (void)key;
        (void)displayName;
        (void)isTruncated;
#endif
    }

    std::vector<PropertyBinder::SavedValueChange> PropertyBinder::CollectChangesFromSaved(const std::vector<std::string>& groupPath)
    {
        std::vector<SavedValueChange> changes;
        auto* parameterStore = &ParameterStore::GetInstance();

        for (PropertyBinder* binder : GetInstances())
        {
            // 保存先がgroupPathから始まるものだけ
            if (binder->groupPath_.size() < groupPath.size()
                || !std::equal(groupPath.begin(), groupPath.end(), binder->groupPath_.begin()))
            {
                continue;
            }

            const std::unordered_map<std::string, std::any> savedValues = parameterStore->LoadSavedGroup(binder->groupPath_);
            for (const std::string& key : binder->keys_)
            {
                if (!binder->revertInfos_.contains(key))
                {
                    continue;
                }
                auto savedIt = savedValues.find(key);
                if (savedIt == savedValues.end())
                {
                    continue;
                }
                std::any currentValue = parameterStore->GetAnyValue(binder->groupPath_, key);
                // 型が違うものは戻すと読み出しで落ちるので外す
                if (savedIt->second.type() != currentValue.type() || IsSameAnyValue(savedIt->second, currentValue))
                {
                    continue;
                }
                changes.push_back({ binder, key, savedIt->second, std::move(currentValue) });
            }
        }
        return changes;
    }

    namespace
    {
        std::string MakeRevertPopupName(const std::vector<std::string>& groupPath)
        {
            std::string popupName = "保存した値に戻す###RevertToSaved";
            for (const std::string& group : groupPath)
            {
                popupName += "/" + group;
            }
            return popupName;
        }
    }

    void PropertyBinder::DrawRevertToSavedButton(const std::vector<std::string>& groupPath, const char* label)
    {
#ifdef ENABLE_IMGUI
        if (ImGui::Button(label))
        {
            OpenRevertToSavedPopup(groupPath);
        }
        DrawRevertToSavedPopup(groupPath);
#else
        (void)groupPath;
        (void)label;
#endif
    }

    void PropertyBinder::OpenRevertToSavedPopup(const std::vector<std::string>& groupPath)
    {
#ifdef ENABLE_IMGUI
        GetPendingChanges() = CollectChangesFromSaved(groupPath);
        RevertAllExtension& extension = GetRevertAllExtension();
        extension.pendingNames.clear();
        if (groupPath.empty() && extension.collectNames)
        {
            extension.pendingNames = extension.collectNames();
        }
        ImGui::OpenPopup(MakeRevertPopupName(groupPath).c_str());
#else
        (void)groupPath;
#endif
    }

    void PropertyBinder::DrawRevertToSavedPopup(const std::vector<std::string>& groupPath)
    {
#ifdef ENABLE_IMGUI
        if (!ImGui::BeginPopupModal(MakeRevertPopupName(groupPath).c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            return;
        }

        std::vector<SavedValueChange>& changes = GetPendingChanges();
        std::vector<std::string>& extensionNames = GetRevertAllExtension().pendingNames;
        if (changes.empty() && extensionNames.empty())
        {
            ImGui::TextUnformatted("保存した値と違う項目はない");
            if (ImGui::Button("閉じる"))
            {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
            return;
        }

        if (extensionNames.empty())
        {
            ImGui::Text("%d 個の項目を、最後に保存した値に戻す", static_cast<int>(changes.size()));
        }
        else
        {
            ImGui::Text("%d 個の項目と %d 個のファイルを、最後に保存した値に戻す", static_cast<int>(changes.size()), static_cast<int>(extensionNames.size()));
        }
        ImGui::TextDisabled("ファイルは変わらない。戻したあとも取り消せる");
        ImGui::Separator();
        if (ImGui::BeginChild("##Changes", ImVec2(560.0f, 240.0f), ImGuiChildFlags_Borders))
        {
            for (const SavedValueChange& change : changes)
            {
                std::string place;
                for (const std::string& group : change.binder->groupPath_)
                {
                    place += (place.empty() ? "" : " / ") + group;
                }
                ImGui::Text("%s / %s", place.c_str(), change.key.c_str());
                ImGui::Text("    %s  →  %s", FormatAnyValue(change.currentValue).c_str(), FormatAnyValue(change.savedValue).c_str());
            }
            // 外で保存している物は、項目ごとではなくファイルごとに丸ごと戻す
            for (const std::string& name : extensionNames)
            {
                ImGui::Text("%s", name.c_str());
                ImGui::TextDisabled("    ファイルの中身ごと戻す");
            }
        }
        ImGui::EndChild();
        ImGui::Separator();

        if (ImGui::Button("やめる", ImVec2(120.0f, 0.0f)))
        {
            changes.clear();
            extensionNames.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button("戻す", ImVec2(120.0f, 0.0f)))
        {
            // 戻す項目があるときだけ、前にまとめて戻した分の取り消しと入れ替える
            std::vector<SavedValueChange>& bulkUndo = GetBulkUndo();
            if (!changes.empty())
            {
                bulkUndo.clear();
            }
            for (const SavedValueChange& change : changes)
            {
                change.binder->undoValues_.erase(change.key);
                change.binder->ApplyStoredValue(change.key, change.savedValue, false);
                bulkUndo.push_back(change);
            }
            changes.clear();
            if (!extensionNames.empty() && GetRevertAllExtension().revert)
            {
                GetRevertAllExtension().revert();
            }
            extensionNames.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
#else
        (void)groupPath;
#endif
    }

    void PropertyBinder::DrawUndoBulkRevertButton()
    {
#ifdef ENABLE_IMGUI
        std::vector<SavedValueChange>& bulkUndo = GetBulkUndo();
        if (bulkUndo.empty())
        {
            return;
        }

        if (ImGui::Button(std::format("まとめて戻したのを取り消す ({} 個)", bulkUndo.size()).c_str()))
        {
            for (const SavedValueChange& change : bulkUndo)
            {
                change.binder->ApplyStoredValue(change.key, change.currentValue, false);
            }
            bulkUndo.clear();
        }
#endif
    }

    void PropertyBinder::ApplyEditFromParameterStore(const std::vector<std::string>& groupPath, const std::string& key, const std::any& valueBefore)
    {
        const std::any valueAfter = ParameterStore::GetInstance().GetAnyValue(groupPath, key);
        bool isEditRecorded = false;
        // onChangeがPropertyBinderを作ると一覧が伸びて範囲forが壊れるので、番号で回す
        const std::vector<PropertyBinder*>& instances = GetInstances();
        for (size_t index = 0; index < instances.size(); ++index)
        {
            PropertyBinder* binder = instances[index];
            if (binder->groupPath_ != groupPath) continue;

            auto revertIt = binder->revertInfos_.find(key);
            if (revertIt == binder->revertInfos_.end()) continue;

            if (revertIt->second.applyFromStore)
            {
                revertIt->second.applyFromStore();
            }
            binder->changedOutsideDrawKeys_.insert(key);

            // 同じグループを複数がBindしているとき、全部に入れるとドラッグ中の変化が1つにまとまらないので、最初の1つだけに入れる
            if (!isEditRecorded)
            {
                binder->PushEdit(key, valueBefore, valueAfter);
                isEditRecorded = true;
            }
        }
    }

    void PropertyBinder::RegisterRevert(const std::string& key, std::any defaultValue, std::function<void()> applyFromStore)
    {
        revertInfos_[key] = { std::move(defaultValue), std::move(applyFromStore) };
    }

    void PropertyBinder::ApplyStoredValue(const std::string& key, const std::any& value, bool shouldRecordUndo)
    {
        auto it = revertInfos_.find(key);
        if (it == revertInfos_.end())
        {
            return;
        }

        auto* parameterStore = &ParameterStore::GetInstance();
        if (shouldRecordUndo)
        {
            undoValues_[key] = parameterStore->GetAnyValue(groupPath_, key);
        }
        // ファイルには書かない
        parameterStore->SetAnyValue(groupPath_, key, value);
        if (it->second.applyFromStore)
        {
            it->second.applyFromStore();
        }
        changedOutsideDrawKeys_.insert(key);
    }

    bool PropertyBinder::DrawRevertMenu(const std::string& key)
    {
#ifdef ENABLE_IMGUI
        auto revertIt = revertInfos_.find(key);
        if (revertIt == revertInfos_.end())
        {
            return false;
        }

        // 同じ窓に同じキーの項目があっても混ざらないよう、保存先もIDに入れる
        std::string popupId = "##Revert";
        for (const std::string& group : groupPath_)
        {
            popupId += "/" + group;
        }
        popupId += "/" + key;
        if (!ImGui::BeginPopupContextItem(popupId.c_str()))
        {
            return false;
        }

        auto* parameterStore = &ParameterStore::GetInstance();
        if (ImGui::IsWindowAppearing() || revertMenuKey_ != popupId)
        {
            revertMenuKey_ = popupId;
            revertMenuSavedValue_ = parameterStore->LoadSavedValue(groupPath_, key);
        }

        const std::any currentValue = parameterStore->GetAnyValue(groupPath_, key);
        // 型が違う値を入れると読み出しで落ちるので、同じ型のときだけ戻せる
        auto canApply = [&currentValue](const std::any& value)
            {
                return value.type() == currentValue.type() && !IsSameAnyValue(value, currentValue);
            };

        bool isApplied = false;
        ImGui::TextDisabled("%s", key.c_str());
        ImGui::Text("今の値: %s", FormatAnyValue(currentValue).c_str());
        ImGui::Separator();

        if (revertMenuSavedValue_)
        {
            const std::string savedText = FormatAnyValue(*revertMenuSavedValue_);
            if (ImGui::MenuItem("最後に保存した値に戻す", savedText.c_str(), false, canApply(*revertMenuSavedValue_)))
            {
                ApplyStoredValue(key, *revertMenuSavedValue_, true);
                isApplied = true;
            }
        }
        else
        {
            ImGui::MenuItem("最後に保存した値に戻す", "保存されていない", false, false);
        }

        const std::any& defaultValue = revertIt->second.defaultValue;
        if (ImGui::MenuItem("初期値に戻す", FormatAnyValue(defaultValue).c_str(), false, canApply(defaultValue)))
        {
            ApplyStoredValue(key, defaultValue, true);
            isApplied = true;
        }

        auto undoIt = undoValues_.find(key);
        if (undoIt != undoValues_.end())
        {
            ImGui::Separator();
            const std::any undoValue = undoIt->second;
            if (ImGui::MenuItem("戻す前の値に戻す", FormatAnyValue(undoValue).c_str(), false, canApply(undoValue)))
            {
                undoValues_.erase(undoIt);
                ApplyStoredValue(key, undoValue, false);
                isApplied = true;
            }
        }

        ImGui::Separator();
        ImGui::TextDisabled("戻してもファイルには保存されない");
        ImGui::EndPopup();
        return isApplied;
#else
        (void)key;
        return false;
#endif
    }

    void PropertyBinder::BindBoolInternal(const std::string& key, int32_t* target, bool defaultValue)
    {
        RegisterAndLoad(key, defaultValue ? 1 : 0, target, [](auto* parameterStore, const auto& path, const auto& k)
            {
            return parameterStore->GetIntValue(path, k);
            });
        RegisterRevert(key, std::any(int32_t(defaultValue ? 1 : 0)), [this, key, target]()
            {
                *target = ParameterStore::GetInstance().GetIntValue(groupPath_, key);
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);
            bool isChecked = (*target != 0);

            if (ImGui::Checkbox(label.c_str(), &isChecked))
            {
                *target = isChecked ? 1 : 0;
                ParameterStore::GetInstance().SetValue(groupPath_, key, *target);
                return true;
            }
            return false;
            };
#endif
    }

    void PropertyBinder::BindBool(const std::string& key, int32_t* target, bool defaultValue)
    {
        BindBoolInternal(key, target, defaultValue);
    }

    void PropertyBinder::BindBool(const std::string& key, uint32_t* target, bool defaultValue)
    {
        BindBoolInternal(key, reinterpret_cast<int32_t*>(target), defaultValue);
    }

    void PropertyBinder::BindRotation(const std::string& key, Quaternion* rotation, float speed, std::function<void()> onChange)
    {
        Vector3* euler = &rotationEulers_[key];
        // 保存された値がなければ、今の回転をそのまま使う
        BindVector3Internal(key, euler, Quaternion::ToEuler(*rotation), speed, 0.0f, 0.0f,
            [euler, rotation, onChange]()
            {
                *rotation = Quaternion::FromEuler(*euler);
                if (onChange)
                {
                    onChange();
                }
            }
        );
        *rotation = Quaternion::FromEuler(*euler);

#ifdef ENABLE_IMGUI
        auto drawEuler = items_[key];
        items_[key] = [drawEuler, euler, rotation](const std::string& nameOverride)
            {
                const Quaternion eulerRotation = Quaternion::FromEuler(*euler);
                const bool isSameRotation = std::abs(Quaternion::Dot(eulerRotation, *rotation)) > 0.9999f;
                if (!isSameRotation)
                {
                    *euler = Quaternion::ToEuler(*rotation);
                }
                return drawEuler(nameOverride);
            };
#endif
    }

    void PropertyBinder::Clear(bool shouldEraseData)
    {
        keys_.clear();
        items_.clear();
        rotationEulers_.clear();
        revertInfos_.clear();
        undoValues_.clear();
        changedOutsideDrawKeys_.clear();
        selfLabeledKeys_.clear();
        revertMenuKey_.clear();
        revertMenuSavedValue_.reset();
        modelBindMap_.clear();
        animationBindMap_.clear();
        spriteBindMap_.clear();
        textBindMap_.clear();

        // 消した項目には書き込めないので、戻す予定と取り消しからも外す
        auto isMine = [this](const SavedValueChange& change) { return change.binder == this; };
        std::erase_if(GetPendingChanges(), isMine);
        std::erase_if(GetBulkUndo(), isMine);
        auto isMyEdit = [this](const ValueEdit& edit) { return edit.binder == this; };
        std::erase_if(GetUndoHistory(), isMyEdit);
        std::erase_if(GetRedoHistory(), isMyEdit);
        editStartValues_.clear();

        if (shouldEraseData)
        {
            ParameterStore::GetInstance().ClearGroup(groupPath_);
        }
    }

    void PropertyBinder::BindCombo(const std::string& key, int32_t* target, int32_t defaultValue, const char* items)
    {
        RegisterAndLoad(key, defaultValue, target, [](auto* parameterStore, const auto& path, const auto& k)
            {
            return parameterStore->GetIntValue(path, k);
            });
        RegisterRevert(key, std::any(defaultValue), [this, key, target]()
            {
                *target = ParameterStore::GetInstance().GetIntValue(groupPath_, key);
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target, items](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);

            if (ImGui::Combo(label.c_str(), target, items))
            {
                ParameterStore::GetInstance().SetValue(groupPath_, key, *target);
                return true;
            }
            return false;
            };
#endif
    }

    void PropertyBinder::Bind(const std::string& key, int32_t* target, int32_t defaultValue, float speed, int32_t min, int32_t max)
    {
        RegisterAndLoad(key, defaultValue, target, [](auto* parameterStore, const auto& path, const auto& k)
            {
            return parameterStore->GetIntValue(path, k);
            });
        RegisterRevert(key, std::any(defaultValue), [this, key, target]()
            {
                *target = ParameterStore::GetInstance().GetIntValue(groupPath_, key);
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target, speed, min, max](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);

            if (ImGui::DragInt(label.c_str(), target, speed, min, max))
            {
                ParameterStore::GetInstance().SetValue(groupPath_, key, *target);
                return true;
            }
            return false;
            };
#endif
    }

    void PropertyBinder::Bind(const std::string& key, uint32_t* target, uint32_t defaultValue, float speed, uint32_t min, uint32_t max)
    {
        // GroupToJsonとGetIntValueはuint32_tを扱わないので、int32_tにして入れる
        RegisterItem(key, static_cast<int32_t>(defaultValue), static_cast<int32_t*>(nullptr));
        *target = static_cast<uint32_t>(ParameterStore::GetInstance().GetIntValue(groupPath_, key));
        // 保存するとint32_tで読み込まれるので、初期値もint32_tで持つ
        RegisterRevert(key, std::any(static_cast<int32_t>(defaultValue)), [this, key, target]()
            {
                *target = static_cast<uint32_t>(ParameterStore::GetInstance().GetIntValue(groupPath_, key));
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target, speed, min, max](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);
            int intValue = static_cast<int>(*target);

            if (ImGui::DragInt(label.c_str(), &intValue, speed, static_cast<int>(min), static_cast<int>(max)))
            {
                *target = static_cast<uint32_t>(intValue);
                ParameterStore::GetInstance().SetValue(groupPath_, key, intValue);
                return true;
            }
            return false;
            };
#endif
    }

    void PropertyBinder::Bind(const std::string& key, float* target, float defaultValue, float speed, float min, float max)
    {
        RegisterAndLoad(key, defaultValue, target, [](auto* parameterStore, const auto& path, const auto& k)
            {
            return parameterStore->GetFloatValue(path, k);
            });
        RegisterRevert(key, std::any(defaultValue), [this, key, target]()
            {
                *target = ParameterStore::GetInstance().GetFloatValue(groupPath_, key);
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target, speed, min, max](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);
            const bool isEdited = IsRatioRange(min, max)
                ? ImGui::SliderFloat(label.c_str(), target, min, max, "%.3f")
                : ImGui::DragFloat(label.c_str(), target, speed, min, max);

            if (isEdited)
            {
                ParameterStore::GetInstance().SetValue(groupPath_, key, *target);
                return true;
            }
            return false;
            };
#endif
    }

    void PropertyBinder::Bind(const std::string& key, float* target, float defaultValue, float speed, float min, float max, std::function<void()> onChange)
    {
        RegisterAndLoad(key, defaultValue, target, [](auto* parameterStore, const auto& path, const auto& k)
            {
            return parameterStore->GetFloatValue(path, k);
            });
        RegisterRevert(key, std::any(defaultValue), [this, key, target, onChange]()
            {
                *target = ParameterStore::GetInstance().GetFloatValue(groupPath_, key);
                if (onChange)
                {
                    onChange();
                }
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target, speed, min, max, onChange](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);
            const bool isEdited = IsRatioRange(min, max)
                ? ImGui::SliderFloat(label.c_str(), target, min, max, "%.3f")
                : ImGui::DragFloat(label.c_str(), target, speed, min, max);

            if (isEdited)
            {
                ParameterStore::GetInstance().SetValue(groupPath_, key, *target);
                if (onChange)
                {
                    onChange();
                }
                return true;
            }
            return false;
            };
#endif
    }

    void PropertyBinder::Bind(const std::string& key, bool* target, bool defaultValue)
    {
        RegisterAndLoad(key, defaultValue, target, [](auto* parameterStore, const auto& path, const auto& k)
            {
            return parameterStore->GetBoolValue(path, k);
            });
        RegisterRevert(key, std::any(defaultValue), [this, key, target]()
            {
                *target = ParameterStore::GetInstance().GetBoolValue(groupPath_, key);
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);
            if (ImGui::Checkbox(label.c_str(), target))
            {
                ParameterStore::GetInstance().SetValue(groupPath_, key, *target);
                return true;
            }
            return false;
            };
#endif
    }

    void PropertyBinder::Bind(const std::string& key, Vector2* target, const Vector2& defaultValue, float speed, float min, float max)
    {
        RegisterAndLoad(key, defaultValue, target, [](auto* parameterStore, const auto& path, const auto& k)
            {
            return parameterStore->GetVector2Value(path, k);
            });
        RegisterRevert(key, std::any(defaultValue), [this, key, target]()
            {
                *target = ParameterStore::GetInstance().GetVector2Value(groupPath_, key);
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target, speed, min, max](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);
            if (ImGui::DragFloat2(label.c_str(), &target->x, speed, min, max))
            {
                ParameterStore::GetInstance().SetValue(groupPath_, key, *target);
                return true;
            }
            return false;
            };
#endif
    }

    void PropertyBinder::Bind(const std::string& key, Vector3* target, const Vector3& defaultValue, float speed, float min, float max)
    {
        BindVector3Internal(key, target, defaultValue, speed, min, max, nullptr);
    }

    void PropertyBinder::Bind(const std::string& key, Vector3* target, const Vector3& defaultValue, float speed, float min, float max, std::function<void()> onChange)
    {
        BindVector3Internal(key, target, defaultValue, speed, min, max, onChange);
    }

    void PropertyBinder::Bind(const std::string& key, Vector3* target, const Vector3& defaultValue, float speed, std::function<void()> onChange)
    {
        BindVector3Internal(key, target, defaultValue, speed, 0.0f, 0.0f, onChange);
    }

    void PropertyBinder::Bind(const std::string& key, Vector4* target, const Vector4& defaultValue, float speed, float min, float max)
    {
        RegisterAndLoad(key, defaultValue, target, [](auto* parameterStore, const auto& path, const auto& k)
            {
            return parameterStore->GetVector4Value(path, k);
            });
        RegisterRevert(key, std::any(defaultValue), [this, key, target]()
            {
                *target = ParameterStore::GetInstance().GetVector4Value(groupPath_, key);
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target, speed, min, max](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);
            if (ImGui::DragFloat4(label.c_str(), &target->x, speed, min, max))
            {
                ParameterStore::GetInstance().SetValue(groupPath_, key, *target);
                return true;
            }
            return false;
            };
#endif
    }

    void PropertyBinder::BindColor(const std::string& key, Vector3* target, const Vector3& defaultValue)
    {
        RegisterAndLoad(key, defaultValue, target, [](auto* parameterStore, const auto& path, const auto& k)
            {
            return parameterStore->GetVector3Value(path, k);
            });
        RegisterRevert(key, std::any(defaultValue), [this, key, target]()
            {
                *target = ParameterStore::GetInstance().GetVector3Value(groupPath_, key);
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);
            if (ImGui::ColorEdit3(label.c_str(), &target->x))
            {
                ParameterStore::GetInstance().SetValue(groupPath_, key, *target);
                return true;
            }
            return false;
            };
#endif
    }

    void PropertyBinder::BindColor(const std::string& key, Vector4* target, const Vector4& defaultValue)
    {
        RegisterAndLoad(key, defaultValue, target, [](auto* parameterStore, const auto& path, const auto& k)
            {
            return parameterStore->GetVector4Value(path, k);
            });
        RegisterRevert(key, std::any(defaultValue), [this, key, target]()
            {
                *target = ParameterStore::GetInstance().GetVector4Value(groupPath_, key);
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);
            if (ImGui::ColorEdit4(label.c_str(), &target->x))
            {
                ParameterStore::GetInstance().SetValue(groupPath_, key, *target);
                return true;
            }
            return false;
            };
#endif
    }

    void PropertyBinder::BindColor(const std::string& key, uint32_t* target, uint32_t defaultValue)
    {
        auto* parameterStore = &ParameterStore::GetInstance();

        // 色はVector4にして保存する
        if (items_.find(key) == items_.end())
        {
            keys_.push_back(key);
            parameterStore->AddItem(groupPath_, key, Math::Uint32ToColorVector(defaultValue));
        }

        *target = Math::ColorVectorToUint32(parameterStore->GetVector4Value(groupPath_, key));
        RegisterRevert(key, std::any(Math::Uint32ToColorVector(defaultValue)), [this, key, target]()
            {
                *target = Math::ColorVectorToUint32(ParameterStore::GetInstance().GetVector4Value(groupPath_, key));
            });

#ifdef ENABLE_IMGUI
        items_[key] = [this, key, target](const std::string& nameOverride)
            {
            std::string label = MakeLabel(key, nameOverride);
            Vector4 tempColor = Math::Uint32ToColorVector(*target);

            if (ImGui::ColorEdit4(label.c_str(), &tempColor.x))
            {
                *target = Math::ColorVectorToUint32(tempColor);
                ParameterStore::GetInstance().SetValue(groupPath_, key, tempColor);
                return true;
            }
            return false;
            };
#endif
    }

    template<typename T>
    void PropertyBinder::RegisterItem(const std::string& key, const T& defaultValue, T*)
    {
        auto* parameterStore = &ParameterStore::GetInstance();
        // 同じキーを2回Bindしても、並びには1回だけ入れる
        if (items_.find(key) == items_.end())
        {
            keys_.push_back(key);
            parameterStore->AddItem(groupPath_, key, defaultValue);
        }
    }

    void PropertyBinder::BindVector3Internal(const std::string& key, Vector3* target, const Vector3& defaultValue, float speed, float min, float max, std::function<void()> onChange)
    {
        RegisterItem(key, defaultValue, target);

        *target = ParameterStore::GetInstance().GetVector3Value(groupPath_, key);
        RegisterRevert(key, std::any(defaultValue), [this, key, target, onChange]()
            {
                *target = ParameterStore::GetInstance().GetVector3Value(groupPath_, key);
                if (onChange)
                {
                    onChange();
                }
            });

#ifdef ENABLE_IMGUI
        items_[key] = [=](const std::string& nameOverride)
            {
                std::string label = MakeLabel(key, nameOverride);

                if (ImGui::DragFloat3(label.c_str(), &target->x, speed, min, max))
                {
                    ParameterStore::GetInstance().SetValue(groupPath_, key, *target);

                    if (onChange)
                    {
                        onChange();
                    }
                    return true;
                }
                return false;
            };
#endif
    }

    bool PropertyBinder::Draw(const std::string& key, const std::string& name, std::source_location location)
    {
        const auto it = items_.find(key);
        if (it == items_.end())
        {
#ifdef ENABLE_IMGUI
            // BindとDrawでキーの綴りが違うと、項目が黙って出なくなるので知らせる
            DevError::Report(std::format("PropertyBinder: Bind していないキー \"{}\" を Draw しようとした\nBind と Draw でキーの綴りが同じか確認する", key), location);
#endif
            return false;
        }

        bool isChanged = false;
#ifdef ENABLE_IMGUI
        std::string displayName = name.empty() ? key : name;
        if (const size_t hiddenStart = displayName.find("##"); hiddenStart != std::string::npos)
        {
            displayName.resize(hiddenStart);
        }

        // 元に戻すなどで変えた値も変わったとして返し、作り直しなどは呼ぶ側に任せる
        const bool isChangedOutsideDraw = changedOutsideDrawKeys_.erase(key) > 0;

        // インスペクターで絞り込んでいるときは、名前に合わない項目を出さない
        if (!Inspector::MatchesFilter(displayName))
        {
            return isChangedOutsideDraw;
        }

        const std::any valueBefore = ParameterStore::GetInstance().GetAnyValue(groupPath_, key);

        if (selfLabeledKeys_.contains(key))
        {
            isChanged = it->second(name);
            TrackEdit(key, valueBefore, isChanged);
        }
        else
        {
            // 項目名を左の列に描き、入力欄はその右の残りの幅いっぱいに伸ばす
            const ImGuiStyle& style = ImGui::GetStyle();
            const float fontSize = ImGui::GetFontSize();
            const float labelColumnWidth = std::clamp(ImGui::GetContentRegionAvail().x * 0.4f, fontSize * 5.0f, fontSize * 16.0f);
            const float startX = ImGui::GetCursorPosX();

            ImGui::Dummy(ImVec2(labelColumnWidth - style.ItemSpacing.x, ImGui::GetFrameHeight()));
            const ImVec2 labelMin = ImGui::GetItemRectMin();
            const ImVec2 labelMax = ImGui::GetItemRectMax();
            const ImVec2 textSize = ImGui::CalcTextSize(displayName.c_str());
            const bool isLabelHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal);

            const bool isSaved = ParameterStore::GetInstance().IsValueSaved(groupPath_, key);
            if (!isSaved)
            {
                ImGui::PushStyleColor(ImGuiCol_Text, EditorGui::kUnsavedColor);
            }
            ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(),
                ImVec2(labelMin.x, labelMin.y + style.FramePadding.y), labelMax, labelMax.x,
                displayName.c_str(), nullptr, &textSize);
            if (!isSaved)
            {
                ImGui::PopStyleColor();
            }
            if (isLabelHovered)
            {
                DrawItemTooltip(key, displayName, textSize.x > labelMax.x - labelMin.x);
            }

            ImGui::SameLine(startX + labelColumnWidth);
            ImGui::PushItemWidth(-FLT_MIN);
            const bool wasLabelDrawnSeparately = isLabelDrawnSeparately_;
            isLabelDrawnSeparately_ = true;
            isChanged = it->second(name);
            isLabelDrawnSeparately_ = wasLabelDrawnSeparately;
            ImGui::PopItemWidth();
            TrackEdit(key, valueBefore, isChanged);
        }

        // 自分で触ったら、戻す前の値は使わない
        if (isChanged)
        {
            undoValues_.erase(key);
        }
        if (DrawRevertMenu(key))
        {
            isChanged = true;
            // このDrawで変わったと返すので、次のDrawでもう一度返さない
            changedOutsideDrawKeys_.erase(key);
            PushEdit(key, valueBefore, ParameterStore::GetInstance().GetAnyValue(groupPath_, key));
        }
        isChanged |= isChangedOutsideDraw;
#else
        isChanged = it->second(name);
#endif
        return isChanged;
    }

    std::string PropertyBinder::DescribeKey(const std::string& key) const
    {
        std::string place = groupPath_.empty() ? std::string("ParameterStore") : groupPath_[0] + ".json";
        for (size_t i = 1; i < groupPath_.size(); ++i)
        {
            place += " / " + groupPath_[i];
        }
        return std::format("{} の \"{}\"", place, key);
    }

    void PropertyBinder::DrawAll()
    {
        for (const auto& key : keys_)
        {
            Draw(key);
        }
    }

}
