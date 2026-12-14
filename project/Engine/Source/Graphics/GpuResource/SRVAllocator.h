#pragma once

namespace FS
{

class SRVAllocator
{
public:
    explicit SRVAllocator(uint32_t maxDescriptors)
    {
        // index 0 はImGui用に予約
        for (uint32_t i = 1; i < maxDescriptors; ++i)
        {
            freeIndices_.push(i);
        }
    }

    /// 空きが無いときは nullopt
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

    void Free(uint32_t index) 
    {
        if (index == 0) return; // ImGui予約スロット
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