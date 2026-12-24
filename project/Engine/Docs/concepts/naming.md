# 名前の付け方

エンジンのコードとアセットは、この付け方で名前を付けています。ゲームのコードとアセットをどう名付けるかは自由で、合わせる必要はありません。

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

## 定数の置き場所

エンジンのコードでは、定数の置き場所を使う場所で決めています。

- `.cpp` の中だけで使う定数は、`.cpp` の無名 namespace に置く
- ヘッダーの中で使う定数 (配列の大きさなど) や、クラスの外から使わせる定数は、クラスの `static constexpr` にする

```cpp
// PlayerAmmoDisplay.cpp
namespace
{

constexpr float kAmmoIconAspect = 160.0f / 256.0f;

}
```

`.cpp` の中だけで使う値をヘッダーに書くと、使う人に関係のない値まで見せることになり、値を変えるたびにそのヘッダーを読むファイルがすべてビルドし直しになります。無名 namespace の名前はその `.cpp` の外から見えないので、ほかのファイルの同じ名前ともぶつかりません。

## アセットの名前

`Assets/` に置くテクスチャ・音・モデルなどのファイル名は、コードから文字列でそのまま使います (`SetTexture("money_coin")`)。付け方がそろっていないと書き間違えやすいので、次のように付けます。

| 決まり | 例 |
| :--- | :--- |
| 小文字の英数字と `_` だけを使う | `coin_collect`、`health_gauge` |
| 大まかなものから細かいものの順に並べる | `zombie_roar`、`player_damaged`、`ui_confirm` |
| 番号は 2 桁にする | `bark_01_albedo`、`height_map_01` |
| テクスチャは、何に使う画像かを最後に付ける | `_albedo` (色)、`_normal` (法線)、`_roughness` (ラフネス) |

- 大文字を使わないのは、テクスチャの名前が大文字と小文字を区別しないため。`Coin` と `coin` が同じ画像になり、どちらで書いたか分からなくなる
- `T_`・`SE_` のような種類を表す頭は付けない。種類は置くフォルダで決まり、種類が違えば同じ名前でもぶつからない
- 法線マップでない画像の名前を `_n`・`_normal` で終えない。決まったフォルダの外に置くと、法線マップとして読まれる
- 外から入れた素材パックの名前は、この決まりに合っていればそのまま使う (`circle_01`、`keyboard_space`)
- フォントのファイル名は、配られたときの名前のまま使う (`NotoSansJP-Bold.ttf`)。コードからはファイル名ではなく `FontList.csv` の Name で使うので、書き間違えることがない

| 直すもの | 直したあと | 理由 |
| :--- | :--- | :--- |
| `coinCollect`、`missionStart` | `coin_collect`、`mission_start` | 大文字が入っている |
| `bark1_baseColor`、`woodStick_normal01` | `bark_01_albedo`、`wood_stick_01_normal` | 番号と用途の書き方がそろっていない |
| `heightMap1`、`oakTree1` | `height_map_01`、`oak_tree_01` | 大文字が入っていて、番号が 1 桁 |
