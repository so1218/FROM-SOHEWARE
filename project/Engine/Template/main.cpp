#include "pch.h"
#include "Game.h"
#include "DebugUtils.h"

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
#ifdef _DEBUG
    // gameより先に作り、gameが消えたあとに消し忘れを調べる
    FS::D3DResourceLeakChecker leakCheck;
#endif
    Game game;
    game.Run();
    return 0;
}
