#pragma once

namespace FS
{

class PropertyBinder;
class GameObject;
class CollisionManager;

/// エンジンが使うアウトライナーの種類の名前
namespace InspectorCategory
{
inline constexpr const char* kEnvironment = "環境";
inline constexpr const char* kTimeAndWeather = "時間と天気";
inline constexpr const char* kRendering = "描画";
inline constexpr const char* kCamera = "カメラ";
}

/// 調整できる物を左のアウトライナーに種類ごとに並べ、選んだ物の項目を右のインスペクターに出す
/// 項目は、DebugGuiの中でBeginがtrueを返したときだけ描いてEndを呼ぶ
namespace Inspector
{

/// 決めていない種類は、決めた種類の後ろに出てきた順で並ぶ
void DefineCategory(const std::string& name);

/// 同じnameで1フレームに何度呼んでも、1つの物として中身をつなげて出す
/// ownerを渡すと、ゲーム画面でその物かその子をクリックしたときに選ばれる
bool Begin(const std::string& category, const std::string& name, const PropertyBinder* binder = nullptr, const GameObject* owner = nullptr);
void End();

/// 絞り込んでいないときと、インスペクターの外で描いているときはいつもtrueを返す
bool MatchesFilter(std::string_view name);
bool IsFiltering();

/// ゲーム画面のクリックで選んだ物で、選んだフレームのほかはnullptrを返す
GameObject* GetPickedObject();

/// 撃つ操作と重ならないよう、canPickがfalseの間はクリックしても選ばない
void UpdatePicking(CollisionManager* collisionManager, bool canPick);

// DebugGuiManagerが呼ぶ
/// 種類の開き閉じをimgui_layout.iniから読むので、最初のフレームより前に呼ぶ
void Initialize();
void BeginFrame(bool* isOutlinerOpen, bool* isInspectorOpen);
void EndFrame();

}

}
