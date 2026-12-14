#include "pch.h"
#include "TextureLoader.h"
#include "StringUtils.h"
#include "BufferManager.h"
#include "SRVManager.h"
#include "Logger.h"

namespace FS
{

namespace
{
// 変換の決まりを変えたら書き換える
const std::filesystem::path kTextureSettingsPath = "Cache/TextureSettings.txt";
const std::string kTextureSettings = "ColorSpaceByType 1";

// 色として見るものは sRGB、法線・ノイズ・トゥーンランプのように値として使うものはリニア
bool IsSRGBType(TextureType type)
{
    switch (type)
    {
    case TextureType::Normal:
    case TextureType::Noise:
    case TextureType::Toon:
        return false;
    default:
        return true;
    }
}

// 種類に合わせて、フォーマットだけを sRGB かリニアに付け替える
void ApplyColorSpace(DirectX::ScratchImage& image, TextureType type)
{
    const DXGI_FORMAT format = image.GetMetadata().format;
    image.OverrideFormat(IsSRGBType(type) ? DirectX::MakeSRGB(format) : DirectX::MakeLinear(format));
}
}

TextureLoader::TextureLoader() {};

TextureLoader::~TextureLoader()
{
}

void TextureLoader::Initialize(ID3D12Device* device, ID3D12GraphicsCommandList* commandList, SRVManager* srvManager)
{
    device_ = device;
    commandList_ = commandList;
    srvManager_ = srvManager;

#ifdef ENABLE_DEV_TOOLS
    // DDS は元の画像より新しければ使い回すので、変換の決まりを変えただけでは作り直されない
    // 決まりが違うキャッシュは消す
    std::string savedSettings;
    if (std::ifstream settingsFile(kTextureSettingsPath); settingsFile)
    {
        std::getline(settingsFile, savedSettings);
    }
    if (savedSettings != kTextureSettings)
    {
        std::error_code errorCode;
        std::filesystem::remove_all("Cache/Textures", errorCode);
        std::filesystem::remove_all("Cache/EngineTextures", errorCode);
        std::filesystem::create_directories(kTextureSettingsPath.parent_path(), errorCode);
        std::ofstream newSettingsFile(kTextureSettingsPath);
        newSettingsFile << kTextureSettings;
    }
#endif
}

bool TextureLoader::ConvertAndSaveToDDS(
    const std::string& srcPath,
    const std::string& dstDdsPath,
    TextureType type)
{
    std::wstring srcPathW = StringUtils::ConvertString(srcPath);
    std::wstring dstPathW = StringUtils::ConvertString(dstDdsPath);

    DirectX::ScratchImage srcImage{};
    HRESULT hr = E_FAIL;

    // WICロード (WIC_FLAGS_NONE に変更して読み込み失敗を防止)
    hr = DirectX::LoadFromWICFile(srcPathW.c_str(), DirectX::WIC_FLAGS_NONE, nullptr, srcImage);
    if (FAILED(hr)) return false;

    ApplyColorSpace(srcImage, type);

    // ミップマップ生成
    DirectX::ScratchImage mipImages{};
    bool isSRGB = DirectX::IsSRGB(srcImage.GetMetadata().format);
    DirectX::TEX_FILTER_FLAGS filterFlags = isSRGB ? DirectX::TEX_FILTER_SRGB : DirectX::TEX_FILTER_DEFAULT;

    if (!DirectX::IsCompressed(srcImage.GetMetadata().format) && srcImage.GetMetadata().mipLevels == 1)
    {
        hr = DirectX::GenerateMipMaps(
            srcImage.GetImages(), srcImage.GetImageCount(), srcImage.GetMetadata(),
            filterFlags, 0, mipImages
        );
        if (FAILED(hr))
        {
            mipImages = std::move(srcImage);
        }
    }
    else
    {
        mipImages = std::move(srcImage);
    }

    // BCn 圧縮
    // BC7 (最も高品質な圧縮)
    const DXGI_FORMAT compressFormat = isSRGB ? DXGI_FORMAT_BC7_UNORM_SRGB : DXGI_FORMAT_BC7_UNORM;
    DirectX::ScratchImage compressedImage{};

    if (!DirectX::IsCompressed(mipImages.GetMetadata().format))
    {
        // TEX_COMPRESS_BC7_QUICK を付与して CPU 圧縮を爆速化
        DirectX::TEX_COMPRESS_FLAGS compressFlags = DirectX::TEX_COMPRESS_PARALLEL;

        if (compressFormat == DXGI_FORMAT_BC7_UNORM || compressFormat == DXGI_FORMAT_BC7_UNORM_SRGB)
        {
            compressFlags |= DirectX::TEX_COMPRESS_BC7_QUICK;
        }

        hr = DirectX::Compress(
            mipImages.GetImages(),
            mipImages.GetImageCount(),
            mipImages.GetMetadata(),
            compressFormat,
            compressFlags,
            DirectX::TEX_THRESHOLD_DEFAULT,
            compressedImage
        );

        if (SUCCEEDED(hr))
        {
            mipImages = std::move(compressedImage);
        }
    }

    // DDS ファイルとして保存
    hr = DirectX::SaveToDDSFile(
        mipImages.GetImages(), mipImages.GetImageCount(), mipImages.GetMetadata(),
        DirectX::DDS_FLAGS_NONE, dstPathW.c_str()
    );

    return SUCCEEDED(hr);
}

uint32_t TextureLoader::LoadWithAutoDDS(const std::string& filePath, TextureType type)
{
    auto it = textureCache_.find(filePath);
    if (it != textureCache_.end()) return it->second;

    std::filesystem::path srcPath(filePath);
    std::string finalLoadPath = filePath;

    // PNG / JPG / TGA などの非DDSファイルの場合
    if (srcPath.extension() != ".dds")
    {
        // 元のフォルダの構成のまま Cache に置く
        // エンジンのテクスチャは Cache/EngineTextures に分ける
        const std::filesystem::path engineRelativePath = std::filesystem::relative(srcPath, "Engine/Assets/Textures");
        const bool isEngineTexture = !engineRelativePath.empty() && *engineRelativePath.begin() != "..";
        std::filesystem::path ddsPath = isEngineTexture
            ? "Cache/EngineTextures" / engineRelativePath
            : "Cache/Textures" / std::filesystem::relative(srcPath, "Assets/Textures");
        ddsPath.replace_extension(".dds");

        // 出力先のサブフォルダが存在しない場合は自動作成
        std::filesystem::create_directories(ddsPath.parent_path());

        bool needConvert = true;

        // キャッシュDDSが存在し、かつ元の画像より新しい場合は変換不要
        if (std::filesystem::exists(ddsPath) && std::filesystem::exists(srcPath))
        {
            auto srcTime = std::filesystem::last_write_time(srcPath);
            auto ddsTime = std::filesystem::last_write_time(ddsPath);

            if (ddsTime >= srcTime)
            {
                needConvert = false; // 既存キャッシュが最新
            }
        }

        if (needConvert)
        {
            LOG_INFO("DDS に変換して保存する: {}", ddsPath.string());
            if (ConvertAndSaveToDDS(filePath, ddsPath.string(), type))
            {
                finalLoadPath = ddsPath.string();
            }
        }
        else
        {
            finalLoadPath = ddsPath.string();
        }
    }

    DirectX::ScratchImage mipImages = LoadTexture(finalLoadPath);
    // DDS に変換できずに元の画像を読んだときも、種類に合わせる
    if (std::filesystem::path(finalLoadPath).extension() != ".dds")
    {
        ApplyColorSpace(mipImages, type);
    }
    TextureResources texResources = UploadTexture(mipImages);

    textureCache_[filePath] = texResources.srvIndex;
    return texResources.srvIndex;
}

DirectX::ScratchImage TextureLoader::LoadTexture(const std::string& filePath)
{
    DirectX::ScratchImage image{};
    std::wstring filePathW = StringUtils::ConvertString(filePath);
    HRESULT hr = E_FAIL;

    // DDSファイル優先（高速パス）
    if (filePathW.ends_with(L".dds"))
    {
        hr = DirectX::LoadFromDDSFile(filePathW.c_str(), DirectX::DDS_FLAGS_NONE, nullptr, image);
    }
    else
    {
        // 開発・エディタ用のフォールバック（WICロード）
        hr = DirectX::LoadFromWICFile(filePathW.c_str(), DirectX::WIC_FLAGS_FORCE_SRGB, nullptr, image);

        // 開発用：ミップマップが含まれていない場合は生成
        if (SUCCEEDED(hr) && image.GetMetadata().mipLevels == 1 && !DirectX::IsCompressed(image.GetMetadata().format))
        {
            DirectX::ScratchImage mipImages{};
            if (SUCCEEDED(DirectX::GenerateMipMaps(image.GetImages(), image.GetImageCount(), image.GetMetadata(), DirectX::TEX_FILTER_SRGB, 0, mipImages)))
            {
                image = std::move(mipImages);
            }
        }
    }

    assert(SUCCEEDED(hr) && "Failed to load texture file.");
    return image;
}

Microsoft::WRL::ComPtr<ID3D12Resource> TextureLoader::CreateTextureResource(ID3D12Device* device, const DirectX::TexMetadata& metadata)
{
    // metadataを基にResourceの設定
    D3D12_RESOURCE_DESC resourceDesc{};
    resourceDesc.Width = uint32_t(metadata.width);// Textureの幅
    resourceDesc.Height = uint32_t(metadata.height);// Textureの高さ
    resourceDesc.MipLevels = uint16_t(metadata.mipLevels);// mipmapの数
    resourceDesc.DepthOrArraySize = uint16_t(metadata.arraySize);// 奥行き or 配列Textureの配列数
    resourceDesc.Format = metadata.format;// TextureのFormat
    resourceDesc.SampleDesc.Count = 1;// サンプリングカウント、1固定
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION(metadata.dimension);// Textureの次元数、普段使っているのは2次元

    // 利用するHeapの設定
    D3D12_HEAP_PROPERTIES heapProperties{};
    heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;// 細かい設定を行う
    heapProperties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;// 無効
    heapProperties.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;// 無効

    // Resourceの生成
    Microsoft::WRL::ComPtr <ID3D12Resource> resource = nullptr;
    HRESULT hr = device->CreateCommittedResource(
        &heapProperties,// Heapの設定
        D3D12_HEAP_FLAG_NONE,//Heapの特殊な設定
        &resourceDesc,// Resourceの設定
        D3D12_RESOURCE_STATE_COPY_DEST,// データ転送される設定
        nullptr,// 使わないのでnullptr
        IID_PPV_ARGS(&resource));// 作成するResourceポインタへのポインタ
    assert(SUCCEEDED(hr));
    resource->SetName(L"TextureResource");

    return resource;
}

[[nodiscard]]
Microsoft::WRL::ComPtr<ID3D12Resource> TextureLoader::UploadTextureData(
    ID3D12Resource* texture,
    const DirectX::ScratchImage& mipImages,
    ID3D12Device* device,
    ID3D12GraphicsCommandList* commandList)
{
    std::vector<D3D12_SUBRESOURCE_DATA> subresources;
    DirectX::PrepareUpload(device, mipImages.GetImages(), mipImages.GetImageCount(), mipImages.GetMetadata(), subresources);

    uint64_t intermediateSize = GetRequiredIntermediateSize(texture, 0, uint32_t(subresources.size()));

    Microsoft::WRL::ComPtr<ID3D12Resource> intermediateResource = BufferManager::CreateBufferResource(device, intermediateSize);
    intermediateResource->SetName(L"TextureUploadIntermediate");

    UpdateSubresources(commandList, texture, intermediateResource.Get(), 0, 0, uint32_t(subresources.size()), subresources.data());

    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    barrier.Transition.pResource = texture;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_GENERIC_READ;
    commandList->ResourceBarrier(1, &barrier);

    return intermediateResource;
}

TextureLoader::TextureResources TextureLoader::UploadTexture(DirectX::ScratchImage& mipImages)
{
    TextureResources result;

    result.metadata = mipImages.GetMetadata();
    result.texture = CreateTextureResource(device_, result.metadata);

    // 中間バッファを作成してデータを転送
    Microsoft::WRL::ComPtr<ID3D12Resource> intermediate = UploadTextureData(result.texture.Get(), mipImages, device_, commandList_);

    // SRVの作成
    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = result.metadata.format;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;

    if (result.metadata.IsCubemap())
    {
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
        srvDesc.TextureCube.MipLevels = uint32_t(result.metadata.mipLevels);
    }
    else
    {
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvDesc.Texture2D.MipLevels = uint32_t(result.metadata.mipLevels);
    }

    result.srvIndex = srvManager_->CreateSRV(result.texture.Get(), srvDesc);

    // 中間バッファは GPU がコピーし終わるまで要る
    result.intermediate = intermediate;
    newUploads_.push_back(result);

    // ずっと持つ方には中間バッファを入れない
    result.intermediate.Reset();
    loadedTextures_.push_back(result);

    return result;
}

void TextureLoader::RegisterPendingUpload(Microsoft::WRL::ComPtr<ID3D12Resource> intermediate, uint64_t fenceValue)
{
    pendingUploadResources_.push_back({ intermediate, fenceValue });
}

void TextureLoader::CleanupCompletedUploads(uint64_t completedFenceValue)
{
    auto it = pendingUploadResources_.begin();
    while (it != pendingUploadResources_.end()) {
        if (it->fenceValue <= completedFenceValue) {
            it = pendingUploadResources_.erase(it);
        }
        else {
            ++it;
        }
    }
}

uint32_t TextureLoader::Load(const std::string& filePath)
{
    // キャッシュを検索(すでに同じパスのテクスチャがロードされているか)
    auto it = textureCache_.find(filePath);
    if (it != textureCache_.end())
    {
        // 既にロード済みなら、保存されているSRVインデックスをそのまま返す
        return it->second;
    }

    // まだロードされていなければ、画像を読み込む 
    DirectX::ScratchImage mipImages = LoadTexture(filePath);

    // GPUへアップロード＆SRV作成 
    TextureResources texResources = UploadTexture(mipImages);

    // 次回のためにキャッシュに登録
    textureCache_[filePath] = texResources.srvIndex;

    // SRVインデックスを返す
    return texResources.srvIndex;
}

uint32_t TextureLoader::LoadFromImage(const std::string& cacheKey, DirectX::ScratchImage& image)
{
    auto cachedTexture = textureCache_.find(cacheKey);
    if (cachedTexture != textureCache_.end())
    {
        return cachedTexture->second;
    }

    TextureResources textureResources = UploadTexture(image);
    textureCache_[cacheKey] = textureResources.srvIndex;
    return textureResources.srvIndex;
}

void TextureLoader::OnFrameEnd(uint64_t submittedFenceValue, uint64_t completedFenceValue)
{
    for (auto& textureResource : newUploads_)
    {
        RegisterPendingUpload(textureResource.intermediate, submittedFenceValue);
    }
    newUploads_.clear();
    CleanupCompletedUploads(completedFenceValue);
}

}