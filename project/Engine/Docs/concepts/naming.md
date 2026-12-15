# 名前の付け方

エンジンのコードに付ける名前の決まりです。ゲームのコードにも同じ付け方をすすめます。

名前は、使う範囲が広いほど長く、くわしくします。数行で使い終わる変数は短くてよく、クラスのメンバーや何十行も先で使う変数は、何を表すかが名前だけで分かるようにします。

## 書き方

| もの | 書き方 | 例 |
| :--- | :--- | :--- |
| クラス・構造体・関数 | PascalCase | `ParticleSystem`、`CreateSkyboxMesh` |
| ローカル変数・引数 | camelCase | `commandList`、`worldPosition` |
| メンバー変数 | camelCase と末尾の `_` | `currentFrameIndex_` |
| 定数 | `k` と PascalCase | `kMaxInstances` |
| bool | `is`・`has`・`was`・`should` などで始める。パーティクルの設定の `looping`・`playOnAwake` などは Unity の名前に合わせる | `isVisible_`、`hasTarget`、`shouldCompile` |

- 関数は「動詞 + 目的語」にする (`CreateSkyboxMesh`)。名詞だけ (`SkyBoxGenerator`) にしない
- 名前は中身と合わせる。中身を変えたら名前も変える
- 同じものには、どこでも同じ名前を使う (`commandList` と `cmdList` を混ぜない)
- bool を返す関数と設定する関数は `IsVisible`・`SetVisible` にする。`GetIsVisible`・`SetIsVisible` にしない
- メンバーは private にして末尾に `_` を付ける。public にして外から直接さわるなら、構造体にして `_` を付けない

## 略してよいもの

D3D・数学・ゲームを知っている人なら、このプロジェクトを知らなくても通じるものだけ略してよいです。

| 略してよいもの | 理由 |
| :--- | :--- |
| `hr` (HRESULT)、`srv`・`uav`・`rtv`・`dsv`・`cbv`・`pso` | D3D の言葉そのもの |
| `fov`、`uv`、`rgb`、`id`、`min`・`max` | 一般に通じる |
| ループの `i`・`j`・`k`、ラムダの引数 | 使う範囲が数行 |
| ベクトルの成分の `x`・`y`・`z`・`w`、補間の `t`、テクスチャ座標の `u`・`v` | 数式と同じ形の方が読みやすく、短い関数の中で使うとき |
| シェーダーと共有する構造体の名前 (`prevViewProj` など) | HLSL 側と名前を合わせる |

## 略さないもの

| 直すもの | 直したあと | 理由 |
| :--- | :--- | :--- |
| `pos`・`rot`・`dir`・`vel`・`dist`・`len`・`tex`・`cur`・`prev`・`cmd`・`ptr`・`val`・`idx`・`res`・`obj`・`str`・`msg` | `position`・`rotation`・`direction` など | 単語の途中の文字を抜いて縮めているだけ。関数名の中も同じ (`GetColorPtr` ではなく `GetColorPointer`) |
| `mat` | `matrix` か `material` | どちらの意味にも読める |
| 長い関数の中の `p`・`v`・`s`・`h`・`a`・`b` など | `point`・`terrainHeight` など | 何十行も先で使うと、何の値か追えない |
| `eased_t`・`sin_wave` | `easedProgress`・`sineWave` | このプロジェクトは camelCase |

迷ったら、その変数を使っている所だけを見て、何の値か分かるかで決めます。分からないなら略しません。
