# 地形・草・天気をゲームから使う

地面の高さを調べる、草に火をつける、草や霧を押しのける、雷を落とす、時刻や天気を変える、といったことを、ゲームのコードから行う方法です。
地形や草木そのものを作る手順は、[LAST BLOOD の実装](#地形と草木を作る) を見本にしてください。

## 地面の高さを調べる

キャラクターを地面に立たせたり、物を地面に置いたりするときは、`Terrain` に高さを聞きます。

```cpp
// #include "Terrain.h" が必要。terrain_ は地形を作ったオブジェクトから受け取る
const float groundHeight = terrain_->GetHeight(position.x, position.z);   // 地形の外なら 0

float height = 0.0f;
if (terrain_->GetHeightAt(position.x, position.z, height))
{
    // 地形の中で、高さが分かったときだけ使う
}
```

視線や弾が地面のどこに当たるかは、`Raycast` で調べます。0.5 ずつ進めて、地面の下に入ったら二分探索で詰めます。

```cpp
Vector3 hitPoint;
// 始点, 向き, 最大距離, 当たった位置
if (terrain_->Raycast(origin, direction, 100.0f, hitPoint))
{
    // hitPoint が地面との交点
}
```

コライダーとの当たりは `CollisionManager::Raycast` で調べます ([当たり判定](collision.md#レイを飛ばす))。地面はコライダーを持たないので、両方を使い分けます。

## 草に火をつける

草の燃え広がりは GPU で計算しています。ゲームからは、火をつける場所を渡すだけです。

```cpp
// #include "RendererManager.h" が必要
RendererManager* renderer = engine_->GetRendererManager();

// 位置, 半径, 強さ (初期値 1)
renderer->SubmitGrassIgnition(hitPoint, 2.0f);
```

火がついた所から、隣の草へ燃え移っていきます。風下ほど燃え広がりやすく、雨で地面が濡れているほど燃え広がる距離が短くなります。草の生えていない所で火は止まります。

### 炎と燃え跡を調べる

その場所が燃えているか、燃え尽きた跡かは、次の関数で調べます。値は 0 ~ 1 です。

```cpp
const float fire = renderer->SampleGrassFire(position.x, position.z);    // 炎の強さ
const float burnt = renderer->SampleGrassBurnt(position.x, position.z);  // 燃え進み具合

if (fire > 0.3f)
{
    // 燃えている所に立っている。ダメージを与えるなど
}
```

LAST BLOOD では、炎の強さでプレイヤーや敵に火をつけ、燃え進み具合で「焼けた草むらには隠れられない」判定をしています (`Game/GameObject/Character/BurnStatus.cpp`・`PlayerConcealment.cpp`)。

### 燃え跡を消す

ステージをやり直すときなどは、燃え跡を全部消します。

```cpp
renderer->ResetGrassFire();
```

## 草や霧を押しのける

キャラクターが通った所の草を倒し、霧をかき分けるには、毎フレーム自分の位置と速さを渡します。押しのけた跡は、しばらく残ってから薄れていきます。

```cpp
InteractionEntity entity{};
entity.position = currentPosition;
entity.velocity = velocity;          // 1 秒あたりの移動量。進む向きに強く押しのける
entity.radius = 1.5f;                // 押しのける範囲
entity.maxVerticalDist = 2.0f;       // これより高い・低い所の草は押さない
entity.forceMultiplier = 1.0f;       // 押す強さ
renderer->SubmitInteractionEntity(entity);

// 跡を書き込む地図は、プレイヤーを中心に動かす
renderer->SetWorldInteractionCenter({ currentPosition.x, currentPosition.z });
```

`SetWorldInteractionCenter` は、カメラが追っているキャラクター (ふつうはプレイヤー) の分だけ呼びます。

## 雷を落とす

雷の形と光は `LightningSystem` が作ります。

```cpp
// #include "LightningSystem.h" が必要
// コンストラクタで
lightningSystem_ = std::make_unique<LightningSystem>(engine_);
// Initialize で
lightningSystem_->Initialize();
// Update で、毎フレーム
lightningSystem_->Update();

// 落としたいときに。空の上の点から地面の点へ
lightningSystem_->SpawnStrike(skyPosition, groundPosition);
```

雷の見た目 (枝分かれ、太さ、光る時間) は、自分の `Inspector::Begin` と `Inspector::End` のあいだで `lightningSystem_->DebugGui()` を呼ぶと、インスペクターで調整・保存できます。
落ちた所の草に火をつけるときは、続けて `SubmitGrassIgnition(groundPosition, 半径)` を呼びます。

## 時刻と天気をコードから変える

[エフェクトとライト](effects.md#時間帯と天気) の `Environment` を置いたシーンでは、時刻と天気をコードから変えられます。

```cpp
// #include "EnvironmentManager.h" が必要
EnvironmentManager& environment = EnvironmentManager::GetInstance();

environment.SetTimeFlowEnabled(false);   // 時刻を自動で進めない
environment.SetTimeOfDay(17.0f);         // 0 ~ 24 時

environment.RequestWeatherChange(WeatherState::Thunderstorm);   // なめらかに雷雨へ
environment.SetWeatherImmediately(WeatherState::Sunny);         // 切り替えを飛ばして、すぐ晴れにする
```

| 関数 | 内容 |
| :--- | :--- |
| `GetTimeOfDay()` | 今の時刻 (0 ~ 24) |
| `GetCurrentWeather()` / `GetTargetWeather()` | 今の天気と、切り替え中に向かっている天気 |
| `GetWetness()` | 地面の濡れ具合 (0 ~ 1)。天気が変わると、時間をかけて近づく |
| `GetWindDirection()` / `GetWindSpeed()` | 今の天気の風の向きと速さ。草木の揺れや、火が燃え広がる向きに関わる |

天気は `Sunny` (晴れ)・`Rain` (雨)・`Thunderstorm` (雷雨) の 3 つです。天気ごとの空の色・霧・地面の質感は、アウトライナーの「時間と天気」→「天気」で調整します。

## 地形と草木を作る

地形・草・木・植物は、次のクラスで作ります。エンジンには「置くだけで出る」GameObject は入っていないので、ゲーム側で GameObject を作り、その中で持ちます。

| クラス | 役割 | LAST BLOOD での見本 |
| :--- | :--- | :--- |
| `Terrain` | ハイトマップから地形を作る。遠景の地形にもできる | `Game/GameObject/Field/Ground.cpp` |
| `GrassSystem` | 密度マップに合わせて、GPU で草を生やす | `Game/GameObject/Field/GrassField.cpp` |
| `TreeSystem` | 置いた木をまとめて描く。葉は風で揺れる | `Game/GameObject/Field/TreeField.cpp` |
| `FoliageSystem` | 花などの植物を種類ごとに生やす | `Game/GameObject/Field/FoliageField.cpp` |

これらの設定はステージごとに保存できます。保存先のグループ名をステージのフォルダ (`Stages/Stage1/Ground` など) に分けると、ステージを切り替えたときにその設定で読み直されます ([パラメータの調整と保存](parameters.md))。

## つまずきやすい点

- **炎の強さと燃え進み具合は、1 フレーム遅れる。** GPU の計算結果を読み戻しているため。火をつけた次のフレームから値が増える
- **押しのけるキャラクターは、1 フレームに 64 まで。** それより多く渡した分は無視される。カメラに近いものだけ渡す
- **地面の高さが 0 になる。** 地形の外を聞いている。`GetHeightAt` で、地形の中かどうかを確かめる
- **雷が光らない。** `LightningSystem::Update()` を毎フレーム呼んでいない
