# 3. 値をエディターで調整する

ボールの速さを、ゲームを動かしたままエディター画面で変えられるようにして、気に入った値を保存します。
数値をコードに直接書いて、変えるたびにビルドし直す必要がなくなります。

## PropertyBinder を使う

`FS::PropertyBinder` に変数を登録すると、次の 3 つがまとめてできるようになります。

- エディター画面で値を変える
- 値を JSON に保存する
- 起動したときに、保存した値を読み込む

`Ball.h` に PropertyBinder と、エディター画面に表示する `DebugGui()` を足します。

```cpp
#include "PropertyBinder.h"   // 追加

class Ball : public FS::GameObject
{
public:
    // ...
    void DebugGui() override;   // 追加

private:
    // ...
    std::unique_ptr<FS::PropertyBinder> binder_;   // 追加
};
```

`Ball.cpp` を次のように変えます。

```cpp
#include "Inspector.h"   // 追加

Ball::Ball(Engine* engine) : engine_(engine)
{
    model_ = std::make_unique<Model>(engine_, "sphere");
    model_->SetColor(Vector4{ 1.0f, 0.4f, 0.2f, 1.0f });

    // "Ball" は保存先の名前。Assets/Data/ParameterStore/Ball.json に保存される
    binder_ = std::make_unique<PropertyBinder>(engine_, "Ball");
}

void Ball::Initialize()
{
    GetTransform().translation_ = { 0.0f, 1.0f, 0.0f };

    // 保存した値があれば読み込み、なければ 6.0 から始める。
    // 後ろの 3 つは、ドラッグしたときの変化量・最小値・最大値
    binder_->Bind("MoveSpeed", &moveSpeed_, 6.0f, 0.1f, 0.0f, 50.0f);
}

void Ball::DebugGui()
{
    // 種類, アウトライナーに出す名前, 保存先, ゲーム画面のクリックで選ばれる物
    if (!Inspector::Begin("ゲーム", "ボール", binder_.get(), this))
    {
        return;
    }
    binder_->Draw("MoveSpeed", "移動の速さ");
    Inspector::End();
}
```

- `Bind` で「どの変数を、どのキー名で保存するか」を決める
- `Inspector::Begin` で、エディター画面の左のアウトライナーに「ボール」を出す。選ばれているときだけ `true` を返す
- `Draw` で、登録したものを右のインスペクターに出す。2 つ目の引数は画面に出す名前
- `DebugGui()` はエディター画面のときだけ呼ばれる。ゲーム画面 (F1) では呼ばれない

## 動かしてみる

1. 起動すると、左のアウトライナーの「ゲーム」の下に「ボール」が出る。クリックすると右のインスペクターに項目が出る
2. 「移動の速さ」をドラッグすると、ボールの速さがすぐ変わる。保存していない間は項目名の色が変わる
3. Ctrl+S を押す (インスペクターの「保存」でもよい)
4. ゲームを終了して起動し直しても、変えた速さのまま

:::{warning}
保存したキー名 (`"MoveSpeed"`) を後から変えると、保存した値は読まれなくなります。名前を変えるときは JSON のキーも一緒に書き換えてください。
:::

## 詳しく知りたいとき

- [パラメータの調整と保存](../guides/parameters.md): 色・回転・モデルの見た目・UI の位置の登録、保存の仕組み
