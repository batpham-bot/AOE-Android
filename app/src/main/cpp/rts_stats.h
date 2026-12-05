#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <algorithm>

namespace aoe::rts {
// Cumulative measured actions, not estimates derived from current stock.
// In particular, refunds and trading receipts never masquerade as gathering.
enum class Stat : unsigned {
    Delivered=0, TradeIn=4, Paid=8, Refunded=12,
    Trained=16, Lost, Defeated, Built, StructuresLost, StructuresDestroyed,
    Damage, ResearchDone, Count
};
inline constexpr unsigned statCount=static_cast<unsigned>(Stat::Count);
inline constexpr std::uint64_t statMax=1000000000000000ull;
struct Statistics {
    std::array<std::uint64_t,statCount> values{};
    std::uint64_t get(Stat key,unsigned offset=0)const{
        const auto i=static_cast<unsigned>(key)+offset;
        return i<values.size()?values[i]:0;
    }
    void add(Stat key,std::uint64_t amount=1,unsigned offset=0){
        const auto i=static_cast<unsigned>(key)+offset;
        if(i<values.size()){
            auto& v=values[i];v+=std::min(amount,statMax-v);
        }
    }
};
enum class Speed : unsigned { Half, Normal, Double };
inline constexpr unsigned speedCount=3;
inline constexpr unsigned speedFactor(Speed speed){
    return speed==Speed::Half?1u:speed==Speed::Double?4u:2u;
}
inline constexpr const char* speedName(Speed speed){
    return speed==Speed::Half?"0,5×":speed==Speed::Double?"2×":"1×";
}
inline constexpr Speed nextSpeed(Speed speed){
    return speed==Speed::Half?Speed::Normal:speed==Speed::Normal?Speed::Double:Speed::Half;
}
} // namespace aoe::rts
