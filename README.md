# FromSoheWare Engine

C++20 と DirectX 12 で一から作ったゲームエンジンと、このエンジンで作っている三人称視点のシューティング『LAST BLOOD: A War Alone』のリポジトリです。霧・光・草木・天気が一緒に動く自然の景色を、60 FPS で描くことを目標にしています。

![FromSoheWare で描いた森と霧](project/Engine/Docs/textures/scene_01.png)

作品と技術を見る方は「作品について」と「技術の特徴」を、エンジンを使ってゲームを作る方は「使い始める」から読んでください。

## 作品について

エンジン、ゲーム、エディターを 1 人で作っています。開発は 2025 年 10 月から続けていて、コードはエンジンが約 4.5 万行、ゲームが約 2 万行です (C++ と HLSL。外部ライブラリを除く)。

LAST BLOOD は、救助のヘリが来る 20 時まで生き残るゲームです。時刻は昼から夜へ進み、19 時からは雷雨になります。焼夷弾で草を撃つと燃え広がり、燃えている草に誘い込んだ敵も燃やせます。草むらで這ったり濃い霧に入ったりすると、敵に見つかりにくくなります。描画の技術を見た目だけで終わらせず、遊びの仕組みにつなげることを大事にしています。

## 技術の特徴

### ボリュメトリックフォグ

視錐台を 160×90×64 の箱 (フロクセル) に分け、箱ごとに 1 回だけ霧の濃さと光を計算します。処理は 6 つのコンピュートシェーダーに分けていて、箱に霧と光を入れ、隣の箱とならし、前のフレームと混ぜ、手前から奥へ積み上げ、画面の半分の解像度で読み、深度を見てぼかす、の順に進みます。最初に作ったピクセルごとのレイマーチングは 1920×1080 で 12.5ms かかっていましたが、この形に作り直して 0.82ms にしました。

箱の中で調べる位置は毎フレームずらし、前のフレームの結果を奥行きも含めて 3D で再投影して混ぜるので、少ない計算でもちらつきません。太陽の光はカスケードシャドウで遮り、太陽の方向へ 1・2・4・8m と 4 回だけ霧を調べて、霧どうしの影も付けます。箱型と球型の霧を最大 32 個置け、地面に近い霧は地形に沿い、プレイヤーや敵が通った所では霧が押しのけられます。

コードは [`VolumetricFogPass.cpp`](project/Engine/Source/Graphics/PostProcess/VolumetricFogPass.cpp) と [`Shaders/Volumetric/`](project/Engine/Shaders/Volumetric) にあります。

### GPU で生成して描く草

最大 200 万本の草を、CPU を通さずに GPU で生成し、カリングして描きます。格子のマスの中でずらして置くので、作り直しても同じ場所に同じ草が生えます。カリングでは 1 本ずつ視錐台と距離で調べ、遠くは本数を減らすかわりに 1 本の幅を広げて密度を保ちます。見えた本数は Wave ごとにまとめてから書き込む場所を取るので、アトミック演算は Wave につき 1 回で済みます。描画は ExecuteIndirect で、風とプレイヤーの通った跡で草を曲げます。

コードは [`GrassRenderer.cpp`](project/Engine/Source/Graphics/Renderer/GrassRenderer.cpp)、[`GrassGeneration.CS.hlsl`](project/Engine/Shaders/Environment/GrassGeneration.CS.hlsl)、[`GrassCulling.CS.hlsl`](project/Engine/Shaders/Environment/GrassCulling.CS.hlsl) にあります。

### 草の延焼

草原を覆う 1024×1024 の燃え具合の地図を、毎フレーム GPU で進めます。各マスは隣の炎から熱を受けて燃え移り、風下ほど燃え広がりやすく、雨で濡れているほど燃え広がる距離が短くなります。地図は 256×256 に縮めて CPU に読み戻し、燃えている所でのダメージや、焼けた草むらに隠れられない判定に使います。

コードは [`GrassFirePass.cpp`](project/Engine/Source/Graphics/Environment/GrassFirePass.cpp) と [`GrassFire.CS.hlsl`](project/Engine/Shaders/Environment/GrassFire.CS.hlsl) にあります。

### 時間帯と天気

夜・日の出・昼・日の入りの 4 つの設定を時刻で補間し、晴れ・雨・雷雨の設定を決めた速さで移り変わらせます。時刻と天気から決めた値は 1 つの定数バッファにまとめ、空・草・木・葉・霧のシェーダーがすべて同じものを読みます。そのため、風が強くなると草も木も霧も同じ向きへ同時に揺れ、空だけ夕焼けで地面は昼のまま、というずれも起きません。夜空の星は、空を立方体の 6 面のマス目に分けて手続き的に作っています。

コードは [`EnvironmentManager.cpp`](project/Engine/Source/Graphics/Environment/EnvironmentManager.cpp) と [`Skydome.PS.hlsl`](project/Engine/Shaders/Environment/Skydome.PS.hlsl) にあります。

### エディター

ゲームを動かしたまま値を変えて保存できるエディターを作っています。並びは Unity や Unreal Engine に合わせました。ゲームのコードでは、変数を 1 行登録するだけで、エディターの項目、JSON への保存、元に戻す操作がそろいます。描画の処理ごとの GPU 時間もエディターで測れ、値は PIX の Timing Capture と突き合わせて確かめています。

コードは [`PropertyBinder.cpp`](project/Engine/Source/Parameter/PropertyBinder.cpp)、[`Inspector.cpp`](project/Engine/Source/Editor/Inspector.cpp)、[`GpuProfiler.cpp`](project/Engine/Source/Graphics/Device/GpuProfiler.cpp) にあります。

### そのほか

PBR、3 枚のカスケードシャドウ、SSAO、ブルーム、被写界深度、木 (最大 8,000 本) と花、遠景の地形、雨と雷、モジュール式のパーティクル、SDF フォントの文字、スキニングアニメーション、当たり判定とレイキャスト、XAudio2 による 3D サウンドを作っています。描画の手順は [描画パイプライン](project/Engine/Docs/concepts/rendering.md) に、参考にした講演や論文は [参考文献](project/Engine/Docs/reference/references.md) にまとめています。

## 使い始める

Windows 10 か 11 と、Visual Studio 2026 (「C++ によるデスクトップ開発」を入れたもの。プラットフォームツールセット v145) が必要です。GPU は DirectX 12 と Shader Model 6.0 に対応したものを使ってください。

1. このリポジトリをクローンし、`project/FromSoheWare.slnx` を Visual Studio で開く
2. ソリューションを右クリックして「NuGet パッケージの復元」を選ぶ
3. `FromSoheWare` を右クリックして「スタートアップ プロジェクトに設定」を選ぶ
4. ビルド構成を Development、プラットフォームを x64 にして F5 で起動する

初回はシェーダーのコンパイルとテクスチャの変換をするので、起動に少し時間がかかります。起動したら「ヘルプ」→「ショートカット」で操作の一覧を見られます。

動いたら、次の順に進めてください。

1. [チュートリアル](project/Engine/Docs/tutorial/index.md) で、ボールを転がしてジェムを集める小さなゲームを作る。2〜3 時間で、シーン、GameObject、値の調整と保存、当たり判定、UI、音とエフェクトを一通り使える
2. [新しいゲームを始める](project/Engine/Docs/start/new-project.md) の手順で、テンプレートから自分のゲームを作る
3. あとは作りたいものに合わせて、[機能別ガイド](project/Engine/Docs/guides/index.md) の必要なページだけを読む

## エンジンの考え方

ゲームのコードで書くのは、`Game` とシーンと GameObject の 3 つです。`Game` (`Game/Game.cpp`) でウィンドウの設定とシーンの登録をし、シーン (`Game/Scene/`) でそのシーンに置く物を作ります。キャラクター、敵、アイテム、UI は、どれも GameObject (`Game/GameObject/`) です。モデル、音、ライトなどのエンジンの機能は、GameObject に渡した `Engine*` から使います。

GameObject は、だいたい次の形になります。`Initialize` はシーンに入るたびに 1 回、ほかの 3 つは毎フレーム、エンジンが呼びます。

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

ゲームで調整したい数値は、コードに書き込まずに `PropertyBinder` に登録します。登録した値はエディターで変えられるようになり、保存すると JSON に残ります。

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

この 3 つが分かれば、ほかの機能は必要になったときにガイドを読めば足ります。1 フレームの中で何がどの順に呼ばれるかは [全体の構成と 1 フレームの流れ](project/Engine/Docs/concepts/architecture.md) にあります。

## エディターの使い方

Debug と Development で起動すると、エディターの画面になります。左のアウトライナーに調整できる物が種類ごとに並び、クリックすると右のインスペクターにその物の項目が出ます。中央のゲーム画面では、上のツールバーでギズモ・表示する物・デバッグカメラを切り替えます。下のタブには、ログ、GPU 時間、描画の統計、バッファビューアー、パーティクルエディター、保存データがあります。

よく使う操作は次のとおりです。Ctrl のショートカットは、ゲームの操作とぶつからないよう、ゲーム画面以外を触っているときだけ使えます。

- F1 でエディターを消し、実際のゲームの画面だけにする。もう一度押すと戻る
- Ctrl+S で、保存していない変更をすべて保存する
- Ctrl+Z と Ctrl+Y で、インスペクターで変えた値を戻す・やり直す
- 項目を右クリックすると、保存した値か初期値に戻せる
- Y でデバッグカメラを使う・やめる。中ボタンのドラッグで回り、Shift を押しながらで平行移動、ホイールで寄る
- 1、2、3 でギズモを移動・回転・拡大にする
- 一時停止中かデバッグカメラのときは、ゲーム画面で物をクリックして選べる

変えた値はすぐゲームに反映されますが、ファイルには保存するまで書かれません。保存していない項目は名前が黄色になります。保存した値はコードの初期値より優先されるので、コードの初期値を変えても動きが変わらないときは、保存した値が残っていないかを見てください。詳しくは [エディター画面](project/Engine/Docs/guides/editor.md) と [パラメータの調整と保存](project/Engine/Docs/guides/parameters.md) にあります。

## チームで守ること

- `Engine/` の中は直さない。不具合や欲しい機能は、エンジンの担当者に伝える。直した所は、エンジンを更新したときにぶつかる
- エンジンの更新は `.\Engine\UpdateEngine.ps1 <版>` で行い、先に `Engine/CHANGELOG.md` を読む。ゲーム側で直す必要がある変更は「対応が必要」に書いてある。締め切りの前は更新しない
- 保存した JSON (`Assets/Data/ParameterStore/`) を手で直すときは、ゲームを閉じてから直す。開いたまま保存すると上書きされる
- 保存のキー名 (`Bind` の 1 つ目) は後から変えない。変えると保存した値が読まれなくなる。画面に出す名前 (`Draw` の 2 つ目) は変えてよい
- 名前とコメントは、[名前の付け方](project/Engine/Docs/concepts/naming.md)、[コメントの書き方](project/Engine/Docs/concepts/comments.md)、[コードを書くときに必要なこと](project/Engine/Docs/concepts/conventions.md) に合わせる

## ドキュメント

ドキュメントは `project/Engine/Docs` にあり、GitHub Pages にも公開しています。目次は [project/Engine/Docs/index.md](project/Engine/Docs/index.md) です。やりたいことが決まっているときは、次のページから読んでください。

- シーンを作って切り替える: [シーン](project/Engine/Docs/guides/scene.md)
- キャラクターやアイテムを作る、ほかの物を探す・消す: [GameObject](project/Engine/Docs/guides/gameobject.md)
- キーボード・マウス・パッドで操作する: [入力](project/Engine/Docs/guides/input.md)
- 数値や色をエディターで調整して保存する: [パラメータの調整と保存](project/Engine/Docs/guides/parameters.md)
- 自分の物をアウトライナーとインスペクターに出す: [エディター画面](project/Engine/Docs/guides/editor.md)
- モデルを出す、色を変える、アニメーションさせる: [3D モデルとアニメーション](project/Engine/Docs/guides/model.md)
- HP ゲージやスコアなど、画像や文字を出す: [UI](project/Engine/Docs/guides/ui.md)
- キャラクターを追うカメラ、画面の揺れ: [カメラ](project/Engine/Docs/guides/camera.md)
- パーティクル、ライト、ポストエフェクト、時間帯と天気: [エフェクトとライト](project/Engine/Docs/guides/effects.md)
- 地面の高さ、草の火、雷: [地形・草・天気をゲームから使う](project/Engine/Docs/guides/environment.md)
- 効果音と BGM: [音](project/Engine/Docs/guides/audio.md)
- 触れたら何か起こす、弾が当たったか調べる: [当たり判定](project/Engine/Docs/guides/collision.md)
- モデル・画像・音・フォントを足す: [アセットの追加](project/Engine/Docs/guides/assets.md)
- うまく動かない・重い原因を調べる: [デバッグ](project/Engine/Docs/guides/debugging.md)
- 提出や配布のためにまとめる: [完成版を作る](project/Engine/Docs/guides/packaging.md)
- 関数の名前や引数を調べる: [早見表](project/Engine/Docs/reference/cheatsheet.md)、[API リファレンス](project/Engine/Docs/reference/api.md)

## LAST BLOOD のコードを参考にする

LAST BLOOD はエンジンの機能をほぼすべて使っているので、自分のゲームで同じことをしたいときの参考になります。

- プレイヤーの状態 (通常・走る・回避・這う・構える) を分ける: [`Player.cpp`](project/Game/GameObject/Character/Player/Player.cpp) と `PlayerState*.cpp`
- 種類の違う敵を共通の土台で作る: [`Enemy.h`](project/Game/GameObject/Character/Enemy/Enemy.h)、[`IEnemyBehavior.h`](project/Game/GameObject/Character/Enemy/IEnemyBehavior.h)
- 敵をまとめて出して管理する: [`EnemyManager.cpp`](project/Game/GameObject/Character/Enemy/EnemyManager.cpp)
- 三人称のカメラ: [`FollowCamera.cpp`](project/Game/Camera/FollowCamera.cpp)
- 操作をキーボードとパッドに割り当てる: [`GameInput.cpp`](project/Game/Global/GameInput.cpp)
- 当たり判定のレイヤーを決める: [`CollisionConfig.h`](project/Game/Global/CollisionConfig.h)
- 草に火をつけ、燃えている所でダメージを与える: [`GrassFireEffects.cpp`](project/Game/GameObject/Field/GrassFireEffects.cpp)、[`PlayerBurn.cpp`](project/Game/GameObject/Character/Player/PlayerBurn.cpp)
- 画面の UI、ポーズメニュー、結果画面: [`GameUI.cpp`](project/Game/GameObject/UI/GameUI.cpp)、[`PauseMenu.cpp`](project/Game/GameObject/UI/PauseMenu.cpp)、[`ResultScreen.cpp`](project/Game/GameObject/UI/ResultScreen.cpp)
- ステージごとに設定を分ける: [`StageCatalog.h`](project/Game/Global/StageCatalog.h)、[`PlayScene.cpp`](project/Game/Scene/PlayScene.cpp)

遊ぶときは、WASD で移動、マウスで視点、左クリックで撃ち、右クリックで構えます。Space でジャンプ、左 Shift で走り、左 Ctrl で回避、C で這い、Q で弾を切り替え、Esc でポーズです。ゲームパッドでも遊べます。

## ビルド構成

普段のゲーム作りは Development を使います。最適化されていて速く、エディターも使えます。Debug は、エンジンの不具合を調べるときに使います。遅いですが、DirectX 12 のデバッグレイヤーで描画の使い方の間違いを報告し、シェーダーのデバッガーで 1 行ずつ追えます。Release は完成版の確認と配布に使い、ビルドすると、ほかの PC で動く形のフォルダを出力先の `Package` に作ります。

Release はシェーダーをその場でコンパイルせず、Development で作った `Cache/Shaders/` を使います。シェーダーを変えたら、Release の前に Development で一度起動してください。エンジンの初期設定では Release にエディターは入りませんが、LAST BLOOD は Release でも F1 でエディターを出せるようにしています。

## フォルダの構成

ゲームを作るときに触るのは、基本的に `Game/` と `Assets/` だけです。

- `project/Engine/` はエンジン。別のリポジトリを git subtree で取り込んでいるので、直さない。中には、ソース (`Source/`)、シェーダー (`Shaders/`)、エンジンが使う素材 (`Assets/`)、ドキュメント (`Docs/`)、新しいゲームのテンプレート (`Template/`)、外部ライブラリ (`externals/`) がある
- `project/Game/` は LAST BLOOD のコード。シーン、キャラクター、フィールド、UI に分けている
- `project/Assets/` は、ゲームのモデル、テクスチャ、音、保存した調整値
- `Cache/`、`logs/`、`Dumps/` は実行すると作られ、git では管理していない。`Cache/` は消しても次の起動で作り直される

## 困ったとき

- 起動すると「有効な Win32 アプリケーションではありません」と出るときは、スタートアップ プロジェクトが DirectXTex になっている。ゲームのプロジェクトを右クリックして「スタートアップ プロジェクトに設定」を選ぶ
- ビルドで「未解決の外部シンボル」と出るときは、足した `.cpp` をプロジェクトに追加していない。`Game` を右クリックして「追加」→「既存の項目」で足す
- モデル、テクスチャ、音が出ないときは、画面に出る「開発用のエラー」に、見つからない名前と直し方が出ている
- モデルが真っ黒に見えるときは、シーンに `Environment` を置いていない。太陽の光は `Environment` が決めている
- 文字の漢字が出ないときは、使う漢字を `Assets/Data/Fonts/Charset.txt` に書き足す
- Release でシェーダーが古いときは、Development で一度起動して `Cache/Shaders/` を作り直す
- `UpdateEngine.ps1` で「スクリプトの実行が無効」と出るときは、PowerShell で一度だけ `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned` を実行する

ほかのことは [デバッグ](project/Engine/Docs/guides/debugging.md) を読むか、エンジンの担当者に聞いてください。

## ライブラリと素材

Dear ImGui、ImGuizmo、DirectXTex、assimp、nlohmann/json、FastNoiseLite、D3DX12、WinPixEventRuntime、DirectX Shader Compiler を使っています。フォントは Noto Sans JP、Zen Maru Gothic、Cinzel (SIL Open Font License 1.1) と Material Icons (Apache License 2.0) です。3D モデルとアニメーションは [Sketchfab](https://sketchfab.com/) と [Mixamo](https://www.mixamo.com/)、テクスチャと環境マップは [Poly Haven](https://polyhaven.com/) のものを使っています。ライセンスの全文は [THIRD_PARTY_NOTICES.txt](project/THIRD_PARTY_NOTICES.txt) にあります。素材を足したときは、ここと THIRD_PARTY_NOTICES に書き足してください。
