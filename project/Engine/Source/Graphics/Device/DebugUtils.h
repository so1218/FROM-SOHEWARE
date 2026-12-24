#pragma once

namespace FS
{

/// 壊れるときに、消し忘れたD3D12とDXGIのオブジェクトをVSの出力に出す
struct D3DResourceLeakChecker
{
    ~D3DResourceLeakChecker();

    D3DResourceLeakChecker();
    D3DResourceLeakChecker(const D3DResourceLeakChecker&) = delete;
    D3DResourceLeakChecker& operator=(const D3DResourceLeakChecker&) = delete;
};

}
