#pragma once
#include "GameObject.h"
#include "PropertyBinder.h"
#include "Sprite.h"
#include "Text.h"
#include "RepeatInput.h"

/// ポーズ中の項目を出して選ばせ、終了は確認してから返す
class PauseMenu : public FS::GameObject
{
public:
    enum class Item
    {
        Resume,
        ToggleEditor,
        ReturnToTitle,
        QuitGame,
    };

    PauseMenu(FS::Engine* engine);

    void Initialize() override;
    void Update() override;
    void Draw() override;
    void DebugGui() override;

    void SetCanOpen(bool canOpen) { canOpen_ = canOpen; }
    void SetCanReturnToTitle(bool canReturnToTitle) { canReturnToTitle_ = canReturnToTitle; }

    bool IsOpen() const { return isOpen_; }
    /// 決定された項目を受け取る
    std::optional<Item> TakeSelectedItem();

private:
    void Open();
    void Close();
    /// 上下の入力で選択を動かす
    void UpdateCursor(int verticalMove);
    /// 「本当に終了するか」の確認
    void UpdateQuitConfirm(int verticalMove);
    /// 押しっぱなしでも一定間隔で進むように、上下の入力を項目の移動量に変える
    int ReadVerticalMove(float deltaTime);
    /// 項目を縦に並べて描く
    void DrawItems(const std::vector<std::string>& labels, int cursorIndex, int highlightIndex);
    std::string GetLabel(Item item) const;

    FS::Engine* engine_ = nullptr;
    std::unique_ptr<FS::PropertyBinder> binder_;
    std::unique_ptr<FS::Sprite> overlay_;
    std::unique_ptr<FS::Sprite> cursorBand_;
    std::unique_ptr<FS::Text> headerText_;
    std::unique_ptr<FS::Text> itemText_;   
    std::unique_ptr<FS::Text> descriptionText_;
    std::unique_ptr<FS::Text> questionText_;

    bool canOpen_ = false;
    bool canReturnToTitle_ = false;
    bool isOpen_ = false;
    float openAmount_ = 0.0f;   
    std::vector<Item> items_;
    int cursorIndex_ = 0;
    std::optional<Item> selectedItem_;
    FS::RepeatInput upRepeat_;
    FS::RepeatInput downRepeat_;

    bool isConfirmingQuit_ = false;
    int quitConfirmIndex_ = 0;   

    // 調整する値
    float fadeTime_ = 0.15f;
    FS::Vector4 overlayColor_ = { 0.0f, 0.0f, 0.0f, 0.65f };
    float headerFontSize_ = 40.0f;
    float headerOffsetY_ = -120.0f;   
    float itemFontSize_ = 30.0f;
    float itemSpacing_ = 56.0f;
    FS::Vector2 cursorBandSize_ = { 460.0f, 48.0f };
    FS::Vector4 cursorBandColor_ = { 1.0f, 1.0f, 1.0f, 0.12f };
    FS::Vector4 selectedColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };
    FS::Vector4 unselectedColor_ = { 1.0f, 1.0f, 1.0f, 0.45f };
    FS::Vector4 editorColor_ = { 1.0f, 0.78f, 0.3f, 1.0f };   
    float descriptionFontSize_ = 20.0f;
    float descriptionOffsetY_ = 40.0f;   
};
