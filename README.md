# FromSoheWare Engine

C++20 と DirectX 12 で作っているゲームエンジンと、このエンジンを使った三人称視点のシューティング『LAST BLOOD: A War Alone』のリポジトリです。エンジンは 2025 年 4 月から作っていて、エンジン、エディター、ゲームのすべてを 1 人で作っています。

![FromSoheWare で描いた森と霧](project/Engine/Docs/textures/scene_01.png)

## LAST BLOOD

救助のヘリが来る 20 時まで生き残るゲームです。時刻は昼から夜へ進み、19 時からは雷雨になります。焼夷弾で草を撃つと燃え広がり、燃えている草に誘い込んだ敵も燃やせます。草むらで這ったり濃い霧に入ったりすると、敵に見つかりにくくなります。

霧、草の延焼、時間と天気は、見た目のためだけでなく、隠れられるか、燃えているかといったゲームの判定にもそのまま使っています。

## 技術

### ボリュメトリックフォグ

視錐台を 160×90×64 の箱に分け、箱ごとに 1 回だけ霧の濃さと光を計算します。[`VolumetricFogPass`](project/Engine/Source/Graphics/PostProcess/VolumetricFogPass.cpp) が 6 つの[コンピュートシェーダー](project/Engine/Shaders/Volumetric)を順に動かし、箱に霧と光を入れる、隣の箱とならす、前のフレームと混ぜる、手前から奥へ積み上げる、画面の半分の解像度で読む、深度を見てぼかす、の順に進めます。最初に作ったピクセルごとのレイマーチングは 1920×1080 で 12.5ms かかっていましたが、この形に作り直して 0.82ms にしました。

箱の中で調べる位置は毎フレームずらし、前のフレームの結果を奥行きも含めて再投影して混ぜることで、ちらつきを抑えています。太陽の光はカスケードシャドウで遮り、太陽の方向へ 1、2、4、8m と 4 回だけ霧を調べて、霧どうしの影も付けます。箱型と球型の霧を最大 32 個置けます。地面に近い霧は地形に沿い、プレイヤーや敵が通った所では押しのけられます。

### GPU で生成して描く草

最大 200 万本の草を、CPU を通さずに [`GrassGeneration.CS`](project/Engine/Shaders/Environment/GrassGeneration.CS.hlsl) で生成し、[`GrassCulling.CS`](project/Engine/Shaders/Environment/GrassCulling.CS.hlsl) でカリングして描きます。格子のマスの中でずらして置くので、作り直しても同じ場所に同じ草が生えます。カリングでは 1 本ずつ視錐台と距離で調べ、遠くは本数を減らす代わりに 1 本の幅を広げます。見えた本数は Wave ごとにまとめてから書き込む場所を取るので、アトミック演算は Wave につき 1 回です。描画は [`GrassRenderer`](project/Engine/Source/Graphics/Renderer/GrassRenderer.cpp) が ExecuteIndirect で行い、風とプレイヤーの通った跡で草を曲げます。

### 草の延焼

草原を覆う 1024×1024 の燃え具合の地図を、毎フレーム [`GrassFire.CS`](project/Engine/Shaders/Environment/GrassFire.CS.hlsl) で進めます。各マスは隣の炎から熱を受けて燃え移り、風下ほど燃え広がりやすく、雨で濡れているほど燃え広がる距離が短くなります。地図は [`GrassFirePass`](project/Engine/Source/Graphics/Environment/GrassFirePass.cpp) が 256×256 に縮めて CPU に読み戻し、燃えている所でのダメージや、焼けた草むらに隠れられない判定に使います。

### 時間帯と天気

[`EnvironmentManager`](project/Engine/Source/Graphics/Environment/EnvironmentManager.cpp) が、夜、日の出、昼、日の入りの 4 つの設定を時刻で補間し、晴れ、雨、雷雨の設定を決めた速さで移り変わらせます。時刻と天気から決めた値は 1 つの定数バッファにまとめ、空、草、木、葉、霧のシェーダーが同じものを読みます。風が強くなると草も木も霧も同じ向きへ揺れ、空と地面の明るさがずれることもありません。夜空の星は、[空のシェーダー](project/Engine/Shaders/Environment/Skydome.PS.hlsl)で、空を立方体の 6 面のマス目に分けて手続き的に作っています。

### エディター

ゲームを動かしたまま値を変えて保存できるエディターです。画面の並びは Unity や Unreal Engine に合わせています。ゲームのコードで変数を [`PropertyBinder`](project/Engine/Source/Parameter/PropertyBinder.cpp) に 1 行登録すると、[インスペクター](project/Engine/Source/Editor/Inspector.cpp)の項目、JSON への保存、元に戻す操作が使えるようになります。描画の処理ごとの GPU 時間も [`GpuProfiler`](project/Engine/Source/Graphics/Device/GpuProfiler.cpp) で測ってエディターに出し、PIX の Timing Capture で測った値と合うことを確かめています。

### そのほかの機能

PBR、カスケードシャドウ、SSAO、ブルーム、被写界深度、木と花、遠景の地形、雨と雷、パーティクル、SDF フォントの文字、スキニングアニメーション、当たり判定とレイキャスト、3D サウンドがあります。描画の順番は [描画パイプライン](project/Engine/Docs/concepts/rendering.md) に、参考にした講演や論文は [参考文献](project/Engine/Docs/reference/references.md) に書いています。

## 使い始める

| 必要なもの | 条件 |
| :--- | :--- |
| OS | Windows 10 か 11 (64 bit) |
| 開発ツール | Visual Studio 2026。「C++ によるデスクトップ開発」を入れ、プラットフォームツールセットは v145 |
| GPU | DirectX 12 と Shader Model 6.0 に対応したもの |

1. このリポジトリをクローンし、`project/FromSoheWare.slnx` を Visual Studio で開く
2. ソリューションを右クリックして「NuGet パッケージの復元」を選ぶ
3. ビルド構成を Development、プラットフォームを x64 にして、F5 で起動する

初回はシェーダーのコンパイルとテクスチャの変換をするので、起動に時間がかかります。起動したら、「ヘルプ」→「ショートカット」で操作の一覧を見られます。

動いたら、次の順に進めてください。

1. [チュートリアル](project/Engine/Docs/tutorial/index.md) で、ボールを転がしてジェムを集める小さなゲームを作る。シーン、GameObject、値の調整と保存、当たり判定、UI、音とエフェクトを順に使う
2. [新しいゲームを始める](project/Engine/Docs/start/new-project.md) の手順で、テンプレートから自分のゲームを作る
3. 作りたいものに合わせて、[機能別ガイド](project/Engine/Docs/guides/index.md) から必要なページを読む

## ビルド構成

| 構成 | 使う場面 | できること |
| :--- | :--- | :--- |
| Development | 普段のゲーム作り | 最適化されていて速い。エディターを使える |
| Debug | エンジンの不具合を調べるとき | 遅いが、DirectX 12 のデバッグレイヤーが描画の使い方の間違いを報告する。シェーダーのデバッガーで 1 行ずつ追える |
| Release | 完成版の確認と配布 | ビルドすると、ほかの PC で動く形のフォルダを出力先の `Package` に作る |

Release はシェーダーをその場でコンパイルせず、Development で作った `Cache/Shaders/` を使います。シェーダーを変えたら、Release の前に Development で一度起動してください。エンジンの初期設定では Release にエディターは入りませんが、LAST BLOOD は Release でも F1 でエディターを出せるようにしています。

## エンジンの考え方

ゲームのコードで書くのは、`Game` とシーンと GameObject です。`Game` (`Game/Game.cpp`) でウィンドウの設定とシーンの登録をし、シーン (`Game/Scene/`) でそのシーンに置く物を作ります。キャラクター、敵、アイテム、UI は、どれも GameObject (`Game/GameObject/`) です。モデル、音、ライトなどのエンジンの機能は、GameObject に渡した `Engine*` から使います。

GameObject は次のような形になります。`Initialize` はシーンに入るたびに 1 回、ほかの 3 つは毎フレーム、エンジンが呼びます。

```cpp
class Ball : public FS::GameObject
{
public:
    explicit Ball(FS::Engine* engine);

    void Initialize() override;
    void Update() override;     // 動きを書く
    void Draw() override;       // 描く物を登録する
    void DebugGui() override;   // エディターに調整項目を出す

private:
    FS::Engine* engine_ = nullptr;
    std::unique_ptr<FS::Model> model_;
    std::unique_ptr<FS::PropertyBinder> binder_;
    float moveSpeed_ = 6.0f;
};
```

調整したい数値は、コードに書き込まずに `PropertyBinder` に登録します。登録した値はエディターで変えられ、保存すると JSON に残ります。

```cpp
// Initialize で登録する。保存した値があればそれを読み、なければ 6.0 から始める
binder_->Bind("MoveSpeed", &moveSpeed_, 6.0f, 0.1f, 0.0f, 50.0f);

// DebugGui でインスペクターに出す
if (Inspector::Begin("ゲーム", "ボール", binder_.get(), this))
{
    binder_->Draw("MoveSpeed", "動く速さ");
    Inspector::End();
}
```

ほかの機能は、必要になったときにガイドを読んでください。1 フレームの中で何がどの順に呼ばれるかは、[全体の構成と 1 フレームの流れ](project/Engine/Docs/concepts/architecture.md) に書いています。

## エディターの使い方

Debug と Development で起動すると、エディターの画面になります。

| 場所 | できること |
| :--- | :--- |
| アウトライナー (左) | 調整できる物が種類ごとに並ぶ。クリックした物の項目が右に出る |
| インスペクター (右) | 選んだ物の調整項目。上の欄に入れた文字に合う項目だけを並べられる |
| ゲーム画面 (中央) | 上のツールバーで、ギズモ、表示する物、デバッグカメラを切り替える |
| 下のタブ | ログ、GPU 時間、描画の統計、バッファビューアー、パーティクルエディター、保存データ |

| 操作 | 内容 |
| :--- | :--- |
| F1 | エディターを消し、ゲームの画面だけにする。もう一度押すと戻る |
| Ctrl+S | 保存していない変更をすべて保存する |
| Ctrl+Z / Ctrl+Y | インスペクターで変えた値を戻す、やり直す |
| 項目を右クリック | 保存した値か初期値に戻す |
| Y | デバッグカメラを使う、やめる。中ボタンのドラッグで回り、Shift を押しながらで平行移動、ホイールで寄る |
| 1 / 2 / 3 | ギズモを移動、回転、拡大にする |
| ゲーム画面で左クリック | 一時停止中かデバッグカメラのとき、物を選ぶ |

Ctrl のショートカットは、ゲームの操作とぶつからないよう、ゲーム画面以外を触っているときだけ使えます。

変えた値はすぐゲームに反映されますが、ファイルには保存するまで書かれません。保存していない項目は名前が黄色になります。保存した値はコードの初期値より優先されるので、コードの初期値を変えても動きが変わらないときは、保存した値が残っていないかを見てください。詳しくは [エディター画面](project/Engine/Docs/guides/editor.md) と [パラメータの調整と保存](project/Engine/Docs/guides/parameters.md) に書いています。

## チームで守ること

- `Engine/` の中は直さない。直した所は、エンジンを更新したときにぶつかる。不具合や欲しい機能は、エンジンの担当者に伝える
- エンジンの更新は `.\Engine\UpdateEngine.ps1 <版>` で行い、先に `Engine/CHANGELOG.md` を読む。ゲーム側で直す必要がある変更は「対応が必要」に書いてある。締め切りの前は更新しない
- 保存した JSON (`Assets/Data/ParameterStore/`) を手で直すときは、ゲームを閉じてから直す。開いたまま保存すると上書きされる
- 保存のキー名 (`Bind` の 1 つ目) は後から変えない。変えると保存した値が読まれなくなる。画面に出す名前 (`Draw` の 2 つ目) は変えてよい
- 名前とコメントは、[名前の付け方](project/Engine/Docs/concepts/naming.md)、[コメントの書き方](project/Engine/Docs/concepts/comments.md)、[コードを書くときに必要なこと](project/Engine/Docs/concepts/conventions.md) に合わせる

## ドキュメント

ドキュメントは `project/Engine/Docs` にあり、GitHub Pages にも公開しています。目次は [project/Engine/Docs/index.md](project/Engine/Docs/index.md) です。

| やりたいこと | 読むところ |
| :--- | :--- |
| シーンを作って切り替える | [シーン](project/Engine/Docs/guides/scene.md) |
| キャラクターやアイテムを作る、ほかの物を探す、消す | [GameObject](project/Engine/Docs/guides/gameobject.md) |
| キーボード、マウス、パッドで操作する | [入力](project/Engine/Docs/guides/input.md) |
| 数値や色をエディターで調整して保存する | [パラメータの調整と保存](project/Engine/Docs/guides/parameters.md) |
| 自分の物をアウトライナーとインスペクターに出す | [エディター画面](project/Engine/Docs/guides/editor.md) |
| モデルを出す、色を変える、アニメーションさせる | [3D モデルとアニメーション](project/Engine/Docs/guides/model.md) |
| HP ゲージやスコアなど、画像や文字を出す | [UI](project/Engine/Docs/guides/ui.md) |
| キャラクターを追うカメラを作る、画面を揺らす | [カメラ](project/Engine/Docs/guides/camera.md) |
| パーティクル、ライト、ポストエフェクト、時間帯と天気を使う | [エフェクトとライト](project/Engine/Docs/guides/effects.md) |
| 地面の高さを調べる、草に火をつける、雷を落とす | [地形・草・天気をゲームから使う](project/Engine/Docs/guides/environment.md) |
| 効果音や BGM を鳴らす | [音](project/Engine/Docs/guides/audio.md) |
| 触れたら何か起こす、弾が当たったか調べる | [当たり判定](project/Engine/Docs/guides/collision.md) |
| モデル、画像、音、フォントを足す | [アセットの追加](project/Engine/Docs/guides/assets.md) |
| うまく動かない、重い原因を調べる | [デバッグ](project/Engine/Docs/guides/debugging.md) |
| 提出や配布のためにまとめる | [完成版を作る](project/Engine/Docs/guides/packaging.md) |
| 関数の名前や引数を調べる | [早見表](project/Engine/Docs/reference/cheatsheet.md)、[API リファレンス](project/Engine/Docs/reference/api.md) |

## LAST BLOOD のコード

LAST BLOOD はこのエンジンで作った 1 つの例です。同じようなものを作るときの参考にはなりますが、書き方は自分のゲームに合わせて決めてかまいません。

| 中身 | コード |
| :--- | :--- |
| プレイヤーの状態 (通常、走る、回避、這う、構える) の切り替え | [`Player.cpp`](project/Game/GameObject/Character/Player/Player.cpp) と `PlayerState*.cpp` |
| 種類の違う敵の共通の土台 | [`Enemy.h`](project/Game/GameObject/Character/Enemy/Enemy.h)、[`IEnemyBehavior.h`](project/Game/GameObject/Character/Enemy/IEnemyBehavior.h) |
| 敵の出現と管理 | [`EnemyManager.cpp`](project/Game/GameObject/Character/Enemy/EnemyManager.cpp) |
| 三人称のカメラ | [`FollowCamera.cpp`](project/Game/Camera/FollowCamera.cpp) |
| キーボードとパッドへの操作の割り当て | [`GameInput.cpp`](project/Game/Global/GameInput.cpp) |
| 当たり判定のレイヤー | [`CollisionConfig.h`](project/Game/Global/CollisionConfig.h) |
| 草に火をつけ、燃えている所でダメージを与える | [`GrassFireEffects.cpp`](project/Game/GameObject/Field/GrassFireEffects.cpp)、[`PlayerBurn.cpp`](project/Game/GameObject/Character/Player/PlayerBurn.cpp) |
| 画面の UI、ポーズメニュー、結果画面 | [`GameUI.cpp`](project/Game/GameObject/UI/GameUI.cpp)、[`PauseMenu.cpp`](project/Game/GameObject/UI/PauseMenu.cpp)、[`ResultScreen.cpp`](project/Game/GameObject/UI/ResultScreen.cpp) |
| ステージごとの設定 | [`StageCatalog.h`](project/Game/Global/StageCatalog.h)、[`PlayScene.cpp`](project/Game/Scene/PlayScene.cpp) |

| 操作 | キーボードとマウス | ゲームパッド |
| :--- | :--- | :--- |
| 移動 | W A S D | 左スティック |
| 視点 | マウス、矢印キー | 右スティック |
| 撃つ | 左クリック、J | RT |
| 構える | 右クリック、K | LT |
| ジャンプ | Space | A |
| 走る | 左 Shift | 左スティックの押し込み |
| 回避 | 左 Ctrl | B |
| 這う | C | X |
| 弾を切り替える | Q | Y |
| ポーズ | Esc | メニュー |

## フォルダの構成

| フォルダ | 中身 |
| :--- | :--- |
| `project/Engine/` | エンジン。別のリポジトリを git subtree で取り込んでいるので、直さない |
| `project/Engine/Source/` | エンジンのソース |
| `project/Engine/Shaders/` | シェーダー |
| `project/Engine/Assets/` | エンジンが使うテクスチャ、モデル、フォント、描画の設定 |
| `project/Engine/Docs/` | ドキュメント |
| `project/Engine/Template/` | 新しいゲームのテンプレート |
| `project/Game/` | LAST BLOOD のコード。シーン、キャラクター、フィールド、UI に分けている |
| `project/Assets/` | ゲームのモデル、テクスチャ、音、保存した調整値 |

ゲームを作るときに触るのは、基本的に `Game/` と `Assets/` だけです。`Cache/`、`logs/`、`Dumps/` は実行すると作られ、git では管理していません。`Cache/` は消しても次の起動で作り直されます。

## 困ったとき

| 症状 | 直し方 |
| :--- | :--- |
| モデル、テクスチャ、音が出ない | 画面に出る「開発用のエラー」に、見つからない名前と直し方が出ている |
| モデルが真っ黒に見える | 平行光源がない。時刻で動く太陽を使うなら `Environment` を置く。光の向きを自分で決めるなら、「描画」→「ライトと影」で平行光源を使う ([エフェクトとライト](project/Engine/Docs/guides/effects.md#平行光源)) |
| 文字の漢字が出ない | 英数字、ひらがな、カタカナ、記号はいつでも出るが、漢字は `Assets/Data/Fonts/Charset.txt` に書いたものしか出ない。使う漢字をそのファイルに書き足す。フォントの足し方と仕組みは [UI のフォントを足す](project/Engine/Docs/guides/ui.md#フォントを足す) にある |
| Release でシェーダーが古い | Development で一度起動して `Cache/Shaders/` を作り直す |
| `UpdateEngine.ps1` で「スクリプトの実行が無効」と出る | PowerShell で一度だけ `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned` を実行する |

ほかのことは [デバッグ](project/Engine/Docs/guides/debugging.md) を読むか、エンジンの担当者に聞いてください。

## ライブラリと素材

| 種類 | 使っているもの |
| :--- | :--- |
| ライブラリ | Dear ImGui、ImGuizmo、DirectXTex、assimp、nlohmann/json、FastNoiseLite、D3DX12、WinPixEventRuntime、DirectX Shader Compiler |
| フォント | Noto Sans JP、Zen Maru Gothic、Cinzel、Material Icons |
| 3D モデルとアニメーション | [Sketchfab](https://sketchfab.com/)、[Mixamo](https://www.mixamo.com/) |
| テクスチャと環境マップ | [Poly Haven](https://polyhaven.com/) |

ライセンスは [THIRD_PARTY_NOTICES.txt](project/THIRD_PARTY_NOTICES.txt) にまとめています。
