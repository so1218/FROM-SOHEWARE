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

### 対応が必要
- ゲームのプロジェクトのインクルードのパスに、エンジンのフォルダ (`Engine\Core` など) を自分で足している場合は、`Engine\Source\Core` のように直す。`Engine.vcxitems` のパスだけを使っている場合は何もしなくてよい

## v1.3.0 (2026-11-30)

## v1.2.0 (2026-11-23)

## v1.1.0 (2026-11-13)

最初の版

### はじめ方
- `Template/` のテンプレートから始める。手順は `Docs/start/new-project.md`
- エンジンの更新は `UpdateEngine.ps1`。使い方は `README.md`
- 完成版のまとめ方は `Docs/guides/packaging.md`
