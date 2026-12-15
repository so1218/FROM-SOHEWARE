#pragma once

namespace FS
{

/// 壊れるときに、消し忘れたD3D12とDXGIのオブジェクトをVSの出力に出す
/// ほかのD3D12のオブジェクトより先に作り、後で消えるようにする
struct D3DResourceLeakChecker
{
    ~D3DResourceLeakChecker();

    D3DResourceLeakChecker();
    D3DResourceLeakChecker(const D3DResourceLeakChecker&) = delete;
    D3DResourceLeakChecker& operator=(const D3DResourceLeakChecker&) = delete;
};

}