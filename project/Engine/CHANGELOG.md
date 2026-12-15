# 変更履歴

版ごとの変更点。ゲーム側で対応が必要な変更は「対応が必要」に書きます。

## 未リリース

### 変更
- GPU時間と描画の統計の表を見やすくした。数は右に寄せ、割合はセルの中の帯で表す。表の見た目をそろえる `Editor/EditorTable.h` を足した
- エディターの表とグラフの色を、ImGuiの既定の灰色と青から、ほかの画面と同じ紺と生成りにそろえた
- ログのウィンドウを、時刻、種類、内容を並べた線のない一覧にし、場所は選んだときの下の欄に出す。色を付けるのは種類の列だけにした。表には改行の前の1行目だけを出し、行を選ぶと下に全文を出す。開発用のエラーのウィンドウも、文を地の色にし、タイトルバーの赤を落ち着かせた
- ログの文を日本語の常体にそろえ、何が起きたかと代わりにどうしたかを書くようにした。区切り線と、開始・成功だけのログ (モデルの読み込み、ルートシグネチャの作成、DSV の作成、フォントの作成) を出さないようにした。書き方は `Docs/guides/debugging.md` の「ログ」に書いた
- シェーダーの読み込みとコンパイルの失敗、フォントと FontList.csv の間違い、読み込んでいないフォント名を、ログではなく「開発用のエラー」に出すようにした。定義していないルートシグネチャの名前は、assert ではなく `DevError::Fatal` で止める
- 起動時の環境 (GPU と VRAM、画面の大きさ、FPS の合わせ方、音の出力)、アセットと PSO・ルートシグネチャ・シェーダーの読み込みと作成、種類ごとの数と時間、シーンの切り替え、調整値の保存をログに出すようにした。調整値を保存できなかったときは、メッセージボックスと assert ではなく「開発用のエラー」に出す
- Visual Studio の出力ウィンドウで日本語のログが化けないようにした。ログの時刻とログのファイル名を、UTC ではなく PC の時刻にし、ミリ秒までにした。ログの履歴を守っていた mutex を外した。ログはメインのスレッドからだけ出しているので要らず、ログの画面を描いている間にログを出すと止まるおそれがあった
- 開発用のエラーの文に、直し方の 2 行目を足した。調整値の JSON を開けなかったときと、製品版でシェーダーのキャッシュが無いときは、メッセージボックスを直接出さずに `DevError` を通す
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
  - `Scene`: `SceneManager`・`BaseScene`・`GameObject`・`GameObjectManager`・`ParticleSystemWrapper`・`Environment` (`Framework` から)。`Fade` も `Scene` に置く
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
- `Math::RandomFloat` と `Math::RandomInt` を `rand()` から `<random>` (`std::mt19937`) にした。起動するたびに違う並びになり、`RandomInt` の偏りも無くなった
- `GlobalVariables` の、中だけで使う関数 (`DrawGroupRecursive`・`GroupToJson`・`LoadFile`・`LoadGroupRecursive`・`JsonToAny`・`FindOrCreateGroup`) を private にした
- `ImGuiManager` の Gizmo の、操作の切り替えと右手系への変換の重複をまとめた。`dockInitialized_` と `resetSceneSize_` を private にした
- ウィンドウのクラス名を `FromSoheWareWindow` にした。使っていない `Window::RegisterWindowClass` を消した
- シーンは入るたびに作り直すようにした。前は登録したときに 1 回だけ作り、戻ると同じシーンのオブジェクトの `Initialize` をもう一度呼んでいたので、状態が中途半端に残っていた。起動時に全部のシーンを作らなくなった
- シーンの切り替えの 3 つの状態クラス (`NormalState`・`FadeInState`・`FadeOutState`) を、`SceneManager` の中の切り替えの段階 1 つにまとめた
- フェードを、時間の速さに関係なく進めるようにした。ポーズ (時間の速さ 0) 中にシーンの切り替えを頼むと、フェードが終わらずに止まっていた。フェードの時間が 0 のときに NaN になっていたのも直した
- `GameObjectManager` の `Draw`・`DebugGui` の中で GameObject を作ると落ちていたのを直した。作った物は次の `Update` の最後に足す
- シーンの名前の重なりや、登録していないシーンへの切り替えを、Release でも開発用のエラーで知らせるようにした
- ウィンドウを最小化しているあいだは描かずに待つようにした
- 当たり判定の通知の途中で `Destroy` された物に、同じフレームの残りの `OnCollisionEnter`・`OnCollisionStay` を送らないようにした (消えた敵に 2 発目が当たっていた)。レイも消された物には当たらない
- 時間を進めてから入力を読むようにした。入力の更新は `Engine::BeginFrame` の中に移した
- `BaseScene` の処理を `BaseScene.cpp` に移した。派生したシーンが使っていない `sceneName_`・`collisionManager_`・`isColliderVisible_` を private にした
- ほかの GameObject が持つ子のための `GameObject::AttachAsChild` を足した
- `Fade` の中の値を private にした。`BaseScene` の関数から意味の無い `virtual ... final` を外した。`ParticleSystemWrapper` を `FS` 名前空間に入れた
- 使っていないコードを消した (`Logger` のコンソールの色、`AudioPlayer` の `VoiceCallback`、`DebugCamera` と `Camera` の使っていない関数など)
- マテリアルの定数バッファが解放されず、Model や AnimationModel を作るたびに GPU メモリが増え続けていたのを直した。マテリアルは作った所で持たず、寿命は `MaterialHandle` の ComPtr で決める
- フェンスの値を `CommandManager` だけで数えるようにした。`RenderCoordinator` が別に数えていたため、終了時の `WaitForGPU` が実際には待っていなかった
- アニメーションのファイルが読めないときやアニメーションが無いときに、落ちずに DevError を出すようにした。1 秒あたりの tick 数が無いファイルは 25 とみなす。キーが 1 つも無い成分は初期姿勢のままにする
- `AnimationModel` を止めている間やループしないアニメーションが終わった後に `AddJointRotationOffset` を毎フレーム呼ぶと、回転が重なっていくのを直した。ブレンド中に新しいアニメーションが終わっても、ブレンドは最後まで進む
- `RequestQuit` で終わるときに、ウィンドウが閉じずに最小化されていたのを直した
- FontList.csv の文字の大きさが数字でないときに、落ちずに警告を出してその行を飛ばすようにした
- `CalculateValue` を Vector3 用と Quaternion 用の 2 つから、テンプレート 1 つにまとめた
- `#pragma comment(lib)` の重複を消した
- `MaterialManager` クラスをやめ、`Material.h` の関数 `CreateMaterial(device)` にした。状態を持たないクラスを Engine から RendererManager まで渡し回していたため
- テクスチャを GPU に送るときの一時バッファが解放されず、全テクスチャ分残っていたのを直した
- テクスチャを sRGB として読むかを、元の画像の情報ではなく種類で決めるようにした。Albedo・UI・Particle・CubeMap は sRGB、Normal・Noise・Toon (Ramps) はリニア。同じ種類なのに画像によって明るさが違っていたのが揃う。決まりを変えたので、最初の起動で `Cache/Textures` と `Cache/EngineTextures` を作り直す
- パーティクルの発生間隔が 0 以下だとゲームが止まっていたのを直した
- パーティクルの JSON が壊れているときや値の型が違うときに、落ちずに DevError を出すようにした
- シェーダーのコンパイルに失敗したときや PSO の定義が無いときに、null で落ちずにメッセージを出して終了するようにした。SRV の枠が足りなくなったときも同じ
- PSO の定義に知らない名前 (ブレンドなど) を書いたときに DevError を出すようにした。`ShadowMapTreeFoliage` の `NoneCullSolid` は打ち間違いで裏面カリングになっていたので `NoCullSolid` に直した
- 異方性フィルタのサンプラーが実際には線形補間になっていたのを直した (`MaxAnisotropy` 16)
- 使っていなかったメイン用の深度バッファ、深度の SRV の重複、`BlendMode.cpp` の `GetBlendDesc` などを消した
- 続けられない間違いを知らせて終了する `DevError::Fatal` を足した
- `PropertyBinder::BindModel` で、結び付ける前に `MakeMaterialUnique` を呼ぶようにした。作ったばかりの Model は同じモデルを使う全ての Model とマテリアルを共有しているので、編集や保存した値がほかの Model にも移っていた
- `Sprite` の UV 行列を `UVTransform::MakeMatrix` で作るようにした
- `ParticleSystem::HasPreset` を足した。プリセットがあるかを、エミッターを作らずに確かめられる
- `AnimationModel::FindJointName` を足した。`"mixamorig:Spine1"` のような骨の名前を、`:` より後ろの名前 (`"Spine1"`) から探せる。Mixamo はダウンロードによって頭が `mixamorig1:` などに変わるため
- `AnimationModel::SetInPlaceJoint` を足した。指定した骨 (腰など) をアニメーションで水平に動かさず、その場で動くアニメーションにする。上下の動きは残る
- ループしないアニメーションから切り替えるとき、ブレンドの間に前のアニメーションが最初に巻き戻って、最初の姿勢が一瞬混ざっていたのを直した。前のアニメーションは前の速さで流し、最後の姿勢で止める
- マテリアルのディゾルブに、下から高さ順に現れる形 (`dissolveMode = 1`) を足した。`dissolveHeightMin`・`dissolveHeightMax` のワールドの高さの範囲で、しきい値を 1 から 0 へ下げると足元から組み上がる。影も同じ形で消える
- `AnimationModel::CopyMaterialsFrom` を足した。`ShareMaterialsFrom` と違い定数バッファは自分の物のままなので、同じ見た目を写したうえで、その AnimationModel だけディゾルブなどの値を変えられる
- パーティクルでビルボードを切ったとき、回転モジュールの X と Y の角度が描画に使われず、板がいつも Z 方向を向いていたのを直した。初期角度と角速度の X・Y・Z がすべて向きに反映される。X を 90 度にすると地面に寝た板になる
- 球・箱の重なりの判定 (`IsSphereOverlap`・`IsBoxOverlap`・`IsBoxSphereOverlap`) を `CollisionMath.h` に出した。コライダーを使わない攻撃の範囲などでも使える
- ポストエフェクトで、合成で使わない SSAO・被写界深度・ボリュームフォグを計算しないようにした。前はオフにしても毎フレーム計算していた
- SSAO のノイズ除去を 2 回かけていたのを 1 回にした。`BilateralBlurPass` は 1 つで横と縦の両方をぼかすのに、横用と縦用の 2 つを続けて実行していた
- ブルームの結果を全解像度の描画先へ描き写すのをやめた。合成は半解像度の結果をそのまま読む
- 天候の切り替えの途中で別の天候を頼むと、見た目が元の天候へ一瞬で戻っていたのを直した。その時点の見た目から次の天候へ移る。向かっている天候と同じものを頼んだときは、切り替えをやり直さない
- 使っていない `EnvironmentManager::GetVisualTimeOfDay`・`IsTimeFlowEnabled`、`WorldInteractionSystem::GetConstants`、`TreeSystem::AddInstance(const TreeInstance&)`、`FoliageSystem::GetGenerationData`、`Skydome::SetCloudNoiseTexture` を消した
- カーソルを閉じ込めている間も、左 Alt を押している間はカーソルを放して見せるようにした。スクリーンショットのツールなどを使うため。キーは `Input::SetCursorReleaseKey` で変えられ、0 で無効
- Alt だけを押して離したときにウィンドウのメニュー操作に入り、ゲームが止まっていたのを防いだ
- 使っていない `LightManager::UpdateShadowMatrix`・`UpdateDirectionalLightShadowMatrix` を消した。カスケードを入れる前の影 1 枚の処理
- モデルの影が一番遠いカスケードに描かれていなかったのを直した。影用の視錐台を段の数だけ作るようにした。あわせて、遠いカスケードで小さいモデルを影から外す処理をなくした
- 木の風の揺れを `Shaders/Environment/TreeWind.hlsli` にまとめ、木の見た目 (`Tree.VS`) と影 (`ShadowMapTree.VS`) で同じものを使うようにした。影の頂点シェーダーの出力は `Shaders/Shadow/ShadowCommon.hlsli` の `ShadowVSOutput` にそろえた
- 影とデバッグ線のシェーダーから使っていない宣言を消し、ルートシグネチャ `Line` の使っていない b1 を外した
- `Terrain::Raycast` を足した。レイが最初に地面の下へ入る所を返す。0.5 ずつ進めて、地面の下に入ったら二分探索で詰める
- `CollisionManager::SphereCast` を足した。球を飛ばして最初に当たったコライダーを返す。相手を球の半径だけ太らせてレイで調べ、始めから重なっている相手は無視する。カメラが壁に埋まらないようにするのに使える
- `RendererManager` の使っていない `TransitionColorToShaderResource`・`TransitionColorToRenderTarget`・`SetOffscreenColorResource`・`GetCameraFrustum`・`SetInteractionEntities` を消した。`RenderPipeline` から毎フレーム渡していたオフスクリーンのカラーリソースも渡さなくなった
- `PostEffectManager` の使っていない `GetBloomCombineSRVHandle`・`GetFinalPassRTV`・`GetFinalPassResource`・`GetVolumetricFogSRVIndex` を消した
- `TreeMaterialHandle::isLeafVisible` を足した。false にすると葉を描かず、葉の影も落とさない。幹だけの枯れ木にできる
- ボリュームフォグを、プレイヤーなどの体で押しのけられるようにした。流体は解かず、霧の注入の中で濃さを削り、ノイズを読む位置をずらして (ドメインワーピング)、時間で戻す。追加のパスは無い
  - 草を倒すために作っている通った跡の地図 (`WorldInteraction`) をそのまま読む。地面近くの霧だけを削り、跡の中心から外へ模様を押しやる。跡が薄れるほど押しやる向きを回し、巻きながら戻るように見せる
  - 霧を前のフレームと混ぜるときは、跡のある地面近くだけ今のフレームの重みを上げる。全体は滑らかなまま、押しのけの動きだけがにじまない
  - ポストエフェクトのボリュームフォグの「霧の押しのけ」で切り替えと調整ができ、既定で有効
- 雨でモデルと木の幹が濡れるようにした
  - 濡れ具合は `EnvironmentManager` が 1 つだけ持つ。天候の濡れ率へ、濡れるときと乾くときで別の秒数をかけて近づける。`GetWetness()` で取れ、`GlobalEnvironmentData::wetness` にも入る
  - モデルと木の幹は `surfaceWetness` を使う。地面より早く濡れきり、濡れきったときの粗さと色の暗さは環境の天候タブでまとめて決める。もとから粗さが低い所は粗くしない
  - モデルはマテリアルの「雨で濡れる」をオンにしたものだけが濡れる (`MaterialData::enableWetness`)
  - ルートシグネチャ `Instancing3D` と `Skinning` の最後に、b4 (ピクセルシェーダー) の環境の定数バッファを足した。`Instancing3D` は 14 番、`Skinning` は 15 番
  - 木の葉は濡れなくなった
  - 草の延焼は、雨で燃え広がりにくくなる (`Fire_RainSuppression`・`Fire_RainSpreadDistanceRate`)。今までは濡れ具合が送られておらず効いていなかった

- 草の延焼から、風下ほど燃え広がりやすくする処理を消した。`GrassFireConstants::windSpreadBias` を消し、空いた所へ `rainSpreadDistanceRate` を移した

- ボリュームフォグの押しのけを、プレイヤー以外の体でもにじまないようにした。時間方向に混ぜるときの「地面近く」を、先頭の体の足元の高さではなく、霧を書き込むときと同じ真下の地面からの高さで調べる
  - 高さの霧の基準の高さを `Volumetric/FroxelCommon.hlsli` の `EvaluateFogReferenceHeight` にまとめ、注入と時間方向の両方から使う
  - ルートシグネチャ `VoxelTemporalResolveCS` の最後に、地形のハイトマップ (t3) を足した
  - `FogInteractionData::trailBaseHeight` を消した

- ボリュームフォグのシェーダーで 2 か所に同じように書いていた、物までの距離と通った跡の地図の読み方を、`Volumetric/FroxelCommon.hlsli` の `CalculateSceneDistance`・`CalculateTrailUV`・`NormalizeTrailStrength` にまとめた。`VoxelSpatialFilter.CS` の使っていない定数バッファの宣言を消した。見た目は変わらない
- ステージを切り替えるたびに SRV が減っていき、上限の 1000 個を超えて止まるのを直した。`GrassRenderer`・`FoliageRenderer` は `Initialize` し直す前に前のディスクリプタを返し、`Terrain` は消えるときに自分で確保した高さの地図の SRV を返す
- ボリュームフォグの押しのけの跡が、きれいな溝のように見えるのを崩した。場所と時間で変わるノイズを、霧が巻く角度と削る境目に足す
  - `FogInteractionData` に `swirlTurbulence`・`carveBreakup`・`turbulenceScale`・`turbulenceSpeed` を足した (`interactionPadding` の前)
  - `VolumetricFogPass::InteractionSettings` に同じ 4 つを足し、`PostEffect/VolumetricFog/Interaction/` に `SwirlTurbulence`・`CarveBreakup`・`TurbulenceScale`・`TurbulenceSpeed` の保存キーを足した。`SwirlTurbulence` と `CarveBreakup` を 0 にすると前と同じ見た目になる
- `SceneManager::IsTransitioning` を足した。シーンの切り替えを頼まれてから、暗転して明るくなりきるまで true を返す
- パスごとの GPU 時間を測る `GpuProfiler` を足した。タイムスタンプのクエリで測り、GPU が終えたフレームの値だけを読む。「全体のデバッグ情報・設定」の「GPU 時間」で、表と 1 フレームの推移のグラフを出す
  - `RenderPipeline` の各パスと、`PostEffectManager` の SSAO・ブルーム・被写界深度・ボリュームフォグ・合成を測る。自分のパスを測るときは `GpuProfileScope` で囲む (名前は文字列リテラル)
  - シーンの中も、地形・植物・木・不透明なモデル・草・空とデバッグ表示・半透明のものに分けて測る。`RenderEnvironment` に `gpuProfiler` を足し、`RendererManager::SetGpuProfiler` で渡す
  - `Engine::GetGpuProfiler`・`Engine::GetBufferViewer` を足した
- 描画の途中のバッファを見る `BufferViewer` を足した。「全体のデバッグ情報・設定」の「バッファビューアー」で開き、開いている間だけ変換する
  - 深度 (カメラからの距離に直す)・法線・シャドウマップ (カスケードを選ぶ)・ボリュームフォグのフロクセル (段階と奥行きを選び、rgb と a を切り替える) を見られる
  - 変換は `Debug/BufferView2D.CS`・`BufferViewArray.CS`・`BufferView3D.CS` で行う。ルートシグネチャ `BufferViewerCS` と、PSO の定義 `BufferView2DCS`・`BufferViewArrayCS`・`BufferView3DCS` を足した
  - `ShaderConstants.hlsli` に `BufferViewConstants` と `BUFFER_VIEW_MODE_*` を足した
  - `VolumetricFogPass` に、フロクセルを外から読むための `GetDebugFroxel`・`GetFroxelDepth` を足した
  - 体の跡 (インタラクションマップ) も見られる。値をそのまま出し、a は透明度にする。`WorldInteractionPass::GetWidth`・`GetHeight` と `BUFFER_VIEW_MODE_RAW` を足した
  - 同じ画像を出していた `WorldInteractionSystem` のウィンドウのプレビューを消した。設定の 2 つは残す
  - 画像はウィンドウの空いている所に比率を保って収める。横長のウィンドウでは設定を左、画像を右に並べる。画像にカーソルを乗せると、その辺りを拡大し、元のバッファでのピクセルの位置を出す
- カリングを止める機能を足した。止めている間は、止めた時のカメラでモデル・木・草・Foliage のカリングを続け、描くのは今のカメラで行う。デバッグカメラで動くと、描いている範囲を外から見られる。止めた視錐台は水色の線で出す
  - `RendererManager::SetCullingFrozen`・`IsCullingFrozen`・`GetCullingViewProjection`・`GetCullingCameraPosition` を足した
  - `FrameData` の `padding` を `cullingCameraPosition` にした。`frustumPlanes` と合わせて、カリングに使うカメラの値になる。`GlobalConstants::SetCullingView` で差し替える
  - `GrassCulling.CS`・`FoliageCulling.CS`・`TreeCulling.CS` の距離の判定を `cullingCameraPosition` で行うようにした。`TreeRenderer::SetCameraState` にはカリング用の行列を渡す
- 描画の統計を出す `RenderStatistics` を足した。「全体のデバッグ情報・設定」の「描画の統計」で、カリングを止める操作と一緒に出す
  - モデル・木・草・Foliage の、カリングの前と後の数。GPU でカリングするものは、間接描画の引数の `InstanceCount` を読み返して数える
  - シーンを描く間のパイプライン統計 (入力した三角形・クリップ後の三角形・頂点シェーダーとピクセルシェーダーの実行回数・1 ピクセルあたりのピクセルシェーダーの回数)
  - `RenderEnvironment` に `statistics` を足した。自分のレンダラーで数えるときは `AddCpuCount`・`CopyGpuCount` を呼ぶ
  - `ModelRenderer::GetCameraCandidateCount`・`GetCameraVisibleCount`・`Engine::GetRenderStatistics` を足した
  - スプライト・パーティクル・トレイル・線・モデルの描画枠の、今の数と上限と使っている割合も出す。8 割を超えると赤くする
  - 同じ数を出していた「全体のデバッグ情報・設定」の「描画リソース情報」と `DebugGuiManager::DrawInformationDisplays` を消した
- ログの一覧を ImGui で見られるようにした。「全体のデバッグ情報・設定」の「ログ」で開き、情報・警告・エラーの種類と文字で絞り込める。右クリックで 1 行をコピーする
  - `Logger` が直近 2000 件を覚える。別のスレッドから書かれても壊れないように排他する
  - `Logger::DrawGui` を足した
- 「全体のデバッグ情報・設定」を見やすくした。一番上に FPS・1 フレームの時間・GPU の時間を 1 行で出し、その下を「表示」「時間」「ツール」に分けた。チェックは名前の長さに合わせて横に並べ、入りきらなければ折り返す。乗せると説明が出る。タイムスケールは「時間」の欄に出し、細かい値は「時間の詳細」にまとめた
- Scene の右上に、FPS・1 フレームの時間・GPU の時間を重ねて出すようにした。「Scene に性能を出す」で消せる。`GpuProfiler::GetFrameMilliseconds` を足した

- `PropertyBinder` の一覧を `new` せず、普通の静的変数で持つようにした。終了時に一覧が先に壊れても、壊れたことを覚えておき、あとから消える `PropertyBinder` は一覧に触らない。終了時に解放されるようになった

- コメントの書き方をそろえた。ヘッダーで宣言の説明に使っているコメントを `///` にし、Doxygen のドキュメントに出るようにした。コメントに「。」を使わず、2 文は行を分ける。「初期化」「ゲッター」のような何をするかだけの見出しと、`/* */` でコメントアウトしたままのコードを消した。区切り線 (`// =====`) を消し、見出しは 1 行だけにした。動きは変わらない
  - `Docs/concepts/comments.md` を今の決まりに合わせた。ヘッダーの宣言の説明は `///` で書き、文の終わり方は変数なら名詞、関数なら「〜する」、理由なら常体にする

- 変数の名前を、略さない名前にそろえた。`cmdList` を `commandList` に、`pos`・`dir`・`rot`・`mat` などの略称と、長い関数の中の 1 文字の変数を、何の値か分かる名前にした。snake_case の変数を camelCase にした。決まりは `Docs/concepts/naming.md` に書いた

### 対応が必要
- 名前を変えた関数と型を直す
  - `SRVManager::GetSRVHandleCPU_ForCopying` → `GetCopySourceHandleCPU`。中身が同じだった `GetSRVHandleCPU_Visible` は消したので `GetSRVHandleCPU` を使う
  - `ShadowMap::GetSRVHandleCPU` → `GetCopySourceHandleCPU`、`PostEffectContext::GetCPUHandle` → `GetCopySourceHandleCPU` (どちらもコピー元のヒープの位置を返していた)
  - `TextureSheetAnimationModule` → `ParticleTextureModule`、`ParticleConfig::textureSheet` → `texture` (コマ送りはしていなかった)。JSON のキーは変わらない
  - `ShapeGenerator::SkyBoxGenerator` → `CreateSkyboxMesh`、`SkydomeGenerator` → `CreateSkydomeMesh`
  - `ParticleSystem::kConfigDirectoryPath_` → `static constexpr` の `kConfigDirectoryPath`
  - `WorldTransform::GetPrevWorldMatrix` → `GetPreviousWorldMatrix`
  - `Text`・`Sprite`・`AnimationModel`・`Terrain` の `Get〜Ptr` → `Get〜Pointer` (`GetColorPtr` → `GetColorPointer` など)
  - `RenderCameraState::eyePos` → `eyePosition`、`ModelSubmission::prevWorldMatrix` → `previousWorldMatrix`
  - `IPostEffect` → `PostEffectPass` (`IPostEffect.h` → `PostEffectPass.h`)。中身を持つ基底クラスで、インターフェースではないので `I` を外した
- `GlobalVariables` を `ParameterStore` に名前を変えた。役目が「どこからでも触れる変数」ではなく「調整値を持って JSON に保存する」なので、それに合わせた。ゲーム側の `GlobalVariables` と `#include "GlobalVariables.h"` を `ParameterStore` に置きかえ、保存した値のフォルダ `Assets/Data/GlobalVariables` を `Assets/Data/ParameterStore` に移す。JSON の中身とキーは変わらない
- `FogInteractionData::trailBaseHeight` を使っていたら消す
- `GrassFireConstants::windSpreadBias` を使っていたら消す
- `MaterialData` の `dissolvePadding0` を `enableWetness` と `wetnessPadding` に変えた。使っていたら直す
- シングルトンの `GetInstance()` をすべて参照を返す形にそろえた。`TimeManager`・`EnvironmentManager`・`GlobalVariables`・`AnimationManager` は `->` を `.` に直す (例: `TimeManager::GetInstance().GetDeltaTime()`)。ポインタの変数に入れているところは `&TimeManager::GetInstance()` にする
- `Logger::Instance()` と `DebugLayerManager::Instance()` は `GetInstance()` にした
- `LOG_DEBUG` を消した (既定で何も出ていなかった)。`LOG_INFO` を使う
- `Camera` の `SetViewMatrix`・`SetProjectionMatrix`・`SetViewProjectionMatrix`・`SetWorldRotationEuler`・`GetForward`・`GetFrustumPlanes`・`UpdateViewMatrix`・`UpdateProjectionMatrix` を消した。行列は `UpdateViewProjectionMatrix` でまとめて作り直す
- `TimeManager::Reset` と `ShakeEffect::IsJustFinished` を消した
- アセットのファイル名やフォルダ名に日本語などを使っていたら、英数字に変える
- シーンの登録を `GetSceneManager().RegisterScene<MainScene>(SceneName::Main);` の形に直す。`RegisterScene(std::make_unique<...>(...))` は使えなくなった。シーンは入るたびに作り直すので、シーンをまたいで残したい値はシーンの外に持たせる
- 自分で持つ子の GameObject に `AttachToManager(GetManager(), 0)` を呼んでいたら、`AttachAsChild(*this)` にする
- `Camera::GetWorldTransform()` は読むだけになった。書き換えると行列が古いまま残っていたので、カメラは `SetTranslation`・`SetRotation` などで動かす
- 名前を変えた・消した関数を直す
  - `Quaternion::QuaternionFromEuler` → `Quaternion::FromEuler`、`Quaternion::QuaternionToEuler` → `Quaternion::ToEuler`
  - `Math::MyMin`・`Math::MyMax`・`Math::Clamp` → `std::min`・`std::max`・`std::clamp`
  - `Math::CrossProduct(a, b)` → `a.Cross(b)`
  - `Matrix4x4::Transform(Vector3)` → `TransformPoint`。`TransformNormal` は消した (方向は `TransformVector` を使い、必要なら `Normalize` する)
  - `Vector4::Normalized` → `Vector4::Normalize`
- パーティクルの発生する形や、`Decompose` で取った回転の向きを、今までの逆向きに合わせて調整していたら調整し直す。`Quaternion::FromMatrix` に自分で作った行列を渡しているときは、上の 3 行に軸を入れる形にする
- ゲームのプロジェクトのインクルードのパスに、エンジンのフォルダ (`Engine\Core` など) を自分で足している場合は、`Engine\Source\Core` のように直す。`Engine.vcxitems` のパスだけを使っている場合は何もしなくてよい
- `CommandManager::GetFence`・`GetFenceEvent` と `RenderCoordinator::GetFence`・`GetFenceValue` を消した。フェンスは `CommandManager::Signal`・`WaitForFenceValue`・`GetLastSignaledFenceValue` を使う
- `LoadAnimationFile` は `std::optional<Animation>` を返すようにした
- `AnimationModel` をコピーできないようにした。中身の無かった引数 3 つの `Play(const Animation*, bool, float)` の宣言を消した
- `DebugGuiManager::Initialize` から使っていなかった `MaterialManager`・`TextureLoader`・`PostEffectManager` を、`Update` から使っていなかったカメラを外した
- `GraphicsDevice` の `CreateFactory`・`SelectAdapter`・`CreateDevice` を private にし、`EnableDebugLayer` は中身に合わせて `ConfigureInfoQueue` にした
- `CalculateValue` をヘッダーから外した。`AnimatedModelData` の使っていなかった `animationTime` と `localMatrix` を消した
- `Engine::GetMaterialManager()->CreateMaterial(device)` は `CreateMaterial(device)` にする (`#include "Material.h"`)。`RendererManager::Initialize` と `RenderEnvironment` から `MaterialManager` を外した
- `ParticleSystem::SpawnParticle` から使っていなかったモデルの引数 2 つを、`ShapeModule` から `sourceModelData` を消した
- `RenderCoordinator::Initialize` から `GraphicsDevice` と `SRVManager` を外した。使っていなかった getter (`GetOffscreenDepthSRVGPUHandle` など) を消した。深度の SRV は `DSVManager::GetDSVTextureSRVIndex` で取る
- `TextureLoader` の `UploadTex`・`LoadMultipleTextures`・`GetPendingUploadResources`、`SRVAllocator` の数を返す関数、`BufferManager::CreateMappedConstantBufferArrayPacked`、`GlobalConstants::GetFrameData`、`DSVManager::GetHeap`、`Mesh::GetVertexData`・`GetIndexResource`、`RenderPipeline::GetWorldInteractionSize`・`GetWorldInteractionPass`、`PostEffectManager::SetSceneDepthIndex` を消した
- 使われていなかった `Line` クラスを消した。線は `DebugDraw::DrawLine` を使う
- `Model` の `CopyMaterialsFrom`・`ShareModelDataFrom`・`UpdateUV`・`GetUVTransform`・`GetMaterialColorPtr`・`GetBlendMode` と `Sprite::GetUVRect` を消した。`ShareModelDataFrom` は同じ名前で作った Model には何もしていなかったので、呼んでいる所は消すだけでよい

## v1.3.0 (2026-11-30)

## v1.2.0 (2026-11-23)

## v1.1.0 (2026-11-13)

最初の版

### はじめ方
- `Template/` のテンプレートから始める。手順は `Docs/start/new-project.md`
- エンジンの更新は `UpdateEngine.ps1`。使い方は `README.md`
- 完成版のまとめ方は `Docs/guides/packaging.md`
