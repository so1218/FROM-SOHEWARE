#pragma once

namespace FS
{

class PropertyBinder;
class GameObject;
class CollisionManager;

/// エンジンが使うアウトライナーの種類の名前
/// ゲームも同じ種類に入れたい物は、この名前を使う
namespace InspectorCategory
{
inline constexpr const char* kEnvironment = "環境";
inline constexpr const char* kTimeAndWeather = "時間と天気";
inline constexpr const char* kRendering = "描画";
inline constexpr const char* kCamera = "カメラ";
}

/// エディターの左のアウトライナーと右のインスペクター
/// 調整できる物は、DebugGuiの中でBeginとEndのあいだに項目を描く
/// アウトライナーにはBeginした物の名前が種類ごとに並び、選んだ物だけがインスペクターに中身を出す
namespace Inspector
{

/// アウトライナーに並べる種類を、並べたい順に決める
/// 決めていない種類は、決めた種類の後ろに出てきた順で並ぶ
void DefineCategory(const std::string& name);

/// categoryの中のnameの物を、このフレームのアウトライナーに並べる
/// 選ばれていて中身を描くときだけtrueを返し、そのときは項目を描いてからEndを呼ぶ
/// 同じ物のBeginを1フレームに何度呼んでも、中身はつなげて出す
/// binderを渡すと、保存していない変更の印と、保存と元に戻すボタンを出す
/// ownerを渡すと、ゲーム画面でその物かその子をクリックしたときに選ばれる
bool Begin(const std::string& category, const std::string& name, const PropertyBinder* binder = nullptr, const GameObject* owner = nullptr);
void End();

/// インスペクターの絞り込みの文字に合うか
/// 絞り込んでいないときと、インスペクターの外で描いているときはいつもtrue
bool MatchesFilter(std::string_view name);
/// インスペクターの中身を絞り込んで描いている最中か
bool IsFiltering();

/// ゲーム画面のクリックで選んだ物で、選んだフレームだけ返す
/// 敵や配置物をまとめて持つ物は、これを見て中のどれが選ばれたかを知る
GameObject* GetPickedObject();

/// ゲーム画面をクリックして、当たり判定のある物を選ぶ
/// 撃つなどの操作と重ならないよう、canPickがtrueのとき(一時停止中かデバッグカメラのとき)だけ選ぶ
void UpdatePicking(CollisionManager* collisionManager, bool canPick);

// エディターの枠組み(DebugGuiManager)が呼ぶ
/// アウトライナーの種類の開き閉じをimgui_layout.iniに覚えるため、最初のフレームより前に1度呼ぶ
void Initialize();
/// フレームの初めに、インスペクターの見出しを描く
void BeginFrame(bool* isOutlinerOpen, bool* isInspectorOpen);
/// フレームの終わりに、アウトライナーと、選んだ物の当たり判定の枠を描く
void EndFrame();

}

}
