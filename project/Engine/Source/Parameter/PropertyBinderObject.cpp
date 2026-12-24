#include "pch.h"
#include "PropertyBinder.h"
#include "DevError.h"
#include "Model.h"
#include "AnimationModel.h"
#include "Sprite.h"
#include "Text.h"
#include "FontManager.h"
#include "ShaderDescriptorHeap.h"
#include "Engine.h"
#include "Inspector.h"
#include "EditorGui.h"

namespace FS
{

void PropertyBinder::BindModel(const std::string& groupName, Model* model)
{
    // 同じモデルを使うほかの物と、マテリアルを分ける
    model->MakeMaterialUnique();

    modelBindMap_[groupName] = { model };

    auto* transform = &model->GetTransform();
    std::string prefix = groupName + "_";

    Bind(prefix + "Trans", &transform->translation_, { 0.0f, 0.0f, 0.0f }, 0.1f);
    BindRotation(prefix + "Rot", &transform->rotation_, 0.01f);
    Bind(prefix + "Scale", &transform->scale_, { 1.0f, 1.0f, 1.0f }, 0.1f);

    size_t materialCount = model->GetMaterialCount();
    for (size_t i = 0; i < materialCount; ++i)
    {
        // マテリアルが1つのときは、キーにMat番号を付けない
        std::string materialPrefix = (materialCount == 1) ? prefix : prefix + "Mat" + std::to_string(i) + "_";
        BindMaterialProperties(materialPrefix, model->GetMaterial(i));
    }
}

void PropertyBinder::BindAnimationModel(const std::string& groupName, AnimationModel* model)
{
    animationBindMap_[groupName] = { model };

    auto* transform = &model->GetTransform();
    std::string prefix = groupName + "_";

    Bind(prefix + "Trans", &transform->translation_, { 0.0f, 0.0f, 0.0f }, 0.1f);
    BindRotation(prefix + "Rot", &transform->rotation_, 0.01f);
    Bind(prefix + "Scale", &transform->scale_, { 1.0f, 1.0f, 1.0f }, 0.1f);

    size_t materialCount = model->GetMaterialCount();
    for (size_t i = 0; i < materialCount; ++i)
    {
        std::string materialPrefix = (materialCount == 1) ? prefix : prefix + "Mat" + std::to_string(i) + "_";
        BindMaterialProperties(materialPrefix, model->GetMaterial(i));
    }
}

void PropertyBinder::BindModelName(
    const std::string& key,
    std::string* currentModelName,
    const std::string& defaultName,
    std::function<void(const std::string&)> onChange)
{
    auto* parameterStore = &ParameterStore::GetInstance();

    // 保存した名前が無ければ、初期値を入れておく
    std::string loadedName = parameterStore->GetStringValue(groupPath_, key);
    if (loadedName.empty())
    {
        *currentModelName = defaultName;
        parameterStore->SetValue(groupPath_, key, defaultName);
    }
    else
    {
        *currentModelName = loadedName;
    }

    keys_.push_back(key);
    RegisterRevert(key, std::any(defaultName), [this, key, currentModelName, onChange]()
        {
            *currentModelName = ParameterStore::GetInstance().GetStringValue(groupPath_, key);
            if (onChange)
            {
                onChange(*currentModelName);
            }
        });

#ifdef ENABLE_IMGUI
    items_[key] = [this, currentModelName, onChange, key](const std::string& nameOverride) {
        std::vector<std::string> modelNames = ModelManager::GetInstance().GetLoadedModelNames();
        if (modelNames.empty()) return false;

        int currentIndex = 0;
        for (int i = 0; i < modelNames.size(); ++i)
        {
            if (modelNames[i] == *currentModelName)
            {
                currentIndex = i;
                break;
            }
        }

        std::vector<const char*> items(modelNames.size());
        for (size_t i = 0; i < modelNames.size(); ++i)
        {
            items[i] = modelNames[i].c_str();
        }

        std::string label = MakeLabel(key, nameOverride);

        if (ImGui::Combo(label.c_str(), &currentIndex, items.data(), static_cast<int>(items.size())))
        {
            *currentModelName = modelNames[currentIndex];
            ParameterStore::GetInstance().SetValue(groupPath_, key, *currentModelName);

            if (onChange)
            {
                onChange(*currentModelName);
            }
            return true;
        }
        return false;
        };
#endif
}

bool PropertyBinder::DrawModel(const std::string& groupName, const std::string& customLabel)
{
#ifdef ENABLE_IMGUI
    std::string prefix = groupName + "_";
    std::string displayLabel = customLabel.empty() ? groupName : customLabel;
    // 絞り込んでいる間は見出しが消えるので、どのモデルの項目かを名前の前に付ける
    const std::string labelPrefix = Inspector::IsFiltering() ? displayLabel + ": " : "";

    Model* targetModel = modelBindMap_.count(groupName) ? modelBindMap_[groupName].model : nullptr;
    bool isChanged = false;

    ImGui::PushID(groupName.c_str());
    if (EditorGui::Section(displayLabel))
    {
        EditorGui::SubHeading("トランスフォーム");
        isChanged |= Draw(prefix + "Trans", labelPrefix + "位置");
        isChanged |= Draw(prefix + "Rot", labelPrefix + "回転 (ラジアン)");
        isChanged |= Draw(prefix + "Scale", labelPrefix + "大きさ (倍)");

        isChanged |= DrawMaterialUI(targetModel, prefix, &ParameterStore::GetInstance(), groupPath_);
    }
    ImGui::PopID();

    return isChanged;
#else
    return false;
#endif
}

void PropertyBinder::DrawAnimationModel(const std::string& groupName, const std::string& customLabel)
{
#ifdef ENABLE_IMGUI
    std::string prefix = groupName + "_";
    std::string displayLabel = customLabel.empty() ? groupName : customLabel;
    const std::string labelPrefix = Inspector::IsFiltering() ? displayLabel + ": " : "";

    AnimationModel* targetModel = animationBindMap_.count(groupName) ? animationBindMap_[groupName].model : nullptr;

    ImGui::PushID(groupName.c_str());
    if (EditorGui::Section(displayLabel))
    {
        EditorGui::SubHeading("トランスフォーム");
        Draw(prefix + "Trans", labelPrefix + "位置");
        Draw(prefix + "Rot", labelPrefix + "回転 (ラジアン)");
        Draw(prefix + "Scale", labelPrefix + "大きさ (倍)");

        DrawMaterialUI(targetModel, prefix, &ParameterStore::GetInstance(), groupPath_);
    }
    ImGui::PopID();
#endif
}

void PropertyBinder::BindSprite(const std::string& groupName, Sprite* sprite)
{
    SpriteMaterial* material = sprite->GetMaterial();
    UVTransform& uvTransform = sprite->GetUVTransform();

    std::string prefix = groupName + "_";
    spriteBindMap_[groupName] = sprite;

    // トランスフォーム
    Bind(prefix + "Pos", &sprite->GetPosition(), { 0.0f, 0.0f }, 1.0f);
    Bind(prefix + "Size", &sprite->GetSize(), { 100.0f, 100.0f }, 1.0f);
    Bind(prefix + "Rot", &sprite->GetRotation(), 0.0f, 0.01f);
    Bind(prefix + "Anchor", sprite->GetAnchorPointPointer(), { 0.0f, 0.0f }, 0.01f);
    Bind(prefix + "ScreenAnchor", sprite->GetScreenAnchorPointer(), sprite->GetScreenAnchor(), 0.01f, 0.0f, 1.0f);

    // 見た目
    BindColor(prefix + "Color", sprite->GetColorPointer(), 0xFFFFFFFF);
    BindTexture(
        prefix + "Tex",
        sprite->GetTextureName(),
        [sprite](const std::string& newName) { sprite->SetTexture(newName); },
        "white1x1",
        TextureType::UI
    );

    Bind(prefix + "Visible", sprite->GetVisiblePointer(), true);
    Bind(prefix + "Layer", sprite->GetLayerOrderPointer(), 0, 1.0f);

    // UV
    Bind(prefix + "UVTrans", &uvTransform.translation, { 0.0f, 0.0f, 0.0f }, 0.01f);
    Bind(prefix + "UVRot", &uvTransform.rotation, { 0.0f, 0.0f, 0.0f }, 0.01f);
    Bind(prefix + "UVScale", &uvTransform.scale, { 1.0f, 1.0f, 1.0f }, 0.01f);
    Bind(prefix + "UVRect", sprite->GetUVRectPointer(), { 0.0f, 0.0f, 1.0f, 1.0f }, 0.001f, 0.0f, 1.0f);

    // ディゾルブ
    BindBool(prefix + "DisEnable", &material->enableDissolve, false);
    BindTexture(
        prefix + "DisTex",
        sprite->GetDissolveTextureName(),
        [sprite](const std::string& newName) { sprite->SetDissolveTexture(newName); },
        "white1x1",
        TextureType::Noise
    );
    Bind(prefix + "DisThres", &material->dissolveThreshold, 0.5f, 0.01f, 0.0f, 1.0f);
    Bind(prefix + "EdgeWidth", &material->edgeWidth, 0.05f, 0.001f, 0.0f, 0.5f);
    Bind(prefix + "EdgeInten", &material->edgeIntensity, 2.0f, 0.1f, 0.0f, 10.0f);
    BindColor(prefix + "EdgeColor", &material->edgeColor, { 1.0f, 0.5f, 0.0f });
}

void PropertyBinder::BindTextElement(const std::string& groupName, Text* text, bool shouldBindContent)
{
    std::string prefix = groupName + "_";
    textBindMap_[groupName] = { text, shouldBindContent };

    // 文字列とフォント
    if (shouldBindContent)
    {
        BindString(prefix + "Content", text->GetText(),
            [text](const std::string& newText) { text->SetText(newText); }, true);
    }
    BindFontName(prefix + "Font", text->GetFontName(),
        [text](const std::string& newFontName) { text->SetFont(newFontName); });

    // 配置
    Bind(prefix + "Pos", text->GetPositionPointer(), *text->GetPositionPointer(), 1.0f);
    Bind(prefix + "ScreenAnchor", text->GetScreenAnchorPointer(), *text->GetScreenAnchorPointer(), 0.01f, 0.0f, 1.0f);
    Bind(prefix + "Pivot", text->GetPivotPointer(), *text->GetPivotPointer(), 0.01f, 0.0f, 1.0f);
    BindCombo(prefix + "Align", text->GetAlignPointer(), *text->GetAlignPointer(), "左 (上) 揃え\0中央揃え\0右 (下) 揃え\0");
    BindCombo(prefix + "Direction", text->GetDirectionPointer(), *text->GetDirectionPointer(), "横書き\0縦書き\0");
    Bind(prefix + "WrapLength", text->GetWrapLengthPointer(), *text->GetWrapLengthPointer(), 1.0f, 0.0f, 4000.0f);

    // 見た目
    Bind(prefix + "FontSize", text->GetFontSizePointer(), *text->GetFontSizePointer(), 0.5f, 1.0f, 512.0f);
    Bind(prefix + "LineSpacing", text->GetLineSpacingPointer(), *text->GetLineSpacingPointer(), 0.01f, 0.1f, 5.0f);
    Bind(prefix + "CharSpacing", text->GetCharacterSpacingPointer(), *text->GetCharacterSpacingPointer(), 0.1f, -100.0f, 200.0f);
    BindColor(prefix + "Color", text->GetColorPointer(), *text->GetColorPointer());
    Bind(prefix + "OutlineWidth", text->GetOutlineWidthPointer(), *text->GetOutlineWidthPointer(), 0.1f, 0.0f, 16.0f);
    BindColor(prefix + "OutlineColor", text->GetOutlineColorPointer(), *text->GetOutlineColorPointer());
    Bind(prefix + "ShadowOffset", text->GetShadowOffsetPointer(), *text->GetShadowOffsetPointer(), 0.1f, -100.0f, 100.0f);
    BindColor(prefix + "ShadowColor", text->GetShadowColorPointer(), *text->GetShadowColorPointer());
    Bind(prefix + "ShadowSoftness", text->GetShadowSoftnessPointer(), *text->GetShadowSoftnessPointer(), 0.1f, 0.0f, 16.0f);
    Bind(prefix + "ShadowSpread", text->GetShadowSpreadPointer(), *text->GetShadowSpreadPointer(), 0.1f, 0.0f, 16.0f);

    Bind(prefix + "Visible", text->GetVisiblePointer(), *text->GetVisiblePointer());
    Bind(prefix + "Layer", text->GetLayerOrderPointer(), *text->GetLayerOrderPointer(), 1.0f);
}

void PropertyBinder::DrawTextElement(const std::string& groupName, const std::string& customLabel)
{
#ifdef ENABLE_IMGUI
    std::string prefix = groupName + "_";
    std::string displayLabel = customLabel.empty() ? groupName : customLabel;
    const std::string labelPrefix = Inspector::IsFiltering() ? displayLabel + ": " : "";

    ImGui::PushID(groupName.c_str());

    if (EditorGui::Section(displayLabel))
    {
        ImGui::Indent(12.0f);

        EditorGui::SubHeading("基本");
        Draw(prefix + "Visible", labelPrefix + "表示する");
        Draw(prefix + "Layer", labelPrefix + "描画順");

        auto foundText = textBindMap_.find(groupName);
        Text* text = (foundText != textBindMap_.end()) ? foundText->second.text : nullptr;

        EditorGui::SubHeading("文字");
        if (foundText != textBindMap_.end() && foundText->second.shouldBindContent)
        {
            Draw(prefix + "Content", labelPrefix + "文字列");
        }
        Draw(prefix + "Font", labelPrefix + "フォント");

        EditorGui::SubHeading("配置");
        if (text != nullptr && !Inspector::IsFiltering())
        {
            DrawAnchorPreset(prefix + "ScreenAnchor", text->GetScreenAnchorPointer(), prefix + "Pivot", text->GetPivotPointer());
        }
        Draw(prefix + "ScreenAnchor", labelPrefix + "画面基準 (0,0=左上 1,1=右下)");
        Draw(prefix + "Pos", labelPrefix + "位置 (画面基準からのずれ)");
        Draw(prefix + "Pivot", labelPrefix + "文章の基準点 (0,0=左上 1,1=右下)");
        Draw(prefix + "Direction", labelPrefix + "書く向き");
        Draw(prefix + "Align", labelPrefix + "行の揃え");
        Draw(prefix + "WrapLength", labelPrefix + "折り返す長さ (0 = 折り返さない)");
        if (text != nullptr && !Inspector::IsFiltering())
        {
            const Vector2 textSize = text->MeasureSize();
            ImGui::Text("大きさ: %.0f x %.0f", textSize.x, textSize.y);
        }

        EditorGui::SubHeading("見た目");
        Draw(prefix + "FontSize", labelPrefix + "文字の大きさ");
        Draw(prefix + "LineSpacing", labelPrefix + "行間 (倍)");
        Draw(prefix + "CharSpacing", labelPrefix + "字間 (ピクセル)");
        Draw(prefix + "Color", labelPrefix + "文字の色");
        Draw(prefix + "OutlineWidth", labelPrefix + "アウトラインの太さ");
        Draw(prefix + "OutlineColor", labelPrefix + "アウトラインの色");

        EditorGui::SubHeading("影");
        Draw(prefix + "ShadowColor", labelPrefix + "影の色 (アルファ 0 で出さない)");
        Draw(prefix + "ShadowOffset", labelPrefix + "影のオフセット (ピクセル)");
        Draw(prefix + "ShadowSoftness", labelPrefix + "影のぼかし (ピクセル)");
        Draw(prefix + "ShadowSpread", labelPrefix + "影の広がり (ピクセル)");

        ImGui::Unindent(12.0f);
    }

    ImGui::PopID();
#endif
}

void PropertyBinder::DrawSprite(const std::string& groupName, const std::string& customLabel)
{
#ifdef ENABLE_IMGUI
    std::string prefix = groupName + "_";
    ParameterStore* parameterStore = &ParameterStore::GetInstance();
    std::string displayLabel = customLabel.empty() ? groupName : customLabel;
    const std::string labelPrefix = Inspector::IsFiltering() ? displayLabel + ": " : "";

    ImGui::PushID(groupName.c_str());

    if (EditorGui::Section(displayLabel))
    {
        ImGui::Indent(12.0f);

        EditorGui::SubHeading("基本");
        Draw(prefix + "Visible", labelPrefix + "表示する");
        Draw(prefix + "Layer", labelPrefix + "描画順");

        EditorGui::SubHeading("トランスフォーム");
        if (auto foundSprite = spriteBindMap_.find(groupName); foundSprite != spriteBindMap_.end() && !Inspector::IsFiltering())
        {
            Sprite* sprite = foundSprite->second;
            DrawAnchorPreset(prefix + "ScreenAnchor", sprite->GetScreenAnchorPointer(), prefix + "Anchor", sprite->GetAnchorPointPointer());
        }
        Draw(prefix + "Pos", labelPrefix + "位置");
        Draw(prefix + "Size", labelPrefix + "大きさ");
        Draw(prefix + "Rot", labelPrefix + "回転 (ラジアン)");
        Draw(prefix + "Anchor", labelPrefix + "基準点 (0,0=左上 1,1=右下)");
        Draw(prefix + "ScreenAnchor", labelPrefix + "画面基準 (0,0=左上 1,1=右下)");

        EditorGui::SubHeading("見た目");
        Draw(prefix + "Color", labelPrefix + "色");
        Draw(prefix + "Tex", labelPrefix + "テクスチャ");

        const ImGuiTreeNodeFlags nodeFlags = ImGuiTreeNodeFlags_Framed | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (EditorGui::TreeNode("UV###UVTransform", nodeFlags))
        {
            Draw(prefix + "UVRect", labelPrefix + "切り出す範囲 (u0, v0, u1, v1)");
            Draw(prefix + "UVTrans", labelPrefix + "UV の位置");
            Draw(prefix + "UVRot", labelPrefix + "UV の回転");
            Draw(prefix + "UVScale", labelPrefix + "UV の大きさ");
            EditorGui::TreePop();
        }

        if (EditorGui::TreeNode("ディゾルブ###Dissolve", nodeFlags))
        {
            Draw(prefix + "DisEnable", labelPrefix + "ディゾルブを使う");

            if (parameterStore->GetIntValue(groupPath_, prefix + "DisEnable") > 0)
            {
                ImGui::Indent(10.0f);
                Draw(prefix + "DisTex", labelPrefix + "ノイズのテクスチャ");
                Draw(prefix + "DisThres", labelPrefix + "進み具合");
                Draw(prefix + "EdgeWidth", labelPrefix + "縁の幅");
                Draw(prefix + "EdgeInten", labelPrefix + "縁の光の強さ");
                Draw(prefix + "EdgeColor", labelPrefix + "縁の色");
                ImGui::Unindent(10.0f);
            }
            EditorGui::TreePop();
        }

        ImGui::Unindent(12.0f);
    }

    ImGui::PopID();
#endif
}

void PropertyBinder::BindTexture(
    const std::string& key,
    const std::string& initialValue,
    std::function<void(const std::string&)> onValueChanged,
    const std::string& defaultName,
    TextureType filterType)
{
    auto* parameterStore = &ParameterStore::GetInstance();

    // initialValueが空なら、defaultNameを初期値にする
    std::string valueToSave = initialValue.empty() ? defaultName : initialValue;
    parameterStore->AddItem(groupPath_, key, valueToSave);

    std::string savedValue = parameterStore->GetStringValue(groupPath_, key);
    if (onValueChanged)
    {
        // 保存されていた名前のテクスチャがなければ、どのJSONのどの項目かを出す
        DevError::ScopedContext context(DescribeKey(key));
        onValueChanged(savedValue);
    }
    RegisterRevert(key, std::any(valueToSave), [this, key, onValueChanged]()
        {
            if (onValueChanged)
            {
                onValueChanged(ParameterStore::GetInstance().GetStringValue(groupPath_, key));
            }
        });

#ifdef ENABLE_IMGUI
    // 項目名と画像を縦に並べて自分で描くので、Drawに項目名を左へ描かせない
    selfLabeledKeys_.insert(key);

    items_[key] = [this, key, filterType, onValueChanged](const std::string& nameOverride)
        {
        auto& textureManager = TextureManager::GetInstance();
        auto* shaderDescriptorHeap = this->engine_->GetShaderDescriptorHeap();
        auto* parameterStore = &ParameterStore::GetInstance();

        std::string currentName = parameterStore->GetStringValue(groupPath_, key);
        uint32_t currentHandle = textureManager.Get(currentName);
        auto currentGpuHandle = shaderDescriptorHeap->GetGPUHandle(currentHandle);
        const auto* currentMeta = textureManager.GetMetaData(currentName);

        bool isCubeMap = (currentMeta && currentMeta->type == TextureType::CubeMap);
        bool hasValueChanged = false;
        std::string newName = currentName;

        std::string displayLabel = nameOverride.empty() ? key : nameOverride;
        ImGui::Text("%s", displayLabel.c_str());

        // プレビューボタン
        bool shouldOpenPopup = false;
        ImVec2 previewSize(64.0f, 64.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.3f, 0.3f, 0.3f, 1.0f));

        if (isCubeMap)
        {
            if (ImGui::Button("CUBE\nMAP", previewSize))
            {
                shouldOpenPopup = true;
            }
        }
        else if (currentGpuHandle.ptr != 0)
        {
            if (ImGui::ImageButton(key.c_str(), (ImTextureID)currentGpuHandle.ptr, previewSize))
            {
                shouldOpenPopup = true;
            }
        }
        else
        {
            if (ImGui::Button("なし", previewSize))
            {
                shouldOpenPopup = true;
            }
        }
        ImGui::PopStyleColor();

        if (ImGui::IsItemHovered())
        {
            ImGui::BeginTooltip();
            ImGui::Text("名前: %s", currentName.c_str());
            if (!isCubeMap && currentGpuHandle.ptr != 0)
            {
                ImGui::Image((ImTextureID)currentGpuHandle.ptr, ImVec2(128.0f, 128.0f));
            }
            ImGui::EndTooltip();
        }

        ImGui::SameLine();

        // 名前を直接入力する欄
        char buffer[256];
        strncpy_s(buffer, currentName.c_str(), _TRUNCATE);

        if (ImGui::InputText(("##TexName_" + key).c_str(), buffer, sizeof(buffer)))
        {
            newName = buffer;
            hasValueChanged = true;
        }

        // 一覧から選ぶポップアップ
        std::string popupId = "Popup_" + key;
        if (shouldOpenPopup)
        {
            ImGui::OpenPopup(popupId.c_str());
        }

        ImGui::SetNextWindowSizeConstraints(ImVec2(300, 200), ImVec2(800, 600));
        if (ImGui::BeginPopup(popupId.c_str()))
        {
            const auto& allTextures = textureManager.GetAllTextures();
            ImVec2 btnSize(48.0f, 48.0f);
            float windowVisibleX2 = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
            int displayedCount = 0;

            for (size_t i = 0; i < allTextures.size(); i++)
            {
                const auto& data = allTextures[i];
                if (data.type != filterType) continue;

                auto hGPU = shaderDescriptorHeap->GetGPUHandle(data.handle);
                bool isSelected = (currentName == data.name);
                bool isItemCube = (data.type == TextureType::CubeMap);

                ImGui::PushID(static_cast<int>(i));
                ImGui::PushStyleColor(ImGuiCol_Button, isSelected ? ImVec4(1.0f, 1.0f, 0.0f, 1.0f) : ImVec4(0.2f, 0.2f, 0.2f, 1.0f));

                bool isClicked = false;
                if (isItemCube)
                {
                    if (ImGui::Button("CUBE", btnSize))
                    {
                        isClicked = true;
                    }
                }
                else
                {
                    if (ImGui::ImageButton("Tex", (ImTextureID)hGPU.ptr, btnSize))
                    {
                        isClicked = true;
                    }
                }
                ImGui::PopStyleColor();

                if (isClicked)
                {
                    newName = data.name;
                    hasValueChanged = true;
                    ImGui::CloseCurrentPopup();
                }

                if (ImGui::IsItemHovered())
                {
                    ImGui::BeginTooltip();
                    ImGui::Text("名前: %s", data.name.c_str());
                    ImGui::Separator();
                    if (!isItemCube && hGPU.ptr != 0)
                    {
                        ImGui::Image((ImTextureID)hGPU.ptr, ImVec2(128.0f, 128.0f));
                    }
                    ImGui::EndTooltip();
                }
                ImGui::PopID();

                // 入りきらなくなったら次の行へ折り返す
                float nextBtnX2 = ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + btnSize.x;
                if (nextBtnX2 < windowVisibleX2)
                {
                    ImGui::SameLine();
                }
                displayedCount++;
            }

            if (displayedCount == 0)
            {
                ImGui::TextUnformatted("この種類のテクスチャはない");
            }
            ImGui::EndPopup();
        }

        if (hasValueChanged)
        {
            parameterStore->SetValue(groupPath_, key, newName);
            if (onValueChanged)
            {
                onValueChanged(newName);
            }
            return true;
        }
        return false;
        };
#endif
}

void PropertyBinder::BindTexture(
    const std::string& key,
    std::string* currentTextureName,
    uint32_t* currentTextureHandle,
    const std::string& defaultName,
    TextureType filterType,
    std::function<void()> callback)
{
    if (!currentTextureName || !currentTextureHandle) return;

    BindTexture(key, *currentTextureName,
        [currentTextureName, currentTextureHandle, callback](const std::string& newName)
        {
            *currentTextureName = newName;
            *currentTextureHandle = TextureManager::GetInstance().Get(newName);

            if (callback)
            {
                callback();
            }
        },
        defaultName,
        filterType
    );
}

void PropertyBinder::BindMaterialProperties(const std::string& prefix, MaterialInstance* handle)
{
    if (!handle || !handle->materialData) return;

    MaterialData* materialData = handle->materialData;

    BindTexture(prefix + "AlbedoMap", &handle->textureName, &handle->textureHandle, "white1x1", TextureType::Albedo);
    BindTexture(prefix + "EnvMapTex", &handle->envMapName, &handle->envMapHandle, "pure_sky", TextureType::CubeMap);
    BindTexture(prefix + "NormalMapTex", &handle->normalMapName, &handle->normalMapHandle, "normal_01", TextureType::Normal);
    BindTexture(prefix + "DissolveTex", &handle->dissolveMapName, &handle->dissolveMapHandle, "white1x1", TextureType::Noise);
    BindTexture(prefix + "ToonRampTex", &handle->toonRampName, &handle->toonRampHandle, "toon_ramp_01", TextureType::Toon);

    auto onUVChange = [handle]()
        {
            handle->materialData->uvTransform = handle->uvTransformData.MakeMatrix();
        };

    Bind(prefix + "UVTrans", &handle->uvTransformData.translation, { 0.0f, 0.0f, 0.0f }, 0.01f, onUVChange);
    Bind(prefix + "UVRot", &handle->uvTransformData.rotation, { 0.0f, 0.0f, 0.0f }, 0.01f, onUVChange);
    Bind(prefix + "UVScale", &handle->uvTransformData.scale, { 1.0f, 1.0f, 1.0f }, 0.01f, onUVChange);

    BindColor(prefix + "Color", &materialData->color, { 1.0f, 1.0f, 1.0f, 1.0f });
    BindBool(prefix + "Lighting", &materialData->enableLighting, true);
    BindCombo(prefix + "LightMode", &materialData->lightMode, 1, "ハーフランバート\0スペキュラ\0トゥーン\0PBR\0");
    Bind(prefix + "DiffuseRef", &materialData->diffuseReflection, 4.0f, 0.01f, 0.0f, 1.0f);
    Bind(prefix + "Shininess", &materialData->shininess, 50.0f, 0.1f, 1.0f, 256.0f);
    Bind(prefix + "EnvMapInt", &materialData->environmentMapIntensity, 0.0f, 0.01f, 0.0f, 10.0f);

    Bind(prefix + "Roughness", &materialData->roughness, 0.5f, 0.01f, 0.0f, 1.0f);
    Bind(prefix + "Metalness", &materialData->metalness, 0.0f, 0.01f, 0.0f, 1.0f);
    BindColor(prefix + "SpecColor", &materialData->specularColor, { 1.0f, 1.0f, 1.0f, 1.0f });
    Bind(prefix + "Emissive", &materialData->emissiveIntensity, 1.0f, 0.1f, 0.0f, 100.0f);
    Bind(prefix + "AlphaThres", &materialData->alphaTestThreshold, 0.01f, 0.01f, 0.0f, 1.0f);
    BindBool(prefix + "Wet", &materialData->enableWetness, false);

    BindBool(prefix + "AddShadow", &materialData->addShadow, true);
    Bind(prefix + "ShadowBias", &materialData->shadowBias, 0.0005f, 0.0001f, 0.0f, 0.1f);
    Bind(prefix + "ShadowDens", &materialData->shadowDensity, 0.8f, 0.01f, 0.0f, 0.99f);
    Bind(prefix + "ShadowEnv", &materialData->shadowEnvStrength, 0.0f, 0.01f, 0.0f, 1.0f);
    Bind(prefix + "ShadowSoft", &materialData->shadowSoftness, 0.0f, 0.01f, 0.0f, 5.0f);

    BindBool(prefix + "RimEnable", &materialData->enableRim, false);
    BindBool(prefix + "RimUseDir", &materialData->rimUseLightDir, false);
    Bind(prefix + "RimPower", &materialData->rimPower, 3.0f, 0.1f, 0.0f, 20.0f);
    Bind(prefix + "RimInten", &materialData->rimIntensity, 1.0f, 0.1f, 0.0f, 10.0f);
    BindColor(prefix + "RimColor", &materialData->rimColor, { 1.0f, 1.0f, 1.0f });

    BindBool(prefix + "DisEnable", &materialData->enableDissolve, false);
    Bind(prefix + "DisThres", &materialData->dissolveThreshold, 0.5f, 0.01f, 0.0f, 1.0f);
    Bind(prefix + "EdgeWidth", &materialData->edgeWidth, 0.05f, 0.001f, 0.0f, 0.5f);
    Bind(prefix + "EdgeInten", &materialData->edgeIntensity, 2.0f, 0.1f, 0.0f, 10.0f);
    BindColor(prefix + "EdgeColor", &materialData->edgeColor, { 1.0f, 0.5f, 0.0f });

    BindBool(prefix + "NormEnable", &materialData->enableNormalMap, false);
    Bind(prefix + "NormTile", &materialData->normalTiling, 1.0f, 0.1f, 0.1f, 50.0f);
    Bind(prefix + "NormInten", &materialData->normalIntensity, 1.0f, 0.01f, 0.0f, 10.0f);

    BindBool(prefix + "OutlineEnable", &materialData->enableOutline, false);
    Bind(prefix + "OutlineWidth", &materialData->outlineWidth, 1.0f, 0.1f, 0.0f, 50.0f);
    BindColor(prefix + "OutlineColor", &materialData->outlineColor, { 0.0f, 0.0f, 0.0f, 1.0f });
}

template <typename ModelType>
bool PropertyBinder::DrawMaterialUI(ModelType* targetModel, const std::string& prefix, ParameterStore* parameterStore, const std::vector<std::string>& groupPath)
{
#ifdef ENABLE_IMGUI
    if (!targetModel) return false;

    bool isChanged = false;
    size_t materialCount = targetModel->GetMaterialCount();

    // すべてのマテリアルにまとめて掛ける操作
    ImGui::PushStyleColor(ImGuiCol_Header, EditorGui::kSectionHeaderColor);
    const bool isBatchOpen = materialCount > 1 && !Inspector::IsFiltering() && ImGui::TreeNodeEx("BatchOperations", ImGuiTreeNodeFlags_Framed, "まとめて変える (すべてのマテリアル)");
    ImGui::PopStyleColor();
    if (isBatchOpen)
    {
        static Vector4 batchColor = { 1.0f, 1.0f, 1.0f, 1.0f };
        ImGui::ColorEdit4("色##BatchColor", &batchColor.x, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaPreview);
        ImGui::SameLine();
        if (ImGui::Button("すべてに掛ける##ApplyBatchColor"))
        {
            targetModel->SetColor(batchColor);
            isChanged = true;
        }

        ImGui::Separator();

        static bool isBatchOutlineEnabled = false;
        static float batchOutlineWidth = 1.0f;
        if (ImGui::Checkbox("アウトライン##BatchOutline", &isBatchOutlineEnabled))
        {
            targetModel->SetEnableOutline(isBatchOutlineEnabled);
            isChanged = true;
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
        if (ImGui::DragFloat("太さ##BatchWidth", &batchOutlineWidth, 0.1f, 0.0f, 10.0f))
        {
            targetModel->SetOutlineWidth(batchOutlineWidth);
            isChanged = true;
        }

        ImGui::TreePop();
    }

    EditorGui::SubHeading("マテリアル");

    auto isOn = [&](const std::string& key) { return parameterStore->GetIntValue(groupPath, key) > 0; };
    auto drawMaterial = [&](const std::string& materialPrefix, const std::string& labelPrefix)
        {
            EditorGui::SubHeading("基本と質感");
            isChanged |= Draw(materialPrefix + "Color", labelPrefix + "色");
            isChanged |= Draw(materialPrefix + "Lighting", labelPrefix + "ライティングを使う");
            isChanged |= Draw(materialPrefix + "LightMode", labelPrefix + "照明の計算");

            const int currentMode = parameterStore->GetIntValue(groupPath, materialPrefix + "LightMode");
            ImGui::Indent(10.0f);
            if (currentMode == 3)
            {
                isChanged |= Draw(materialPrefix + "Roughness", labelPrefix + "ラフネス");
                isChanged |= Draw(materialPrefix + "Metalness", labelPrefix + "メタリック");
            }
            else
            {
                isChanged |= Draw(materialPrefix + "Shininess", labelPrefix + "スペキュラの鋭さ");
                isChanged |= Draw(materialPrefix + "SpecColor", labelPrefix + "スペキュラの色");
                isChanged |= Draw(materialPrefix + "DiffuseRef", labelPrefix + "ディフューズの反射率");
            }
            ImGui::Unindent(10.0f);

            isChanged |= Draw(materialPrefix + "EnvMapInt", labelPrefix + "環境マップの映り込み");
            isChanged |= Draw(materialPrefix + "Emissive", labelPrefix + "発光の強さ");
            isChanged |= Draw(materialPrefix + "AlphaThres", labelPrefix + "アルファテストのしきい値");
            isChanged |= Draw(materialPrefix + "Wet", labelPrefix + "雨で濡れる");

            EditorGui::SubHeading("テクスチャ");
            isChanged |= Draw(materialPrefix + "AlbedoMap", labelPrefix + "メインテクスチャ");
            isChanged |= Draw(materialPrefix + "EnvMapTex", labelPrefix + "環境マップ");
            isChanged |= Draw(materialPrefix + "ToonRampTex", labelPrefix + "トゥーンランプ");

            const ImGuiTreeNodeFlags optionFlags = ImGuiTreeNodeFlags_SpanAvailWidth;
            if (EditorGui::TreeNode("影###ShadowSettings", optionFlags))
            {
                isChanged |= Draw(materialPrefix + "AddShadow", labelPrefix + "影を受ける");
                if (isOn(materialPrefix + "AddShadow"))
                {
                    isChanged |= Draw(materialPrefix + "ShadowDens", labelPrefix + "影の濃さ");
                    isChanged |= Draw(materialPrefix + "ShadowEnv", labelPrefix + "環境光の影の強さ");
                    isChanged |= Draw(materialPrefix + "ShadowBias", labelPrefix + "影のバイアス");
                    isChanged |= Draw(materialPrefix + "ShadowSoft", labelPrefix + "影の柔らかさ");
                }
                EditorGui::TreePop();
            }

            if (EditorGui::TreeNode("法線マップ###NormalMapSettings", optionFlags))
            {
                isChanged |= Draw(materialPrefix + "NormEnable", labelPrefix + "法線マップを使う");
                if (isOn(materialPrefix + "NormEnable"))
                {
                    isChanged |= Draw(materialPrefix + "NormalMapTex", labelPrefix + "法線マップ");
                    isChanged |= Draw(materialPrefix + "NormInten", labelPrefix + "凹凸の強さ");
                    isChanged |= Draw(materialPrefix + "NormTile", labelPrefix + "法線マップの繰り返し");
                }
                EditorGui::TreePop();
            }

            if (EditorGui::TreeNode("リムライト###RimLightSettings", optionFlags))
            {
                isChanged |= Draw(materialPrefix + "RimEnable", labelPrefix + "リムライトを使う");
                if (isOn(materialPrefix + "RimEnable"))
                {
                    isChanged |= Draw(materialPrefix + "RimColor", labelPrefix + "リムライトの色");
                    isChanged |= Draw(materialPrefix + "RimInten", labelPrefix + "リムライトの強さ");
                    isChanged |= Draw(materialPrefix + "RimPower", labelPrefix + "リムライトの鋭さ");
                    isChanged |= Draw(materialPrefix + "RimUseDir", labelPrefix + "ライトの向きに合わせる");
                }
                EditorGui::TreePop();
            }

            if (EditorGui::TreeNode("アウトラインとディゾルブ###EffectSettings", optionFlags))
            {
                isChanged |= Draw(materialPrefix + "OutlineEnable", labelPrefix + "アウトラインを使う");
                if (isOn(materialPrefix + "OutlineEnable"))
                {
                    isChanged |= Draw(materialPrefix + "OutlineWidth", labelPrefix + "アウトラインの太さ");
                    isChanged |= Draw(materialPrefix + "OutlineColor", labelPrefix + "アウトラインの色");
                }
                isChanged |= Draw(materialPrefix + "DisEnable", labelPrefix + "ディゾルブを使う");
                if (isOn(materialPrefix + "DisEnable"))
                {
                    isChanged |= Draw(materialPrefix + "DissolveTex", labelPrefix + "ノイズのテクスチャ");
                    isChanged |= Draw(materialPrefix + "DisThres", labelPrefix + "進み具合");
                    isChanged |= Draw(materialPrefix + "EdgeWidth", labelPrefix + "縁の幅");
                    isChanged |= Draw(materialPrefix + "EdgeInten", labelPrefix + "縁の光の強さ");
                    isChanged |= Draw(materialPrefix + "EdgeColor", labelPrefix + "縁の色");
                }
                EditorGui::TreePop();
            }

            if (EditorGui::TreeNode("UV###UVSettings", optionFlags))
            {
                Draw(materialPrefix + "UVTrans", labelPrefix + "UV の位置");
                Draw(materialPrefix + "UVRot", labelPrefix + "UV の回転");
                Draw(materialPrefix + "UVScale", labelPrefix + "UV の大きさ");
                EditorGui::TreePop();
            }
        };

    auto makeMaterialPrefix = [&](size_t materialIndex)
        {
            return (materialCount == 1) ? prefix : prefix + "Mat" + std::to_string(materialIndex) + "_";
        };
    auto makeMaterialName = [&](size_t materialIndex)
        {
            return (materialCount == 1) ? std::string("マテリアル") : "マテリアル " + std::to_string(materialIndex);
        };

    if (Inspector::IsFiltering())
    {
        // タブの中は見えないので、どのマテリアルかを名前の前に付けて全部並べる
        for (size_t i = 0; i < materialCount; ++i)
        {
            ImGui::PushID(static_cast<int>(i));
            drawMaterial(makeMaterialPrefix(i), makeMaterialName(i) + ": ");
            ImGui::PopID();
        }
    }
    else if (materialCount > 0 && ImGui::BeginTabBar("MaterialTabs", ImGuiTabBarFlags_FittingPolicyScroll))
    {
        for (size_t i = 0; i < materialCount; ++i)
        {
            if (ImGui::BeginTabItem(makeMaterialName(i).c_str()))
            {
                drawMaterial(makeMaterialPrefix(i), "");
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
    }

    return isChanged;
#else
    return false;
#endif
}

void PropertyBinder::BindString(
    const std::string& key,
    const std::string& defaultValue,
    std::function<void(const std::string&)> onChange,
    bool isMultiline)
{
    auto* parameterStore = &ParameterStore::GetInstance();

    if (items_.find(key) == items_.end())
    {
        keys_.push_back(key);
    }
    parameterStore->AddItem(groupPath_, key, defaultValue);

    if (onChange)
    {
        // 保存されていた名前でモデルなどを探すときに、どのJSONのどの項目かを出せるようにする
        DevError::ScopedContext context(DescribeKey(key));
        onChange(parameterStore->GetStringValue(groupPath_, key));
    }
    RegisterRevert(key, std::any(defaultValue), [this, key, onChange]()
        {
            if (onChange)
            {
                onChange(ParameterStore::GetInstance().GetStringValue(groupPath_, key));
            }
        });

#ifdef ENABLE_IMGUI
    items_[key] = [this, key, onChange, isMultiline](const std::string& nameOverride)
        {
            auto* parameterStore = &ParameterStore::GetInstance();
            const std::string currentValue = parameterStore->GetStringValue(groupPath_, key);

            std::array<char, 1024> inputBuffer{};
            currentValue.copy(inputBuffer.data(), inputBuffer.size() - 1);

            const std::string label = MakeLabel(key, nameOverride);
            bool isChanged = false;
            if (isMultiline)
            {
                const ImVec2 inputSize(0.0f, ImGui::GetTextLineHeight() * 4.0f);
                isChanged = ImGui::InputTextMultiline(label.c_str(), inputBuffer.data(), inputBuffer.size(), inputSize);
            }
            else
            {
                isChanged = ImGui::InputText(label.c_str(), inputBuffer.data(), inputBuffer.size());
            }

            if (!isChanged)
            {
                return false;
            }

            const std::string newValue = inputBuffer.data();
            parameterStore->SetValue(groupPath_, key, newValue);
            if (onChange)
            {
                onChange(newValue);
            }
            return true;
        };
#endif
}

void PropertyBinder::BindFontName(
    const std::string& key,
    const std::string& defaultName,
    std::function<void(const std::string&)> onChange)
{
    auto* parameterStore = &ParameterStore::GetInstance();

    if (items_.find(key) == items_.end())
    {
        keys_.push_back(key);
    }
    parameterStore->AddItem(groupPath_, key, defaultName);

    if (onChange)
    {
        onChange(parameterStore->GetStringValue(groupPath_, key));
    }
    RegisterRevert(key, std::any(defaultName), [this, key, onChange]()
        {
            if (onChange)
            {
                onChange(ParameterStore::GetInstance().GetStringValue(groupPath_, key));
            }
        });

#ifdef ENABLE_IMGUI
    items_[key] = [this, key, onChange](const std::string& nameOverride)
        {
            auto* parameterStore = &ParameterStore::GetInstance();
            const std::vector<std::string>& fontNames = FontManager::GetInstance().GetFontNames();
            const std::string currentName = parameterStore->GetStringValue(groupPath_, key);

            bool isChanged = false;
            const std::string label = MakeLabel(key, nameOverride);
            if (ImGui::BeginCombo(label.c_str(), currentName.c_str()))
            {
                for (const std::string& fontName : fontNames)
                {
                    const bool isSelected = (fontName == currentName);
                    if (ImGui::Selectable(fontName.c_str(), isSelected) && !isSelected)
                    {
                        parameterStore->SetValue(groupPath_, key, fontName);
                        if (onChange)
                        {
                            onChange(fontName);
                        }
                        isChanged = true;
                    }
                    if (isSelected)
                    {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
            return isChanged;
        };
#endif
}

bool PropertyBinder::DrawAnchorPreset(const std::string& screenAnchorKey, Vector2* screenAnchor, const std::string& pivotKey, Vector2* pivot)
{
#ifdef ENABLE_IMGUI
    static const char* kAnchorNames[9] =
    {
        "左上", "上", "右上",
        "左", "中央", "右",
        "左下", "下", "右下",
    };

    auto* parameterStore = &ParameterStore::GetInstance();
    bool isChanged = false;

    ImGui::PushID(screenAnchorKey.c_str());
    for (int32_t anchorIndex = 0; anchorIndex < 9; ++anchorIndex)
    {
        const Vector2 anchorVector = ToAnchorVector(static_cast<UIAnchor>(anchorIndex));
        const bool isCurrent =
            screenAnchor->x == anchorVector.x && screenAnchor->y == anchorVector.y &&
            pivot->x == anchorVector.x && pivot->y == anchorVector.y;

        if (anchorIndex % 3 != 0)
        {
            ImGui::SameLine();
        }

        ImGui::PushID(anchorIndex);
        if (isCurrent)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        }
        if (ImGui::Button(isCurrent ? "*" : " ", ImVec2(24.0f, 24.0f)))
        {
            *screenAnchor = anchorVector;
            *pivot = anchorVector;
            parameterStore->SetValue(groupPath_, screenAnchorKey, *screenAnchor);
            parameterStore->SetValue(groupPath_, pivotKey, *pivot);
            isChanged = true;
        }
        if (isCurrent)
        {
            ImGui::PopStyleColor();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("%s", kAnchorNames[anchorIndex]);
        }
        ImGui::PopID();

        if (anchorIndex == 2)
        {
            ImGui::SameLine();
            ImGui::TextUnformatted("配置プリセット");
        }
    }
    ImGui::PopID();
    return isChanged;
#else
    return false;
#endif
}

}
