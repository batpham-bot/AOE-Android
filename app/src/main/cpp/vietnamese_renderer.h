#pragma once
#include "vietnamese_text.h"
#include <SDL.h>
#include <zlib.h>
#include <array>

namespace aoe::vi {
class Font {
    struct Atlas {SDL_Texture* texture=nullptr;int w,h,cellW,cellH;};
    std::array<Atlas,3> atlases{{
        {nullptr,font_data::w0,font_data::h0,font_data::cellW0,font_data::cellH0},
        {nullptr,font_data::w1,font_data::h1,font_data::cellW1,font_data::cellH1},
        {nullptr,font_data::w2,font_data::h2,font_data::cellW2,font_data::cellH2}}};
    SDL_Renderer* owner=nullptr;
    template<std::size_t N>
    void init(SDL_Renderer* r,Atlas& a,const std::uint8_t (&compressed)[N]){
        std::vector<std::uint8_t> alpha(a.w*a.h);
        uLongf length=alpha.size();
        if(uncompress(alpha.data(),&length,compressed,N)!=Z_OK||length!=alpha.size())return;
        std::vector<std::uint8_t> rgba(alpha.size()*4);
        for(std::size_t i=0;i<alpha.size();++i){
            rgba[i*4]=240;rgba[i*4+1]=225;rgba[i*4+2]=190;rgba[i*4+3]=alpha[i];
        }
        a.texture=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,a.w,a.h);
        if(a.texture){
            if(SDL_UpdateTexture(a.texture,nullptr,rgba.data(),a.w*4)!=0){SDL_DestroyTexture(a.texture);a.texture=nullptr;return;}
            SDL_SetTextureBlendMode(a.texture,SDL_BLENDMODE_BLEND);
        }
    }
public:
    void clear(){
        for(auto& a:atlases){if(a.texture)SDL_DestroyTexture(a.texture);a.texture=nullptr;}
        owner=nullptr;
    }
    void draw(SDL_Renderer* r,int x,int y,std::string_view s,int size,int available){
        if(available<=0)return;
        if(owner!=r){
            clear();owner=r;init(r,atlases[0],font_data::pixels0);init(r,atlases[1],font_data::pixels1);init(r,atlases[2],font_data::pixels2);
        }
        size=std::clamp(size,1,3);
        auto& a=atlases[size-1];
        if(!a.texture)return;
        const auto* advance=advances(size);
        const auto points=shorten(decode(s),size,available);
        for(auto cp:points){
            const auto i=glyph(cp);const int w=advance[i];
            SDL_Rect src{int(i%16)*a.cellW+1,int(i/16)*a.cellH,w+2,a.cellH};
            SDL_Rect dst{x,y-1,w+2,a.cellH};
            SDL_RenderCopy(r,a.texture,&src,&dst);x+=w;
        }
    }
};
}
