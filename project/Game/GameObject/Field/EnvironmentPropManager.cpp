#include "pch.h"
#include "EnvironmentPropManager.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "ParameterStore.h"
#include "ImGuiManager.h"

namespace
{
// 保存データのグループの値を、別のグループへ丸ごと写す
void CopySavedGroup(const std::vector<std::string>& sourcePath, const std::vector<std::string>& destinationPath)
{
    auto& parameterStore = FS::ParameterStore::GetInstance();
    const FS::ParameterStore::Group* source = parameterStore.FindGroup(sourcePath);
    if (!source)
    {
        return;
    }

    // 写す先は空にしてから入れるので、元の値は先に取っておく
    const auto items = source->items;
    parameterStore.ClearGroup(destinationPath);
    for (const auto& [key, value] : items)
    {
        parameterStore.SetAnyValue(destinationPath, key, value);
    }
}
}

EnvironmentPropManager::EnvironmentPropManager(FS::Engine* engine, const std::string& groupName)
    : engine_(engine), managerGroupName_(groupName)
{}

void EnvironmentPropManager::Initialize()
{
    // シーンに入り直したときは前回のプロップが残っているので、作り直す前に消す
    groups_.clear();
    selectedProp_ = nullptr;

    binder_ = std::make_unique<FS::PropertyBinder>(engine_, managerGroupName_);
    binder_->Bind("PropCount", &propCount_, 0);

    auto* parameterStore = &FS::ParameterStore::GetInstance();

    // 保存してあるプロップを作り直す
    for (int i = 0; i < propCount_; ++i)
    {
        const std::string childGroupName = "Prop_" + std::to_string(i);

        std::string prefabName = parameterStore->GetStringValue({ managerGroupName_, childGroupName }, "PrefabName");
        std::string fallbackModel = prefabName;

        if (prefabName.empty())
        {
            prefabName = parameterStore->GetStringValue({ managerGroupName_, childGroupName }, "ModelName");
            if (prefabName.empty())
            {
                prefabName = "cube";
            }
            fallbackModel = prefabName;
        }

        CreateGroup(prefabName, fallbackModel);

        // プロップを作り、元のモデルを渡す
        auto prop = std::make_unique<EnvironmentProp>(engine_, i, managerGroupName_);
        prop->SetPrefabName(prefabName);
        prop->SetMasterModel(groups_[prefabName].masterModel.get());
        prop->AttachAsChild(*this);
        prop->Initialize();

        groups_[prefabName].instances.push_back(std::move(prop));
    }
}

void EnvironmentPropManager::CreateGroup(const std::string& prefabName, const std::string& fallbackModelName)
{
    if (groups_.find(prefabName) != groups_.end()) return;

    auto& newGroup = groups_[prefabName];
    newGroup.prefabName = prefabName;

    const std::string masterGroupName = "Master_" + prefabName;
    auto* parameterStore = &FS::ParameterStore::GetInstance();

    // このグループで使うモデル名を読む
    std::string loadedModel = parameterStore->GetStringValue({ managerGroupName_, masterGroupName }, "ModelName");
    if (!loadedModel.empty())
    {
        newGroup.modelName = loadedModel;
    }
    else
    {
        newGroup.modelName = fallbackModelName;
        parameterStore->SetValue({ managerGroupName_, masterGroupName }, "ModelName", newGroup.modelName);
    }

    newGroup.masterModel = std::make_unique<FS::Model>(engine_, newGroup.modelName);
    newGroup.binder = std::make_unique<FS::PropertyBinder>(engine_, managerGroupName_, masterGroupName);
    BindGroup(newGroup);
}

void EnvironmentPropManager::BindGroup(PropGroup& group)
{
    // モデルを作り直したときに古いモデルを指したままにならないよう、いったん全部外してから結び付ける
    group.binder->Clear();

    // ImGuiの描画中にモデルを作り直すと表示が崩れるので、ここでは覚えておくだけにする
    group.binder->BindModelName("ModelName", &group.modelName, group.modelName,
        [this, prefabName = group.prefabName](const std::string& newName) {
            this->pendingModelChangePrefab_ = prefabName;
            this->pendingModelChangeNewName_ = newName;
        });

    group.binder->BindModel("MasterModel", group.masterModel.get());
}

void EnvironmentPropManager::Update()
{
    // ImGuiで選ばれたモデルへの差し替えは、フレームの頭で行う
    ExecutePrefabModelChange();

    for (auto& [prefabName, group] : groups_)
    {
        for (auto& prop : group.instances)
        {
            if (prop->IsActive())
            {
                prop->Update();
            }
        }
    }
}

void EnvironmentPropManager::ResetProps()
{
    for (auto& [prefabName, group] : groups_)
    {
        for (auto& prop : group.instances)
        {
            prop->ResetState();
        }
    }
}

void EnvironmentPropManager::Draw()
{
    for (auto& [prefabName, group] : groups_)
    {
        for (auto& prop : group.instances)
        {
            if (prop->IsActive())
            {
                prop->Draw();
            }
        }
    }
}

void EnvironmentPropManager::AddPropToGroup(const std::string& prefabName)
{
    const int newIndex = propCount_;

    CreateGroup(prefabName, "cube");

    auto newProp = std::make_unique<EnvironmentProp>(engine_, newIndex, managerGroupName_);
    newProp->SetPrefabName(prefabName);
    newProp->SetMasterModel(groups_[prefabName].masterModel.get());
    newProp->AttachAsChild(*this);
    newProp->Initialize();

    // 保存データにも足しておく
    FS::ParameterStore::GetInstance().SetValue(
        { managerGroupName_, "Prop_" + std::to_string(newIndex) }, "PrefabName", prefabName
    );

    groups_[prefabName].instances.push_back(std::move(newProp));

    propCount_++;
    FS::ParameterStore::GetInstance().SetValue({ managerGroupName_ }, "PropCount", propCount_);
}

void EnvironmentPropManager::RemoveEnvironmentProp(int targetId)
{
    // 消したあとで番号を読むと消えたメモリを触るので、選んでいたプロップを消すなら先に選択を外す
    if (selectedProp_ != nullptr && selectedProp_->GetID() == targetId)
    {
        selectedProp_ = nullptr;
    }

    for (auto& [prefabName, group] : groups_)
    {
        auto it = std::find_if(group.instances.begin(), group.instances.end(),
            [targetId](const std::unique_ptr<EnvironmentProp>& p) { return p->GetID() == targetId; });

        if (it != group.instances.end())
        {
            (*it)->ReleaseEmitters();
            group.instances.erase(it);
            break;
        }
    }

    // 後ろのプロップの番号を、小さい順に1つずつ詰める
    std::vector<std::pair<EnvironmentProp*, std::string>> shiftedProps;
    for (auto& [prefabName, group] : groups_)
    {
        for (auto& prop : group.instances)
        {
            if (prop->GetID() > targetId)
            {
                shiftedProps.emplace_back(prop.get(), prefabName);
            }
        }
    }
    std::sort(shiftedProps.begin(), shiftedProps.end(),
        [](const auto& a, const auto& b) { return a.first->GetID() < b.first->GetID(); });

    auto& parameterStore = FS::ParameterStore::GetInstance();
    for (const auto& [prop, prefabName] : shiftedProps)
    {
        const int newId = prop->GetID() - 1;

        // 新しい番号の保存先には1つ前のプロップの値が残っている
        CopySavedGroup({ managerGroupName_, "Prop_" + std::to_string(prop->GetID()) }, { managerGroupName_, "Prop_" + std::to_string(newId) });
        prop->ReassignID(newId);
        parameterStore.SetValue({ managerGroupName_, "Prop_" + std::to_string(newId) }, "PrefabName", prefabName);
    }

    // 番号を詰めると最後の番号が空くので、その保存データを消す
    parameterStore.ClearGroup({ managerGroupName_, "Prop_" + std::to_string(propCount_ - 1) });

    propCount_--;
    parameterStore.SetValue({ managerGroupName_ }, "PropCount", propCount_);
}

void EnvironmentPropManager::ExecutePrefabModelChange()
{
    if (pendingModelChangePrefab_.empty()) return;

    auto it = groups_.find(pendingModelChangePrefab_);
    if (it != groups_.end())
    {
        auto& group = it->second;
        group.modelName = pendingModelChangeNewName_;

        // 元のモデルを作り直し、PropertyBinderを新しいモデルに付け直してから、同じグループの全プロップにもう一度渡す
        group.masterModel = std::make_unique<FS::Model>(engine_, group.modelName);
        BindGroup(group);
        for (auto& prop : group.instances)
        {
            prop->ChangeMasterModel(group.masterModel.get());
        }
    }

    pendingModelChangePrefab_.clear();
    pendingModelChangeNewName_.clear();
}

void EnvironmentPropManager::DebugGui()
{
    // ゲーム画面でクリックしたプロップを選び、一覧のその行を開いて見せる
    if (FS::GameObject* pickedObject = FS::Inspector::GetPickedObject())
    {
        for (const auto& [prefabName, group] : groups_)
        {
            for (const auto& prop : group.instances)
            {
                if (prop.get() == pickedObject)
                {
                    selectedProp_ = prop.get();
                    isRevealSelectedRequested_ = true;
                }
            }
        }
    }

    if (FS::Inspector::Begin(FS::InspectorCategory::kEnvironment, "配置物", binder_.get(), this))
    {
        DrawPropList();
        FS::Inspector::End();
    }

    // 選んでいるプロップは、インスペクターで別の物を見ていてもギズモで動かせる
    if (selectedProp_ != nullptr)
    {
        auto& targetTransform = selectedProp_->GetTransformRef();
        const FS::Vector3 oldPosition = targetTransform.translation_;
        const FS::Quaternion oldRotation = targetTransform.rotation_;
        const FS::Vector3 oldScale = targetTransform.scale_;

        FS::ImGuiManager::DrawGizmo(targetTransform);

        // 動かしたら保存データにも書く
        if (oldPosition != targetTransform.translation_ ||
            std::abs(FS::Quaternion::Dot(oldRotation, targetTransform.rotation_)) < 0.99999f ||
            oldScale != targetTransform.scale_)
        {
            auto* parameterStore = &FS::ParameterStore::GetInstance();
            const std::vector<std::string> groupPath = { managerGroupName_, "Prop_" + std::to_string(selectedProp_->GetID()) };

            parameterStore->SetValue(groupPath, "Position", targetTransform.translation_);
            parameterStore->SetValue(groupPath, "Rotation", targetTransform.GetRotationEuler());
            parameterStore->SetValue(groupPath, "Scale", targetTransform.scale_);
        }
    }

    // ImGuiで選ばれたモデルに差し替える
    ExecutePrefabModelChange();
}

void EnvironmentPropManager::DrawPropList()
{
    const bool isFiltering = FS::Inspector::IsFiltering();
    int deleteRequestId = -1;

    if (selectedProp_ != nullptr)
    {
        ImGui::Text("選んでいる物: [%d] %s", selectedProp_->GetID(), selectedProp_->GetDisplayName().c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("選ぶのをやめる"))
        {
            selectedProp_ = nullptr;
        }
    }

    for (auto& [prefabName, group] : groups_)
    {
        ImGui::PushID(prefabName.c_str());

        const bool hasSelectedProp = std::any_of(group.instances.begin(), group.instances.end(),
            [this](const std::unique_ptr<EnvironmentProp>& prop) { return prop.get() == selectedProp_; });
        // 絞り込み中は見出しを描かないので、開く指定が次の項目に移らないようにする
        if (isRevealSelectedRequested_ && hasSelectedProp && !isFiltering)
        {
            ImGui::SetNextItemOpen(true);
        }

        const std::string groupHeader = prefabName + " (" + std::to_string(group.instances.size()) + ")";
        if (FS::EditorGui::Section(groupHeader))
        {
            if (FS::EditorGui::TreeNode("同じプレハブで共通の見た目"))
            {
                group.binder->Draw("ModelName", "モデル");

                const bool isMaterialChanged = group.binder->DrawModel("MasterModel", "マテリアル");
                if (isMaterialChanged)
                {
                    for (auto& instance : group.instances)
                    {
                        instance->GetModel()->ShareMaterialsFrom(group.masterModel.get());
                    }
                }
                FS::EditorGui::TreePop();
            }

            FS::EditorGui::SubHeading("置いている物");
            for (auto& prop : group.instances)
            {
                ImGui::PushID(prop->GetID());

                // 絞り込み中は行を畳まず、合う項目をすべて並べる
                bool isOpen = true;
                if (!isFiltering)
                {
                    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth;
                    if (selectedProp_ == prop.get())
                    {
                        flags |= ImGuiTreeNodeFlags_Selected;
                        if (isRevealSelectedRequested_)
                        {
                            ImGui::SetNextItemOpen(true);
                        }
                    }

                    const std::string rowLabel = "[" + std::to_string(prop->GetID()) + "] " + prop->GetDisplayName();
                    isOpen = ImGui::TreeNodeEx(rowLabel.c_str(), flags);

                    // 行をクリックしたら、ギズモで動かせるようにする
                    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
                    {
                        selectedProp_ = prop.get();
                    }
                    if (selectedProp_ == prop.get() && isRevealSelectedRequested_)
                    {
                        ImGui::SetScrollHereY(0.3f);
                    }
                }

                if (isOpen)
                {
                    prop->DebugGui();

                    if (!isFiltering)
                    {
                        if (FS::EditorGui::DangerButton("このプロップを消す", ImVec2(-1.0f, 0.0f)))
                        {
                            deleteRequestId = prop->GetID();
                        }
                        ImGui::TreePop();
                    }
                }
                ImGui::PopID();
            }

            if (!isFiltering && ImGui::Button("このプレハブを 1 つ置く", ImVec2(-1.0f, 0.0f)))
            {
                AddPropToGroup(prefabName);
            }
        }
        ImGui::PopID();
    }
    isRevealSelectedRequested_ = false;

    // 消すボタンが押されたプロップは、一覧を出し終わってから消す
    if (deleteRequestId != -1)
    {
        RemoveEnvironmentProp(deleteRequestId);
    }

    if (!isFiltering && FS::EditorGui::Section("プレハブを作る"))
    {
        static char newPrefabName[128] = "MyNewPrefab";
        static char baseModelName[128] = "cube";

        ImGui::InputText("プレハブの名前", newPrefabName, sizeof(newPrefabName));
        ImGui::InputText("最初に使うモデル", baseModelName, sizeof(baseModelName));

        if (ImGui::Button("作る", ImVec2(-1.0f, 0.0f)))
        {
            CreateGroup(newPrefabName, baseModelName);
        }
    }
}

void EnvironmentProp::ChangeMasterModel(FS::Model* newMaster)
{
    masterModel_ = newMaster;

    // 作り直す前に位置を覚えておく
    const auto currentTransform = model_->GetTransform();

    // 新しい元のモデルで、モデルを作り直す
    modelName_ = masterModel_->GetName();
    model_ = std::make_unique<FS::Model>(engine_, modelName_);

    // マテリアルを借りる
    model_->ShareMaterialsFrom(masterModel_);

    // 覚えておいた位置に戻す
    model_->SetTransform(currentTransform);

    // モデルを作り直したので、PropertyBinderも登録し直す
    SetupProperties();
}
