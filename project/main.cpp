#include "pch.h"
#include "Game.h"
#include "DebugUtils.h"

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) 
{
#ifdef _DEBUG
    // game が全部解放した後に残ったリソースを出力に表示
    FS::D3DResourceLeakChecker leakCheck;
#endif
    Game game;
    game.Run();
	return 0;
}