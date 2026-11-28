#pragma once

#include <SDL.h>
#include <algorithm>

namespace h3::options_style {
namespace detail {

struct PlateColors {
 SDL_Color border, bevelLight, bevelShade, faceTop, faceBottom;
};

// The two axes represent idle/pressed and inactive/selected.
inline constexpr PlateColors Dark[2][2]={
 {{{28,18,13,255},{132,94,65,255},{47,31,22,255},{84,56,39,255},{52,34,25,255}},
  {{82,49,24,255},{227,175,105,255},{131,79,41,255},{107,68,38,255},{70,45,28,255}}},
 {{{23,15,12,255},{48,30,22,255},{127,88,60,255},{49,32,24,255},{66,43,31,255}},
  {{64,38,22,255},{101,63,33,255},{218,159,91,255},{71,45,30,255},{91,57,34,255}}}
};
inline constexpr PlateColors DarkDisabled{
 {35,29,25,255},{76,62,52,255},{49,41,36,255},{67,54,46,255},{53,43,37,255}
};
inline constexpr PlateColors Brass[]={
 {{80,49,24,255},{250,218,154,255},{142,84,40,255},{236,195,125,255},{204,148,80,255}},
 {{65,41,25,255},{135,83,40,255},{235,190,119,255},{190,130,69,255},{218,166,95,255}}
};
inline constexpr PlateColors BrassDisabled{
 {61,48,36,255},{169,149,117,255},{89,71,51,255},{160,134,99,255},{138,113,84,255}
};

inline void fill(SDL_Renderer* renderer, SDL_Rect rect, SDL_Color color){
 SDL_SetRenderDrawColor(renderer,color.r,color.g,color.b,color.a);
 SDL_RenderFillRect(renderer,&rect);
}

inline void drawPlate(SDL_Renderer* renderer, SDL_Rect rect, const PlateColors& colors){
 const int shortSide=std::min(rect.w,rect.h);
 if(shortSide<=0)return;
 if(shortSide<5){
  fill(renderer,rect,colors.faceTop);
  return;
 }

 fill(renderer,rect,colors.border);
 const int bevel=std::clamp(shortSide/11,1,3);
 const float left=float(rect.x+1),top=float(rect.y+1);
 const float right=float(rect.x+rect.w-1),bottom=float(rect.y+rect.h-1);
 const float innerLeft=left+bevel,innerTop=top+bevel,innerRight=right-bevel,innerBottom=bottom-bevel;
 const SDL_Vertex mesh[]={
  {{left,top},colors.bevelLight,{}},{{right,top},colors.bevelLight,{}},
  {{innerRight,innerTop},colors.bevelLight,{}},{{innerLeft,innerTop},colors.bevelLight,{}},
  {{left,bottom},colors.bevelShade,{}},{{right,bottom},colors.bevelShade,{}},
  {{innerRight,innerBottom},colors.bevelShade,{}},{{innerLeft,innerBottom},colors.bevelShade,{}},
  {{innerLeft,innerTop},colors.faceTop,{}},{{innerRight,innerTop},colors.faceTop,{}},
  {{innerRight,innerBottom},colors.faceBottom,{}},{{innerLeft,innerBottom},colors.faceBottom,{}}
 };
 constexpr int triangles[]={
  0,1,2,0,2,3,
  0,3,7,0,7,4,
  1,5,6,1,6,2,
  4,7,6,4,6,5,
  8,9,10,8,10,11
 };
 SDL_RenderGeometry(renderer,nullptr,mesh,12,triangles,30);
}

}

inline void drawDarkPlate(SDL_Renderer* renderer, SDL_Rect rect, bool selected, bool pressed, bool enabled=true){
 detail::drawPlate(renderer,rect,enabled?detail::Dark[pressed][selected]:detail::DarkDisabled);
}

inline void drawBrassPlate(SDL_Renderer* renderer, SDL_Rect rect, bool pressed, bool enabled=true){
 detail::drawPlate(renderer,rect,enabled?detail::Brass[pressed]:detail::BrassDisabled);
}

inline void drawToggleMark(SDL_Renderer* renderer, SDL_Rect rect, bool checked){
 const int x=rect.x+rect.w/2,y=rect.y+rect.h/2;
 if(!checked){
  detail::fill(renderer,{x-5,y,11,2},{164,125,87,255});
  return;
 }
 constexpr SDL_Color gold{251,221,145,255};
 const SDL_Vertex mark[]={{{float(x-8),float(y)},gold,{}},{{float(x-6),float(y-2)},gold,{}},
                          {{float(x-2),float(y+3)},gold,{}},{{float(x+7),float(y-8)},gold,{}},
                          {{float(x+9),float(y-6)},gold,{}},{{float(x-2),float(y+8)},gold,{}}};
 constexpr int triangles[]={0,1,2,0,2,5,2,3,4,2,4,5};
 SDL_RenderGeometry(renderer,nullptr,mark,6,triangles,12);
}

inline void drawVolumeArrow(SDL_Renderer* renderer, SDL_Rect rect, int direction, bool enabled){
 const float x=rect.x+rect.w*.5f,y=rect.y+rect.h*.5f;
 const SDL_Color ink=enabled?SDL_Color{244,215,146,255}:SDL_Color{160,132,97,255};
 const SDL_Vertex arrow[]={{{x-3.f*direction,y-5},ink,{}},{{x+4.f*direction,y},ink,{}},
                           {{x-3.f*direction,y+5},ink,{}}};
 SDL_RenderGeometry(renderer,nullptr,arrow,3,nullptr,0);
}

}
