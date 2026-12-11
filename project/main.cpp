#include "pch.h"
#include "Game.h"
#include "DebugUtils.h"

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) 
{
#ifdef _DEBUG
    FS::D3DResourceLeakChecker leakCheck;
#endif
    Game game;
    game.Run();
	return 0;
}