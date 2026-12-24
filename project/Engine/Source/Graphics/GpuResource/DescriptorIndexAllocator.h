#pragma once

namespace FS
{

/// ヒープの番号を空きの列から配り、返されたら列に戻す
class DescriptorIndexAllocator
{
public:
    explicit DescriptorIndexAllocator(uint32_t maxDescriptors)
    {
        // 0はImGuiが使うので配らない
        for (uint32_t i = 1; i < maxDescriptors; ++i)
        {
            freeIndices_.push(i);
        }
    }

    /// 空きが無いときはnullopt
    std::optional<uint32_t> Allocate()
    {
        if (freeIndices_.empty())
        {
            return std::nullopt;
        }
        uint32_t index = freeIndices_.front();
        freeIndices_.pop();
        usedIndices_.insert(index);
        return index;
    }

    /// 配っていない番号は無視する
    void Free(uint32_t index)
    {
        if (index == 0) return;
        if (usedIndices_.erase(index) > 0)
        {
            freeIndices_.push(index);
        }
    }

private:
    std::queue<uint32_t> freeIndices_;
    std::unordered_set<uint32_t> usedIndices_;
};

}
