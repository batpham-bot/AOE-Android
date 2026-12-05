#pragma once
#include "vietnamese_font_data.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <iterator>
#include <string_view>
#include <vector>

namespace aoe::vi {
inline constexpr auto missing=std::uint32_t(0xfffd);
inline std::vector<std::uint32_t> decode(std::string_view s){
    std::vector<std::uint32_t> out;
    for(std::size_t i=0;i<s.size();){
        const auto first=static_cast<unsigned char>(s[i++]);
        if(first<128){out.push_back(first);continue;}
        unsigned count=first>=0xc2&&first<=0xdf?1:first>=0xe0&&first<=0xef?2:first>=0xf0&&first<=0xf4?3:0;
        if(!count||i+count>s.size()){out.push_back(missing);continue;}
        std::uint32_t value=first&((1u<<(6-count))-1);
        unsigned j=0;
        for(;j<count;++j){
            const unsigned byte=static_cast<unsigned char>(s[i+j]);
            if((byte&0xc0)!=0x80)break;
            value=(value<<6)|(byte&0x3f);
        }
        if(j!=count){out.push_back(missing);continue;}
        i+=count;
        const unsigned minimum=count==1?0x80:count==2?0x800:0x10000;
        out.push_back(value<minimum||value>0x10ffff||(value>=0xd800&&value<=0xdfff)?missing:value);
    }
    // Canonical decompositions are pairwise composed; this handles the common
    // decomposed Vietnamese shape + tone combinations.
    std::vector<std::uint32_t> composed;
    for(auto cp:out){
        bool found=false;
        if(!composed.empty()&&cp>=0x300&&cp<=0x36f){
            for(const auto& p:font_data::compositions)if(p.first==composed.back()&&p.second==cp){
                composed.back()=p.result;found=true;break;
            }
            // In canonical ordering dot-below can precede a vowel shape.
            if(!found&&cp!=0x323){
                for(const auto& p:font_data::compositions)if(p.result==composed.back()&&p.second==0x323){
                    for(const auto& q:font_data::compositions)if(q.first==p.first&&q.second==cp){
                        for(const auto& r:font_data::compositions)if(r.first==q.result&&r.second==0x323){
                            composed.back()=r.result;found=true;break;
                        }
                        if(found)break;
                    }
                    if(found)break;
                }
            }
        }
        if(!found)composed.push_back(cp);
    }
    return composed;
}
inline std::size_t glyph(std::uint32_t cp){
    const auto* begin=std::begin(font_data::codepoints);
    const auto* end=std::end(font_data::codepoints);
    const auto* entry=std::lower_bound(begin,end,cp);
    return entry!=end&&*entry==cp?std::size_t(entry-begin):std::size_t(end-begin-1);
}
inline const std::uint8_t* advances(int size){
    return size<=1?font_data::advance0:size==2?font_data::advance1:font_data::advance2;
}
inline int width(const std::vector<std::uint32_t>& points,int size){
    int n=0;const auto* advance=advances(size);
    for(auto cp:points)n+=advance[glyph(cp)];
    return n;
}
inline int width(std::string_view s,int size){return width(decode(s),size);}
inline int height(int size){return size<=1?font_data::cellH0:size==2?font_data::cellH1:font_data::cellH2;}
inline int fit(std::string_view s,int size,int available){
    while(size>1&&width(s,size)>available)--size;
    return size;
}
inline std::vector<std::uint32_t> shorten(std::vector<std::uint32_t> points,int size,int available){
    const auto* advance=advances(size);
    int n=width(points,size);
    if(n<=available)return points;
    const auto ellipsis=advance[glyph(0x2026)];
    if(available<ellipsis)return {};
    while(!points.empty()&&n+ellipsis>available){n-=advance[glyph(points.back())];points.pop_back();}
    points.push_back(0x2026);
    return points;
}
}
