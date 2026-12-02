#pragma once

namespace FS
{

enum BlendMode
{
	kBlendModeNone,   // ブレンドなし
	kBlendModeNormal, // 通常αブレンド
	kBlendModeAdd,    // 加算
	kBlendModeSubtract,  // 減算
	kBlendModeMultiply,  // 乗算
	kBlendModeScreen,    // スクリーン
	kBlendModeExclusion, // 除外

	// 利用してはいけない
	kCountOfBlendMode,
};

}


