#include "pch.h"
#include "AnimationLoader.h"
#include "DevError.h"

namespace FS
{

std::optional<Animation> LoadAnimationFile(const std::string& filePath)
{
	Assimp::Importer importer;
	const aiScene* scene = importer.ReadFile(filePath.c_str(), 0);
	if (!scene || !scene->mRootNode)
	{
		DevError::Report(std::format("アニメーションを読めなかった: {}\n{}", filePath, importer.GetErrorString()));
		return std::nullopt;
	}
	if (!scene->HasAnimations())
	{
		DevError::Report(std::format("ファイルにアニメーションが無いので、読まなかった: {}\nアニメーションを含めて書き出し直す", filePath));
		return std::nullopt;
	}

	Animation animation;// 今回作るアニメーション
	aiAnimation* animationAssimp = scene->mAnimations[0];// 最初のアニメーションだけ採用、複数対応は後々したい
	
	const double ticksPerSecond = (animationAssimp->mTicksPerSecond > 0.0) ? animationAssimp->mTicksPerSecond : 25.0;
	animation.duration = float(animationAssimp->mDuration / ticksPerSecond);// 時間の単位を秒に変換
	animation.rootNodeName = scene->mRootNode->mName.C_Str();

	// assimpでは個々のnodeのAnimationをchannelと呼んでいるのでchannelを回してNodeAnimationの情報を取ってくる
	for (uint32_t channelIndex = 0; channelIndex < animationAssimp->mNumChannels; ++channelIndex)
	{
		aiNodeAnim* nodeAnimationAssimp = animationAssimp->mChannels[channelIndex];
		NodeAnimation& nodeAnimation = animation.nodeAnimations[nodeAnimationAssimp->mNodeName.C_Str()];
		for (uint32_t keyIndex = 0; keyIndex < nodeAnimationAssimp->mNumPositionKeys; ++keyIndex)
		{
			aiVectorKey& keyAssimp = nodeAnimationAssimp->mPositionKeys[keyIndex];
			KeyframeVector3 keyframe;
			keyframe.time = float(keyAssimp.mTime / ticksPerSecond);// 秒に変換
			keyframe.value = { -keyAssimp.mValue.x,keyAssimp.mValue.y,keyAssimp.mValue.z };// 右手->左手
			nodeAnimation.translate.keyframes.push_back(keyframe);
		}
		for (uint32_t keyIndex = 0; keyIndex < nodeAnimationAssimp->mNumRotationKeys; ++keyIndex)
		{
			aiQuatKey& keyAssimp = nodeAnimationAssimp->mRotationKeys[keyIndex];
			KeyframeQuaternion keyframe;
			keyframe.time = float(keyAssimp.mTime / ticksPerSecond);// 秒に変換
			keyframe.value = { keyAssimp.mValue.x,-keyAssimp.mValue.y,-keyAssimp.mValue.z,keyAssimp.mValue.w };// 右手->左手
			nodeAnimation.rotate.keyframes.push_back(keyframe);
		}
		for (uint32_t keyIndex = 0; keyIndex < nodeAnimationAssimp->mNumScalingKeys; ++keyIndex)
		{
			aiVectorKey& keyAssimp = nodeAnimationAssimp->mScalingKeys[keyIndex];
			KeyframeVector3 keyframe;
			keyframe.time = float(keyAssimp.mTime / ticksPerSecond);// 秒に変換
			keyframe.value = { keyAssimp.mValue.x,keyAssimp.mValue.y,keyAssimp.mValue.z };// スケールは座標系によらないのでそのまま
			nodeAnimation.scale.keyframes.push_back(keyframe);
		}
	}

	return animation;
}

}