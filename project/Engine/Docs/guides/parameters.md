# パラメータの調整と保存

`FS::PropertyBinder` に変数を登録すると、エディター画面で値を変えられるようになり、JSON への保存と起動時の読み込みも自動で行われます。
「速さ」「色」「UI の位置」のように、遊びながら決めたい値はすべてこれで管理します。

## 基本の使い方

使い方は「作る → 登録する → 表示する」の 3 つです。

```cpp
// 1. 作る (コンストラクタで)。"Player" が保存先の名前になる
binder_ = std::make_unique<PropertyBinder>(engine_, "Player");

// 2. 登録する (Initialize で)。保存した値があれば読み込み、なければ既定値を使う
binder_->Bind("MoveSpeed", &moveSpeed_, 6.0f);

// 3. 表示する (DebugGui で)
void Player::DebugGui()
{
    if (!Inspector::Begin("キャラクター", "プレイヤー", binder_.get(), this))
    {
        return;
    }
    binder_->Draw("MoveSpeed", "移動の速さ");
    Inspector::End();
}
```

値はエディター画面で変えた瞬間に反映されます。保存は Ctrl+S (全部) かインスペクターの「保存」(選んでいる物だけ) で行い、`Assets/Data/ParameterStore/<保存先の名前>.json` に書かれます。
保存していない値は項目名の色が変わり、Ctrl+Z で元に戻せます。画面に出す名前の付け方は [エディター画面](editor.md) の「項目名の付け方」を見てください。

## 値を元に戻す

`Draw` で出した項目を右クリックすると、元に戻すメニューが出ます。エディターを起動し直さなくても戻せます。

- **最後に保存した値に戻す**: JSON に保存されている値に戻す。いじってみたけれど前のほうが良かったときに使う
- **初期値に戻す**: `Bind` に渡した初期値に戻す。保存した値ごとおかしくなったときに使う
- **戻す前の値に戻す**: 上の 2 つで戻したあと、戻す前の値に戻す。間違えて戻したときに使う

押し間違えないよう、それぞれ戻した先の値が右に出ます。今と同じ値のときは押せません。戻してもファイルには書かれないので、保存するまでは何度でもやり直せます。戻したときは、値を変えたときと同じく `Bind` に渡した変わったときの処理も呼ばれます。

まとめて戻すときは、上のメニューの「ファイル」か「保存データ」ウィンドウを使います。

- **すべてを最後に保存した値に戻す**: 一番上のボタンと、メニューの「ファイル」→「保存した値にすべて戻す」。全部の保存先をまとめて戻し、パーティクルエディターで変えたプリセットもファイルの中身に戻す (パーティクルエディターで Ctrl+Z を押すと取り消せる)
- **最後に保存した値に戻す**: 保存先 (グループ) ごとの「保存」の横のボタン。そのグループと、その下の階層だけを戻す

押すと、戻る項目と「今の値 → 戻る値」の一覧が出るので、確かめてから「戻す」を押します。最初は「やめる」が選ばれているので、Enter を押しても戻りません。戻したあとは「まとめて戻したのを取り消す」で取り消せます。

## 登録できるもの

| 登録の関数 | 対象 | 画面での見た目 |
| :--- | :--- | :--- |
| `Bind(key, &value, 既定値, 変化量, 最小, 最大)` | `int` `float` `bool` `Vector2` `Vector3` `Vector4` | ドラッグで数値を変える欄 (bool はチェックボックス) |
| `BindColor(key, &color, 既定値)` | `Vector3` `Vector4` `uint32_t` | 色の選択 |
| `BindRotation(key, &quaternion)` | `Quaternion` | X・Y・Z の回転角 (ラジアン) で編集・保存する。保存した値がなければ今の回転のまま |
| `BindCombo(key, &index, 既定値, "A\0B\0C\0")` | `int` | 選択肢から選ぶ |
| `BindString(key, 既定値, 変わったときの処理)` | 文字列 | 入力欄 |
| `BindTexture(key, 初期値, 変わったときの処理)` | テクスチャ名 | 読み込み済みのテクスチャから選ぶ |
| `BindModel(group, model)` | `Model` | 位置・色・テクスチャ・マテリアルをまとめて (`DrawModel` で表示) |
| `BindAnimationModel(group, model)` | `AnimationModel` | 同上 (`DrawAnimationModel` で表示) |
| `BindSprite(group, sprite)` | `Sprite` | 位置・大きさ・画像・色をまとめて (`DrawSprite` で表示) |
| `BindTextElement(group, text)` | `Text` | 文字・フォント・位置・色をまとめて (`DrawTextElement` で表示) |

変化量・最小・最大は省略できます。最小と最大を両方 0 にすると、範囲の制限なしになります。

```cpp
binder_->Bind("JumpPower", &jumpPower_, 10.0f, 0.1f, 0.0f, 50.0f);
binder_->BindColor("LightColor", &lightColor_, { 1.0f, 0.6f, 0.3f, 1.0f });
binder_->BindModel("Body", model_.get());
binder_->BindSprite("HpGauge", hpGauge_.get());

// 表示は登録したキーで
binder_->Draw("JumpPower", "ジャンプの強さ");
binder_->DrawModel("Body", "体のモデル");
binder_->DrawSprite("HpGauge", "HP ゲージ");
```

登録した順にすべて出したいときは `binder_->DrawAll()` も使えます。

## 値が変わったときに処理をする

`float` と `Vector3` の `Bind` には、値が変わったときに呼ぶ関数を渡せます。行列の作り直しなど、値を変えただけでは反映されないものに使います。

```cpp
binder_->Bind("Fov", &fov_, 0.45f, 0.01f, 0.1f, 3.0f, [this]() { RebuildProjection(); });
```

## 保存先を階層にする

保存先の名前を複数渡すと、1 つの JSON の中で階層に分けて保存されます。同じ種類のものがたくさんあるときに使います。

```cpp
// Coins.json の中の "Coin_3" に保存される
binder_ = std::make_unique<PropertyBinder>(engine_, "Coins", "Coin_3");
```

## シーンごとの設定

各シーンは、シーン名で保存する `binder_` を最初から持っています。カメラ・ライト・ポストエフェクトの設定はここに保存され、アウトライナーの「シーンのカメラ」「ライトと影」「ポストエフェクト」で調整できます。
シーンだけで使う値も、ここに登録できます。

```cpp
void GameScene::OnInitialize()
{
    binder_->Bind("TimeLimit", &timeLimit_, 300.0f, 1.0f, 1.0f, 3600.0f);
}
```

## つまずきやすい点

- **キー名を変えると、保存した値が読まれなくなる。** 名前を変えるときは、`Assets/Data/ParameterStore/` の JSON のキーも一緒に書き換える
- **`Draw` するキーは `Bind` 済みでなければならない。** 綴りを間違えると「開発用のエラー」ウィンドウに、間違えたキーと場所が出る
- **保存しないと消える。** 調整した値は「すべての変更を保存」を押すまでファイルに書かれない
- **単位を書いておく。** `Draw` の 2 つ目の引数に「(秒)」「(ラジアン)」などを入れておくと、調整する人が迷わない
