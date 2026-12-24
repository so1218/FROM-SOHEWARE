#include "pch.h"
#include "Inspector.h"
#include "EditorGui.h"
#include "EditorWindowName.h"
#include "ImGuiManager.h"
#include "PropertyBinder.h"
#include "ParameterStore.h"
#include "GameObject.h"
#include "Collider.h"
#include "CollisionManager.h"
#include "DebugDraw.h"

namespace FS::Inspector
{

namespace
{

// アウトライナーの1行
struct Entry
{
    std::string category;
    std::string name;
    // 種類と名前をつないだもので、選んでいる物を見分ける
    std::string key;
    // PropertyBinderを渡されなかった物は空
    std::vector<std::string> groupPath;
    const GameObject* owner = nullptr;
};

constexpr size_t kFilterLength = 128;
constexpr float kMaxPickDistance = 5000.0f;

std::vector<std::string> definedCategories;
// imgui_layout.iniに書いて次の起動に持ち越す
std::map<std::string, bool> categoryOpenStates;
// ゲーム画面で物を選んだときに、アウトライナーで開く種類
std::string revealCategoryName;
constexpr const char* kCategorySettingsTypeName = "OutlinerCategories";
std::vector<Entry> currentEntries;
// インスペクターの見出しとクリックで選ぶのはBeginより前なので、前のフレームの一覧を使う
std::vector<Entry> previousEntries;

std::string selectedKey;
std::string selectedName;

char inspectorFilter[kFilterLength] = "";

// BeginとEndのあいだはtrue
bool isDrawingEntry = false;
bool hasDrawnSelectedEntry = false;

bool* outlinerOpenFlag = nullptr;
bool* inspectorOpenFlag = nullptr;

GameObject* pickedObject = nullptr;
int pickedFrame = -1;

Entry* FindEntry(std::vector<Entry>& entries, const std::string& key)
{
    auto it = std::find_if(entries.begin(), entries.end(), [&key](const Entry& entry) { return entry.key == key; });
    return it != entries.end() ? &*it : nullptr;
}

// 英字の大文字と小文字は区別しない
bool ContainsText(std::string_view text, std::string_view filter)
{
    if (filter.empty())
    {
        return true;
    }
    auto toLower = [](char character) { return static_cast<char>(std::tolower(static_cast<unsigned char>(character))); };
    auto it = std::search(text.begin(), text.end(), filter.begin(), filter.end(),
        [&toLower](char textCharacter, char filterCharacter) { return toLower(textCharacter) == toLower(filterCharacter); });
    return it != text.end();
}

bool HasUnsavedChanges(const Entry& entry)
{
    return !entry.groupPath.empty() && ParameterStore::GetInstance().HasUnsavedChanges(entry.groupPath[0]);
}

void Select(const Entry& entry)
{
    selectedKey = entry.key;
    selectedName = entry.name;
}

#ifdef ENABLE_IMGUI

std::vector<std::string> MakeCategoryOrder()
{
    std::vector<std::string> order = definedCategories;
    for (const Entry& entry : currentEntries)
    {
        if (std::find(order.begin(), order.end(), entry.category) == order.end())
        {
            order.push_back(entry.category);
        }
    }
    return order;
}

void DrawOutliner()
{
    if (!outlinerOpenFlag || !*outlinerOpenFlag)
    {
        return;
    }
    if (!ImGui::Begin(EditorWindowName::kOutliner, outlinerOpenFlag))
    {
        ImGui::End();
        return;
    }

    const ImGuiStyle& style = ImGui::GetStyle();

    for (const std::string& categoryName : MakeCategoryOrder())
    {
        std::vector<const Entry*> entries;
        for (const Entry& entry : currentEntries)
        {
            if (entry.category == categoryName)
            {
                entries.push_back(&entry);
            }
        }
        if (entries.empty())
        {
            continue;
        }

        const std::string categoryLabel = std::format("{}###Category/{}", categoryName, categoryName);

        // 前の起動で閉じた種類は閉じたまま始め、ゲーム画面で選んだ物の種類は開く
        const bool isRevealTarget = categoryName == revealCategoryName;
        const auto stateIt = categoryOpenStates.find(categoryName);
        if (isRevealTarget)
        {
            ImGui::SetNextItemOpen(true, ImGuiCond_Always);
        }
        else if (stateIt != categoryOpenStates.end())
        {
            ImGui::SetNextItemOpen(stateIt->second, ImGuiCond_Once);
        }
        const bool isCategoryOpen = ImGui::TreeNodeEx(categoryLabel.c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth);
        if (stateIt == categoryOpenStates.end() || stateIt->second != isCategoryOpen)
        {
            categoryOpenStates[categoryName] = isCategoryOpen;
            ImGui::MarkIniSettingsDirty();
        }
        if (!isCategoryOpen)
        {
            continue;
        }

        for (const Entry* entry : entries)
        {
            ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth;
            if (entry->key == selectedKey)
            {
                flags |= ImGuiTreeNodeFlags_Selected;
            }
            ImGui::TreeNodeEx(entry->key.c_str(), flags, "%s", entry->name.c_str());
            if (isRevealTarget && entry->key == selectedKey)
            {
                ImGui::SetScrollHereY(0.5f);
            }
            if (ImGui::IsItemClicked() || (ImGui::IsItemFocused() && ImGui::IsKeyPressed(ImGuiKey_Enter)))
            {
                Select(*entry);
            }
            if (!entry->groupPath.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            {
                ImGui::SetTooltip("%s.json", entry->groupPath[0].c_str());
            }

            if (HasUnsavedChanges(*entry))
            {
                const float markWidth = ImGui::CalcTextSize(EditorIcon::kDot).x;
                ImGui::SameLine(0.0f, 0.0f);
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (std::max)(ImGui::GetContentRegionAvail().x - markWidth - style.ItemSpacing.x, 0.0f));
                ImGui::TextColored(EditorGui::kUnsavedColor, "%s", EditorIcon::kDot);
                ImGui::SetItemTooltip("保存していない変更がある");
            }
        }
        ImGui::TreePop();
    }
    revealCategoryName.clear();

    if (currentEntries.empty())
    {
        ImGui::TextWrapped("このシーンには調整できる物がない");
    }

    ImGui::End();
}

void DrawSelectionOutline()
{
    const Entry* selected = FindEntry(currentEntries, selectedKey);
    if (!selected || !selected->owner)
    {
        return;
    }

    const Vector4 color = { EditorGui::kSelectionColor.x, EditorGui::kSelectionColor.y, EditorGui::kSelectionColor.z, 1.0f };
    for (const auto& collider : selected->owner->GetColliders())
    {
        const Vector3 center = collider->GetWorldPosition();
        if (collider->GetType() == CollisionShapeType::Sphere)
        {
            DebugDraw::DrawSphere(center, collider->GetRadius(), color);
        }
        else
        {
            const Vector3 halfSize = collider->GetHalfSize();
            DebugDraw::DrawAABB(center - halfSize, center + halfSize, color);
        }
    }
}

// 1行は「種類の名前=0か1」
void ReadCategorySetting(const char* line)
{
    const std::string_view text(line);
    const size_t separator = text.find('=');
    if (separator == std::string_view::npos || separator == 0)
    {
        return;
    }
    categoryOpenStates[std::string(text.substr(0, separator))] = text.substr(separator + 1) == "1";
}

void WriteCategorySettings(ImGuiTextBuffer* buffer)
{
    buffer->appendf("[%s][State]\n", kCategorySettingsTypeName);
    for (const auto& [categoryName, isOpen] : categoryOpenStates)
    {
        buffer->appendf("%s=%d\n", categoryName.c_str(), isOpen ? 1 : 0);
    }
    buffer->append("\n");
}

#endif

}

void Initialize()
{
#ifdef ENABLE_IMGUI
    // ImGuiが最初のフレームでimgui_layout.iniを読む前に登録する
    if (ImGui::FindSettingsHandler(kCategorySettingsTypeName))
    {
        return;
    }
    ImGuiSettingsHandler handler;
    handler.TypeName = kCategorySettingsTypeName;
    handler.TypeHash = ImHashStr(kCategorySettingsTypeName);
    handler.ReadOpenFn = [](ImGuiContext*, ImGuiSettingsHandler*, const char*) -> void* { return &categoryOpenStates; };
    handler.ReadLineFn = [](ImGuiContext*, ImGuiSettingsHandler*, void*, const char* line) { ReadCategorySetting(line); };
    handler.WriteAllFn = [](ImGuiContext*, ImGuiSettingsHandler*, ImGuiTextBuffer* buffer) { WriteCategorySettings(buffer); };
    ImGui::AddSettingsHandler(&handler);
#endif
}

void DefineCategory(const std::string& name)
{
    if (std::find(definedCategories.begin(), definedCategories.end(), name) != definedCategories.end())
    {
        return;
    }
    definedCategories.push_back(name);
}

bool Begin(const std::string& category, const std::string& name, const PropertyBinder* binder, const GameObject* owner)
{
#ifdef ENABLE_IMGUI
    const std::string key = category + "/" + name;
    if (Entry* entry = FindEntry(currentEntries, key))
    {
        if (binder && entry->groupPath.empty())
        {
            entry->groupPath = binder->GetGroupPath();
        }
        if (owner && !entry->owner)
        {
            entry->owner = owner;
        }
    }
    else
    {
        currentEntries.push_back({ category, name, key, binder ? binder->GetGroupPath() : std::vector<std::string>{}, owner });
    }

    // 中身を描くのは、選んでいる物を1つずつだけ
    if (key != selectedKey || isDrawingEntry || !inspectorOpenFlag || !*inspectorOpenFlag)
    {
        return false;
    }
    if (!ImGui::Begin(EditorWindowName::kInspector))
    {
        ImGui::End();
        return false;
    }

    // ほかの物と同じ項目名があってもぶつからないよう、物ごとにIDを分ける
    ImGui::PushID(key.c_str());
    isDrawingEntry = true;
    hasDrawnSelectedEntry = true;
    return true;
#else
    (void)category;
    (void)name;
    (void)binder;
    (void)owner;
    return false;
#endif
}

void End()
{
#ifdef ENABLE_IMGUI
    if (!isDrawingEntry)
    {
        return;
    }
    isDrawingEntry = false;
    ImGui::PopID();
    ImGui::End();
#endif
}

bool MatchesFilter(std::string_view name)
{
    return !isDrawingEntry || ContainsText(name, inspectorFilter);
}

bool IsFiltering()
{
    return isDrawingEntry && inspectorFilter[0] != '\0';
}

GameObject* GetPickedObject()
{
#ifdef ENABLE_IMGUI
    return pickedFrame == ImGui::GetFrameCount() ? pickedObject : nullptr;
#else
    return nullptr;
#endif
}

void UpdatePicking(CollisionManager* collisionManager, bool canPick)
{
#ifdef ENABLE_IMGUI
    if (!collisionManager || !canPick)
    {
        return;
    }
    if (!ImGuiManager::IsSceneHovered() || !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        return;
    }
    // ギズモをつかもうとしたクリックでは、選び直さない
    if (ImGuizmo::IsOver() || ImGuizmo::IsUsing())
    {
        return;
    }

    const Vector2 viewportMin = ImGuiManager::GetSceneViewportMin();
    const Vector2 viewportSize = ImGuiManager::GetSceneViewportSize();
    if (viewportSize.x <= 0.0f || viewportSize.y <= 0.0f)
    {
        return;
    }

    // マウスの位置を-1~1にし、ビュープロジェクション行列の逆で近い面と遠い面の点にする
    const ImVec2 mousePosition = ImGui::GetMousePos();
    const float ndcX = (mousePosition.x - viewportMin.x) / viewportSize.x * 2.0f - 1.0f;
    const float ndcY = 1.0f - (mousePosition.y - viewportMin.y) / viewportSize.y * 2.0f;
    const Matrix4x4 inverseViewProjection = Matrix4x4::Inverse(ImGuiManager::GetCameraViewMatrix() * ImGuiManager::GetCameraProjectionMatrix());
    const Vector3 nearPoint = inverseViewProjection.TransformPoint({ ndcX, ndcY, 0.0f });
    const Vector3 farPoint = inverseViewProjection.TransformPoint({ ndcX, ndcY, 1.0f });

    RaycastHit hit;
    if (!collisionManager->Raycast(nearPoint, (farPoint - nearPoint).Normalize(), kMaxPickDistance, &hit) || !hit.hitObject)
    {
        return;
    }

    pickedObject = hit.hitObject;
    pickedFrame = ImGui::GetFrameCount();

    // 当たった物か、それを持っている物のうち、アウトライナーに出ている物を選ぶ
    for (const GameObject* object = hit.hitObject; object; object = object->GetParent())
    {
        auto it = std::find_if(previousEntries.begin(), previousEntries.end(), [object](const Entry& entry) { return entry.owner == object; });
        if (it != previousEntries.end())
        {
            Select(*it);
            revealCategoryName = it->category;
            return;
        }
    }
#else
    (void)collisionManager;
    (void)canPick;
#endif
}

void BeginFrame(bool* isOutlinerOpen, bool* isInspectorOpen)
{
#ifdef ENABLE_IMGUI
    outlinerOpenFlag = isOutlinerOpen;
    inspectorOpenFlag = isInspectorOpen;
    previousEntries = std::move(currentEntries);
    currentEntries.clear();
    hasDrawnSelectedEntry = false;
    isDrawingEntry = false;

    if (!inspectorOpenFlag || !*inspectorOpenFlag)
    {
        return;
    }

    if (!ImGui::Begin(EditorWindowName::kInspector, inspectorOpenFlag, ImGuiWindowFlags_MenuBar))
    {
        ImGui::End();
        return;
    }

    const Entry* selected = FindEntry(previousEntries, selectedKey);

    // 名前と絞り込みの欄は、中身をスクロールしても見えるようにメニューバーに置く
    if (ImGui::BeginMenuBar())
    {
        if (selected)
        {
            ImGui::TextUnformatted(selected->name.c_str());
            if (HasUnsavedChanges(*selected))
            {
                ImGui::TextColored(EditorGui::kUnsavedColor, "*");
                ImGui::SetItemTooltip("保存していない変更がある");
            }
        }
        else
        {
            ImGui::TextUnformatted("選んでいない");
        }

        const float filterWidth = ImGui::GetFontSize() * 11.0f;
        const float filterOffset = ImGui::GetContentRegionAvail().x - filterWidth;
        if (filterOffset > 0.0f)
        {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + filterOffset);
        }
        EditorGui::SearchInput("##InspectorFilter", "項目を絞り込む", inspectorFilter, kFilterLength, filterWidth);
        ImGui::EndMenuBar();
    }

    if (selected && !selected->groupPath.empty())
    {
        const std::string& fileName = selected->groupPath[0];
        ImGui::Text("%s / %s.json", selected->category.c_str(), fileName.c_str());

        const bool hasUnsaved = HasUnsavedChanges(*selected);
        if (!hasUnsaved)
        {
            ImGui::BeginDisabled();
        }
        if (ImGui::Button("保存"))
        {
            ParameterStore::GetInstance().SaveFile({ fileName });
        }
        ImGui::SetItemTooltip("%s.json に書き込む", fileName.c_str());
        if (!hasUnsaved)
        {
            ImGui::EndDisabled();
        }
        ImGui::SameLine();
        PropertyBinder::DrawRevertToSavedButton(selected->groupPath, "保存した値に戻す");
        ImGui::Separator();
    }
    else if (selected)
    {
        ImGui::TextUnformatted(selected->category.c_str());
        ImGui::Separator();
    }

    ImGui::End();
#else
    (void)isOutlinerOpen;
    (void)isInspectorOpen;
#endif
}

void EndFrame()
{
#ifdef ENABLE_IMGUI
    // 選んだ物が中身を描かなかったときは、どうすればよいかを出す
    if (inspectorOpenFlag && *inspectorOpenFlag && !hasDrawnSelectedEntry)
    {
        if (ImGui::Begin(EditorWindowName::kInspector))
        {
            if (currentEntries.empty())
            {
                ImGui::TextWrapped("このシーンには調整できる物がない");
            }
            else if (selectedKey.empty())
            {
                ImGui::TextWrapped("アウトライナーで調整する物を選ぶ");
            }
            else
            {
                ImGui::TextWrapped("%s", std::format("「{}」はこのシーンに無い。アウトライナーで選び直す", selectedName).c_str());
            }
        }
        ImGui::End();
    }

    DrawOutliner();
    DrawSelectionOutline();
#endif
}

}
