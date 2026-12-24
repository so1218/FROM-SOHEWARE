<div align="center">

# FromSoheWare Engine

**C++20 と DirectX 12 で作った、チームでゲームを作るための自作ゲームエンジン**

[![DebugBuild](https://github.com/so1218/FROM-SOHEWARE/actions/workflows/DebugBuild.yml/badge.svg)](https://github.com/so1218/FROM-SOHEWARE/actions/workflows/DebugBuild.yml)
[![DevelopmentBuild](https://github.com/so1218/FROM-SOHEWARE/actions/workflows/DevelopmentBuild.yml/badge.svg)](https://github.com/so1218/FROM-SOHEWARE/actions/workflows/DevelopmentBuild.yml)
[![ReleaseBuild](https://github.com/so1218/FROM-SOHEWARE/actions/workflows/ReleaseBuild.yml/badge.svg)](https://github.com/so1218/FROM-SOHEWARE/actions/workflows/ReleaseBuild.yml)
[![Docs](https://github.com/so1218/FROM-SOHEWARE/actions/workflows/Docs.yml/badge.svg)](https://github.com/so1218/FROM-SOHEWARE/actions/workflows/Docs.yml)

<br />

<img src="project/Engine/Docs/textures/scene_01.png" width="88%" alt="FromSoheWare で描いた森と霧" />

</div>

このリポジトリには、エンジンと、エンジンで作っている TPS『LAST BLOOD』が入っています。エンジンを使ってゲームを作る人は、この README を上から順に読んでください。最初の 1 時間で、ゲームを動かし、エディターで値を変え、自分のゲームを作り始めるところまで進めます。

---

## 目次

1. [まずやること](#まずやること)
2. [エンジンの考え方](#エンジンの考え方)
3. [エディターの使い方](#エディターの使い方)
4. [チームで守ること](#チームで守ること)
5. [やりたいことから探す](#やりたいことから探す)
6. [LAST BLOOD を参考にする](#last-blood-を参考にする)
7. [ビルド構成](#ビルド構成)
8. [フォルダの構成](#フォルダの構成)
9. [困ったとき](#困ったとき)
10. [使っているライブラリと素材](#使っているライブラリと素材)

---

## まずやること

次の 3 つを順に進めると、エンジンでゲームを作る流れが一通り分かります。

| | やること | 目安 | 読むところ |
| :---: | :--- | :--- | :--- |
| 1 | このリポジトリをビルドして、LAST BLOOD を動かす | 15 分 | 下の「動かす」 |
| 2 | チュートリアルで、ボールを転がしてジェムを集める小さなゲームを作る | 2〜3 時間 | [チュートリアル](project/Engine/Docs/tutorial/index.md) |
| 3 | テンプレートから自分のゲームを始める | 15 分 | [新しいゲームを始める](project/Engine/Docs/start/new-project.md) |

### 動かす

**必要なもの**

| 項目 | 条件 |
| :--- | :--- |
| OS | Windows 10 / 11 (64 bit) |
| 開発ツール | Visual Studio 2026 (「C++ によるデスクトップ開発」を入れたもの。プラットフォームツールセット v145) |
| GPU | DirectX 12 と Shader Model 6.0 に対応したもの |

**手順**

1. このリポジトリをクローンする
2. `project/FromSoheWare.slnx` を Visual Studio で開く
3. ソリューションを右クリック →「NuGet パッケージの復元」
4. ソリューションエクスプローラーで `FromSoheWare` を右クリック →「スタートアップ プロジェクトに設定」
5. 上のビルド構成を **Development**、プラットフォームを **x64** にして F5 で起動する

初回はシェーダーのコンパイルとテクスチャの変換をするので、起動に時間がかかります。2 回目からは `Cache/` に残った結果を使うので速くなります。

> [!TIP]
> 起動したら、エディターの「ヘルプ」→「ショートカット」で操作の一覧を見られます。F1 でエディターを消すと、実際のゲームの画面になります。

---

## エンジンの考え方

ゲームのコードは、次の 4 つを覚えれば書けます。

```mermaid
flowchart TD
    Game["Game<br/>ウィンドウの設定とシーンの登録"] --> Scenes["SceneManager<br/>シーンの切り替え"]
    Scenes --> Scene["シーン<br/>タイトル画面、ゲーム画面など"]
    Scene --> Objects["GameObject<br/>キャラクター、敵、アイテム、UI"]
    Objects -. 使う .-> Engine["Engine<br/>モデル、音、ライト、パーティクルなどの機能"]
```

| もの | 役目 | 書く所 |
| :--- | :--- | :--- |
| **Game** | ウィンドウの設定と、どのシーンがあるかを決める | `Game/Game.cpp` |
| **シーン** | 画面 1 つ分。そのシーンに置く GameObject を作る | `Game/Scene/` |
| **GameObject** | シーンに置く物すべて。`Initialize`・`Update`・`Draw`・`DebugGui` をエンジンが呼ぶ | `Game/GameObject/` |
| **Engine** | モデルや音などの機能の入口。GameObject に `Engine*` を渡して使う | 書かない (`Engine/` は直さない) |

GameObject は、だいたい次の形になります。

```cpp
class Ball : public FS::GameObject
{
public:
    explicit Ball(FS::Engine* engine);

    void Initialize() override;   // シーンに入るたびに 1 回
    void Update() override;       // 毎フレーム。動きを書く
    void Draw() override;         // 毎フレーム。描く物を登録する
    void DebugGui() override;     // 毎フレーム。エディターに調整項目を出す

private:
    FS::Engine* engine_ = nullptr;
    std::unique_ptr<FS::Model> model_;
    std::unique_ptr<FS::PropertyBinder> binder_;
    float moveSpeed_ = 6.0f;
};
```

ゲームで調整したい数値は、コードに書き込まずに `PropertyBinder` に登録します。登録するとエディターで変えられるようになり、保存すると JSON に残ります。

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

この 3 つ (GameObject、PropertyBinder、Inspector) が分かれば、ほかの機能は必要になったときにガイドを読めば足ります。1 フレームの中で何がどの順に呼ばれるかは [全体の構成と 1 フレームの流れ](project/Engine/Docs/concepts/architecture.md) にあります。

---

## エディターの使い方

Debug と Development で起動すると、ゲーム画面のまわりに調整用のウィンドウが並んだエディターの画面になります。並びは Unity や Unreal Engine と同じです。

| 場所 | できること |
| :--- | :--- |
| アウトライナー (左) | 調整できる物が種類ごとに並ぶ。クリックした物の項目が右に出る |
| インスペクター (右) | 選んだ物の調整項目。上の欄に入れた文字に合う項目だけを並べられる |
| ゲーム画面 (中央) | 上のツールバーで、ギズモ・表示する物・デバッグカメラを切り替える |
| 下のタブ | ログ、GPU 時間、描画の統計、バッファビューアー、パーティクルエディター、保存データ |

**よく使う操作**

| 操作 | 内容 |
| :--- | :--- |
| F1 | エディターを消して、ゲームの画面だけにする。もう一度押すと戻る |
| Ctrl+S | 保存していない変更をすべて保存する |
| Ctrl+Z / Ctrl+Y | インスペクターで変えた値を戻す・やり直す |
| 項目を右クリック | 保存した値か初期値に戻す |
| Y | デバッグカメラを使う・やめる。中ボタンのドラッグで回り、Shift を押しながらで平行移動、ホイールで寄る |
| 1 / 2 / 3 | ギズモを移動・回転・拡大にする |
| ゲーム画面で左クリック | 一時停止中かデバッグカメラのとき、物を選ぶ |

Ctrl のショートカットは、ゲームの操作とぶつからないよう、ゲーム画面以外を触っているときだけ使えます。

**値の保存について**

- 変えた値はすぐゲームに反映される。ファイルには保存するまで書かれない
- 保存していない項目は名前が黄色になり、アウトライナーの名前の横にも印が出る。右上には保存していない変更の数が出る
- 保存した値はコードの初期値より優先される。コードの初期値を変えても動きが変わらないときは、保存した値が残っている

詳しくは [エディター画面](project/Engine/Docs/guides/editor.md) と [パラメータの調整と保存](project/Engine/Docs/guides/parameters.md) を見てください。

---

## チームで守ること

| 決まり | 理由 |
| :--- | :--- |
| **`Engine/` の中は直さない**。不具合や欲しい機能はエンジンの担当者に伝える | 直した所は、エンジンを更新したときにぶつかる |
| エンジンの更新は `.\Engine\UpdateEngine.ps1 <版>` で行い、先に `Engine/CHANGELOG.md` を読む | ゲーム側で直す必要がある変更は、CHANGELOG の「対応が必要」に書いてある |
| 保存した JSON (`Assets/Data/ParameterStore/`) を手で直すときは、ゲームを閉じてから | ゲームを開いたまま保存すると、手で直した内容が上書きされる |
| 保存のキー名 (`Bind` の 1 つ目) は後から変えない。画面に出す名前 (`Draw` の 2 つ目) は変えてよい | キー名を変えると、保存した値が読まれなくなる |
| 締め切りの前はエンジンを更新しない | 更新で動きが変わることがある |
| 名前とコメントは決まりに合わせる | [名前の付け方](project/Engine/Docs/concepts/naming.md)、[コメントの書き方](project/Engine/Docs/concepts/comments.md)、[コードを書くときに必要なこと](project/Engine/Docs/concepts/conventions.md) |

---

## やりたいことから探す

| やりたいこと | 読むところ |
| :--- | :--- |
| タイトル画面とゲーム画面を作って切り替えたい | [シーン](project/Engine/Docs/guides/scene.md) |
| キャラクターやアイテムを作りたい。ほかの物を探したい・消したい | [GameObject](project/Engine/Docs/guides/gameobject.md) |
| キーボード・マウス・パッドで操作したい | [入力](project/Engine/Docs/guides/input.md) |
| 数値や色をエディターで調整して保存したい | [パラメータの調整と保存](project/Engine/Docs/guides/parameters.md) |
| 自分の物をアウトライナーとインスペクターに出したい | [エディター画面](project/Engine/Docs/guides/editor.md) |
| モデルを出したい。色を変えたい。アニメーションさせたい | [3D モデルとアニメーション](project/Engine/Docs/guides/model.md) |
| HP ゲージやスコアなど、画像や文字を出したい | [UI (画像と文字)](project/Engine/Docs/guides/ui.md) |
| キャラクターを追うカメラを作りたい。画面を揺らしたい | [カメラ](project/Engine/Docs/guides/camera.md) |
| パーティクル・ライト・ポストエフェクトを使いたい。時間帯や天気を変えたい | [エフェクトとライト](project/Engine/Docs/guides/effects.md) |
| 地面の高さを知りたい。草に火をつけたい。雷を落としたい | [地形・草・天気をゲームから使う](project/Engine/Docs/guides/environment.md) |
| 効果音や BGM を鳴らしたい | [音](project/Engine/Docs/guides/audio.md) |
| 触れたら何か起こしたい。弾が当たったか調べたい | [当たり判定](project/Engine/Docs/guides/collision.md) |
| モデル・画像・音・フォントを足したい | [アセットの追加](project/Engine/Docs/guides/assets.md) |
| うまく動かない・重い原因を調べたい | [デバッグ](project/Engine/Docs/guides/debugging.md) |
| 提出や配布のためにまとめたい | [完成版を作る](project/Engine/Docs/guides/packaging.md) |
| 関数の名前や引数を調べたい | [早見表](project/Engine/Docs/reference/cheatsheet.md) / [API リファレンス](project/Engine/Docs/reference/api.md) |
| 描画の仕組みを知りたい・エンジンを改造したい | [エンジンの仕組み](project/Engine/Docs/concepts/index.md) |

ドキュメントの目次は [project/Engine/Docs/index.md](project/Engine/Docs/index.md) です。GitHub Pages にも公開しています。

---

## LAST BLOOD を参考にする

LAST BLOOD は、このエンジンの機能をほぼすべて使っているゲームです。自分のゲームで同じことをしたいときは、次のコードが参考になります。

| やりたいこと | 参考になるコード |
| :--- | :--- |
| プレイヤーの状態 (通常・走る・回避・這う・構える) を分ける | [`Player.cpp`](project/Game/GameObject/Character/Player/Player.cpp) と `PlayerState*.cpp` |
| 種類の違う敵を、共通の土台で作る | [`Enemy.h`](project/Game/GameObject/Character/Enemy/Enemy.h)、[`IEnemyBehavior.h`](project/Game/GameObject/Character/Enemy/IEnemyBehavior.h)、`ZombieBehavior`、`FloatingBehavior` |
| 敵をまとめて出す・管理する | [`EnemyManager.cpp`](project/Game/GameObject/Character/Enemy/EnemyManager.cpp) |
| 三人称のカメラ | [`FollowCamera.cpp`](project/Game/Camera/FollowCamera.cpp) |
| 操作をキーボードとパッドに割り当てる | [`GameInput.cpp`](project/Game/Global/GameInput.cpp) |
| 当たり判定のレイヤーを決める | [`CollisionConfig.h`](project/Game/Global/CollisionConfig.h) |
| 草に火をつけ、燃えている所でダメージを与える | [`GrassFireEffects.cpp`](project/Game/GameObject/Field/GrassFireEffects.cpp)、[`PlayerBurn.cpp`](project/Game/GameObject/Character/Player/PlayerBurn.cpp) |
| 画面の UI、ポーズメニュー、結果画面 | [`GameUI.cpp`](project/Game/GameObject/UI/GameUI.cpp)、[`PauseMenu.cpp`](project/Game/GameObject/UI/PauseMenu.cpp)、[`ResultScreen.cpp`](project/Game/GameObject/UI/ResultScreen.cpp) |
| ステージごとに設定を分ける | [`StageCatalog.h`](project/Game/Global/StageCatalog.h)、[`PlayScene.cpp`](project/Game/Scene/PlayScene.cpp) |

<details>
<summary><b>LAST BLOOD の遊び方と操作</b></summary>

救助のヘリが来る 20 時まで生き残る三人称視点のシューティングです。時刻は昼から夜へ進み、19 時からは雷雨になります。焼夷弾で草を燃やして敵を巻き込んだり、草むらや濃い霧に隠れて敵から見つかりにくくしたりできます。

| 操作 | キーボードとマウス | ゲームパッド |
| :--- | :--- | :--- |
| 移動 | W A S D | 左スティック |
| 視点 | マウス / 矢印キー | 右スティック |
| 撃つ | 左クリック / J | RT |
| 構える | 右クリック / K | LT |
| ジャンプ | Space | A |
| 走る | 左 Shift | 左スティックの押し込み |
| 回避 | 左 Ctrl | B |
| 這う | C | X |
| 弾を切り替える | Q | Y |
| ポーズ | Esc | メニュー |
| チュートリアルを飛ばす | Tab | ビュー |

</details>

<details>
<summary><b>エンジンでできること</b></summary>

| 分類 | 機能 |
| :--- | :--- |
| 描画 | PBR、カスケードシャドウ (3 枚)、SSAO、ブルーム、被写界深度、トーンマッピング、ビネット |
| 自然 | ボリュメトリックフォグ、空・太陽・月・雲・星、時間帯と天気の移り変わり、GPU で生成する草 (最大 200 万本)、木 (最大 8,000 本)、花、地形と遠景、雨と雷 |
| ゲームとのつながり | 草の延焼、プレイヤーや敵が通った所の草と霧の押しのけ、地面の高さの取得 |
| キャラクター | スキニングアニメーション、当たり判定とレイキャスト、ステートマシン |
| 見た目の部品 | パーティクルとトレイル、SDF フォントの文字 (縁取り・影・縦書き)、画像の UI |
| 音 | XAudio2 / X3DAudio による効果音・BGM・位置のある音 |
| 道具 | エディター、調整値の保存と元に戻す、GPU 時間の計測、描画の統計、バッファビューアー、開発用のエラーの一覧、ログ |

描画の手順は [描画パイプライン](project/Engine/Docs/concepts/rendering.md) にあります。

</details>

---

## ビルド構成

| 構成 | 使う場面 |
| :--- | :--- |
| **Development** | 普段のゲーム作り。最適化されていて速く、エディターも使える |
| **Debug** | エンジンの不具合を調べるとき。遅いが、DirectX 12 のデバッグレイヤーで描画の使い方の間違いを報告する。シェーダーも最適化せずにコンパイルし、シェーダーのデバッガーで 1 行ずつ追える |
| **Release** | 完成版の確認と配布。ビルドすると、ほかの PC で動く形のフォルダを出力先の `Package` に作る |

> [!IMPORTANT]
> Release はシェーダーをその場でコンパイルせず、Development で作った `Cache/Shaders/` の結果を使います。シェーダーを変えたら、Release の前に Development で一度起動してください。

エンジンの初期設定では、Release にはエディターが入りません。LAST BLOOD は Release でも F1 でエディターを出せるように、`FromSoheWare.vcxproj` の Release に `ENABLE_IMGUI` などを足しています。

---

## フォルダの構成

```text
FromSoheWare/
├── .github/workflows/   # 3 つの構成のビルドと、ドキュメントの公開
├── project/
│   ├── FromSoheWare.slnx
│   ├── main.cpp
│   ├── Engine/          # エンジン。直さない (別のリポジトリを git subtree で取り込んでいる)
│   │   ├── Source/      # エンジンのソース
│   │   ├── Shaders/     # シェーダー
│   │   ├── Assets/      # エンジンが使うテクスチャ・モデル・フォント・描画の設定
│   │   ├── Docs/        # ドキュメント
│   │   ├── Template/    # 新しいゲームのテンプレート
│   │   └── externals/   # 外部ライブラリ
│   ├── Game/            # ゲームのコード (シーン、キャラクター、フィールド、UI)
│   └── Assets/          # ゲームのモデル・テクスチャ・音・保存した調整値
└── README.md
```

ゲームを作るときに触るのは、基本的に `Game/` と `Assets/` だけです。`Cache/` (シェーダーとテクスチャの変換結果)、`logs/`、`Dumps/` は実行すると作られ、git では管理していません。`Cache/` は消しても次の起動で作り直されます。

---

## 困ったとき

| 症状 | 直し方 |
| :--- | :--- |
| 起動すると「有効な Win32 アプリケーションではありません」と出る | スタートアップ プロジェクトが DirectXTex になっている。ゲームのプロジェクトを右クリック →「スタートアップ プロジェクトに設定」 |
| ビルドで「未解決の外部シンボル」と出る | 足した `.cpp` をプロジェクトに追加していない。`Game` を右クリック →「追加」→「既存の項目」 |
| モデル・テクスチャ・音が出ない | 画面に出る「開発用のエラー」に、見つからない名前と直し方が出る |
| モデルが真っ黒に見える | シーンに `Environment` を置いていないので、太陽の光がない |
| コードの初期値を変えても動きが変わらない | 保存した値が優先されている。項目を右クリックして初期値に戻すか、JSON のその値を消す |
| 文字の漢字が出ない | 使う漢字を `Assets/Data/Fonts/Charset.txt` に書き足す ([UI](project/Engine/Docs/guides/ui.md)) |
| Release で起動するとシェーダーが古い・出ない | Development で一度起動して、`Cache/Shaders/` を作り直す |
| `UpdateEngine.ps1` で「スクリプトの実行が無効」と出る | PowerShell で一度だけ `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned` を実行する |
| 重い | 速さは Development で確かめる。「GPU 時間」と「描画の統計」の見方は [デバッグ](project/Engine/Docs/guides/debugging.md) |

ここにないことは、エンジンの担当者に聞いてください。

---

## 使っているライブラリと素材

ライセンスの全文は [THIRD_PARTY_NOTICES.txt](project/THIRD_PARTY_NOTICES.txt) にあります。素材を足したときは、ここと THIRD_PARTY_NOTICES に書き足してください。

| 種類 | 内容 |
| :--- | :--- |
| ライブラリ | Dear ImGui (docking), ImGuizmo, DirectXTex, Open Asset Import Library (assimp), nlohmann/json, FastNoiseLite, D3DX12, WinPixEventRuntime, DirectX Shader Compiler |
| フォント | Noto Sans JP, Zen Maru Gothic, Cinzel (SIL Open Font License 1.1)、Material Icons (Apache License 2.0) |
| 3D モデル・アニメーション | [Sketchfab](https://sketchfab.com/), [Mixamo](https://www.mixamo.com/) |
| テクスチャ・環境マップ | [Poly Haven](https://polyhaven.com/) |
| 作るのに使った道具 | Blender, EffectTextureMaker, PIX for Windows |
