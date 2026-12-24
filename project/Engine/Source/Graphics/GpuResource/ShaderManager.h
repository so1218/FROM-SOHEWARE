#pragma once
#include "StringUtils.h"

namespace FS
{

namespace fs = std::filesystem;

/// シェーダーをDXCでコンパイルし、ファイルとメモリにキャッシュする
class ShaderManager
{
public:
    void Initialize();

    /// コンパイルできず、前回のキャッシュもないときはnullptrを返す
    IDxcBlob* GetShader(const std::wstring& relativePath, const wchar_t* profile);

private:
    /// .csoが元より新しければ読み、古ければコンパイルして保存する
    Microsoft::WRL::ComPtr<IDxcBlob> CompileShader(const std::wstring& filePath, const wchar_t* profile);

    Microsoft::WRL::ComPtr<IDxcUtils> dxcUtils_;
    Microsoft::WRL::ComPtr<IDxcCompiler3> dxcCompiler_;
    Microsoft::WRL::ComPtr<IDxcIncludeHandler> includeHandler_;

    /// キーにprofileを含めないので、同じファイルを別のprofileで頼むと先に作ったものが返る
    std::unordered_map<std::wstring, Microsoft::WRL::ComPtr<IDxcBlob>> shaderCache_;
    /// 共通のヘッダー(.hlsli)のうち、一番新しく書き換えた時刻
    fs::file_time_type latestIncludeWriteTime_{};
};

}
