# 変更履歴

版ごとの変更点。ゲーム側で対応が必要な変更は「対応が必要」に書きます。

## 未リリース

### 変更
- `Graphics/RenderSystem` を役割ごとのフォルダに分けた。`#include` はファイル名だけで書くので、ゲーム側の変更は要らない
  - `Graphics/Pipeline`: `RenderPipeline`・`RenderCoordinator`・`PSOManager`・`RootSignatureManager`・`RootSignatureBuilder`
  - `Graphics/Drawable`: `Model`・`Sprite`・`Line`・`Skybox`・`Skydome`・`Terrain`
  - `Graphics/Environment`: `GrassSystem`・`FoliageSystem`・`TreeSystem`・`WorldInteractionSystem`・`LightningSystem`。ポストエフェクトではない `GrassFirePass`・`WorldInteractionPass` も `PostProcess` からここへ移した
  - `Graphics/Lighting`: `LightManager`・`ShadowMap` (`Resource` から移した)
  - `RenderCommon.h` は `Graphics/Renderer` へ移した
- `RenderCommon.h` の使っていない `RenderData` と、`RenderType` の使っていない値 (`Sprite`・`Trail`・`Particle`・`Line`・`Skybox`・`Grass`) を消した
- `Core` を役割ごとに分けた。`#include` はファイル名だけで書くので、ゲーム側の変更は要らない
  - `Core`: `pch`・`ProjectConfig`・`TimeManager`・`FrameLimiter`・`StringUtils`・`StateMachine` (`Framework` から移した)
  - `Platform`: `Window`
  - `Input`: `Input`・`InputBinding`・`RepeatInput`
  - `Parameter`: パラメータの調整と保存の仕組み。`GlobalVariables` (`Core` から) と `PropertyBinder` (`Debugs` から) を同じフォルダにまとめた
  - `Diagnostics`: `Logger`・`DevError` (`Debugs` から移した)
  - `Graphics/Device`: D3D12 のデバッグ用の `DebugLayerManager`・`DebugUtils` (`Debugs` から移した)
- 読み込みと GPU のリソースのフォルダを整理した
  - `AssetLoading`: `AssetFiles`・`TextureManager`・`ModelManager`・`AnimationManager` (`Resources` から)、`ModelLoader` (`Mesh` から)
  - `Graphics/GpuResource`: `Graphics/Resource` の名前を変えた。頂点とインデックスのバッファの `Mesh` もここへ移した
  - `Audio`: `AudioManager` (`Resources` から)
- 上の層のフォルダを整理した
  - `Scene`: `SceneManager`・`BaseScene`・`GameObject`・`GameObjectManager`・`ParticleSystemWrapper`・`Environment` (`Framework` から)。シーンの切り替えの状態 (`Fade` など) は `Scene/Transition`
  - `Graphics/Environment`: 時間と天候の `EnvironmentManager` (`Framework` から)。描画の多くが時間と天候を読むので、描画の層に置いた。`Skybox`・`Skydome`・`Terrain` も `Graphics/Drawable` から移した
  - `Editor`: `Debugs` の名前を変えた
  - `Application` はエンジンの入り口なので、`Engine` と同じく `Source/` の直下に置いた
  - `ShakeEffect` は `Camera` へ、`Frustum` は `Math` へ、`PIXColors.h` は `Graphics/Utility` へ移した
  - 落雷のシェーダー (`Lightning.VS.hlsl`・`Lightning.PS.hlsl`) を `Shaders/Effects` から `Shaders/Environment` へ移した
  - `BufferManager` は `Graphics/Utility` から `Graphics/GpuResource` へ、`BlendMode` は `Graphics/Utility` から `Graphics/Pipeline` へ移した
- `Math/Matrix`・`Math/Vector`・`Math/Utility` を `Math` にまとめた
- エンジンのコードを `Source/` にまとめた。`Engine/` の直下は `Source`・`Shaders`・`Assets`・`Docs`・`Template`・`externals` になる
- 中身のない `Utility` と、存在しない `externals/json` をインクルードのパスから消した
- 1 フレームの時間 (`GetDeltaTime`) に 0.1 秒の上限を付けた。ブレークポイントや読み込みで止まったあとに、1 フレームで大きく進まない
- `FrameLimiter` を直した。モニターのリフレッシュレートが目標の FPS の整数倍なら VSync を待つ回数で合わせ、自分では待たない (前は VSync と二重に待ってカクつくことがあった)。割り切れないときは前の目標の時刻から数えて待つので、誤差が積み重ならない。`targetFPS` が 0 以下なら VSync だけ
- コンソールの無いウィンドウのアプリなのに `std::cerr` や `printf` に出していて見えなかったメッセージを、`DevError` かログに出すようにした (アセットの名前の重なりなど)
- 音のファイルが壊れていても起動が止まらないようにした。読めなかった音は開発用のエラーで知らせる。音を出す機器が無い PC では、音を鳴らさずに動く
- ポーズで時間が止まっているあいだは、カメラの揺れも止まるようにした
- モデルに法線や UV が無いとき、Debug で止まらずに初期値を使うようにした。読めなかったモデルは開発用のエラーで知らせ、登録しない
- `Collider::CalculatePushBackVector` で、球の中心が箱の中に入ったときと、2 つの球の中心が重なったときに、押し戻す量が 0 になっていたのを直した
- `Camera` の位置や視野角をエディターで変えたときに、ビュー射影行列が古いまま残っていたのを直した
- `DebugCamera` をマウスで回したときに、真上や真下を越えてひっくり返らないようにした
- アセットのファイル名とフォルダ名は英数字と記号だけにした。日本語などの名前のファイルは読まずに、開発用のエラーを出す
- `Matrix4x4::TransformVector` が逆向きの回転を掛けていたのを直した。パーティクルの発生する形と `DebugDraw::DrawOBB` の向きが変わる
- `Matrix4x4::Decompose` が逆向きの回転を返していたのと、軸ごとに大きさが違う行列で大きさを間違えていたのを直した。`Quaternion::FromMatrix` は `ToMatrix` と同じ形 (上の 3 行が回転後の X・Y・Z 軸) の行列を読む
- `ParticleEmitter` で対象を追いかけるとき、ずらす量が対象と一緒に回らず、`SetOffsetScale` も効いていなかったのを直した
- ウィンドウが裏に回ると、押していたキーが押されたままになっていたのを直した。ほかのアプリを操作しているときのマウスのクリックも、入力として数えない
- `GlobalVariables` の JSON が壊れていても、起動や保存で止まらないようにした。壊れたファイルは読まず、上書きもしない
- `GlobalVariables::Get*Value` で、項目が無いときや型が違うときに Release で落ちていたのを直した。開発用のエラーを出して既定の値を返す。float の項目に整数が書かれていたら float にして読む
- `GlobalVariables` の画面で 256 バイト以上の文字列を表示すると落ちていたのを直した
- `PropertyBinder::Clear` で、スプライトと文字の登録が残っていたのを直した
- 行列とベクトルを掛ける順番を `Docs/concepts/conventions.md` の「座標と行列」と `Matrix4x4.h` に書いた。位置を変える関数は `TransformPoint`、方向を変える関数は `TransformVector` の 2 つにした
- `Math::PI` を `std::numbers::pi_v<float>` から作るようにした
- `GlobalVariables` の、中だけで使う関数 (`DrawGroupRecursive`・`GroupToJson`・`LoadFile`・`LoadGroupRecursive`・`JsonToAny`・`FindOrCreateGroup`) を private にした
- `ImGuiManager` の Gizmo の、操作の切り替えと右手系への変換の重複をまとめた。`dockInitialized_` と `resetSceneSize_` を private にした
- ウィンドウのクラス名を `FromSoheWareWindow` にした。使っていない `Window::RegisterWindowClass` を消した
- 使っていないコードを消した (`Logger` のコンソールの色、`AudioPlayer` の `VoiceCallback`、`DebugCamera` と `Camera` の使っていない関数など)

### 対応が必要
- シングルトンの `GetInstance()` をすべて参照を返す形にそろえた。`TimeManager`・`EnvironmentManager`・`GlobalVariables`・`AnimationManager` は `->` を `.` に直す (例: `TimeManager::GetInstance().GetDeltaTime()`)。ポインタの変数に入れているところは `&TimeManager::GetInstance()` にする
- `Logger::Instance()` と `DebugLayerManager::Instance()` は `GetInstance()` にした
- `LOG_DEBUG` を消した (既定で何も出ていなかった)。`LOG_INFO` を使う
- `Camera` の `SetViewMatrix`・`SetProjectionMatrix`・`SetViewProjectionMatrix`・`SetWorldRotationEuler`・`GetForward`・`GetFrustumPlanes`・`UpdateViewMatrix`・`UpdateProjectionMatrix` を消した。行列は `UpdateViewProjectionMatrix` でまとめて作り直す
- `TimeManager::Reset` と `ShakeEffect::IsJustFinished` を消した
- アセットのファイル名やフォルダ名に日本語などを使っていたら、英数字に変える
- 名前を変えた・消した関数を直す
  - `Quaternion::QuaternionFromEuler` → `Quaternion::FromEuler`、`Quaternion::QuaternionToEuler` → `Quaternion::ToEuler`
  - `Math::MyMin`・`Math::MyMax`・`Math::Clamp` → `std::min`・`std::max`・`std::clamp`
  - `Math::CrossProduct(a, b)` → `a.Cross(b)`
  - `Matrix4x4::Transform(Vector3)` → `TransformPoint`。`TransformNormal` は消した (方向は `TransformVector` を使い、必要なら `Normalize` する)
  - `Vector4::Normalized` → `Vector4::Normalize`
- パーティクルの発生する形や、`Decompose` で取った回転の向きを、今までの逆向きに合わせて調整していたら調整し直す。`Quaternion::FromMatrix` に自分で作った行列を渡しているときは、上の 3 行に軸を入れる形にする
- ゲームのプロジェクトのインクルードのパスに、エンジンのフォルダ (`Engine\Core` など) を自分で足している場合は、`Engine\Source\Core` のように直す。`Engine.vcxitems` のパスだけを使っている場合は何もしなくてよい

## v1.3.0 (2026-11-30)

## v1.2.0 (2026-11-23)

## v1.1.0 (2026-11-13)

最初の版

### はじめ方
- `Template/` のテンプレートから始める。手順は `Docs/start/new-project.md`
- エンジンの更新は `UpdateEngine.ps1`。使い方は `README.md`
- 完成版のまとめ方は `Docs/guides/packaging.md`
