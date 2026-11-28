#pragma once

#include "scenario_icons.hpp"

namespace h3::adventure_toolbar_icons {

enum class Icon { Puzzle, Settings, Search, Codex, Save, Load };

inline void drawPlate(SDL_Renderer* renderer, SDL_Rect rect, SDL_Color player, bool pressed){
 const auto tinted=[&](int light){
  return SDL_Color{Uint8(30+light+player.r*.27f),Uint8(29+light+player.g*.25f),
                   Uint8(24+light+player.b*.23f),255};
 };
 const SDL_Color top=tinted(pressed?-9:15),bottom=tinted(pressed?2:0);
 SDL_SetRenderDrawColor(renderer,36,26,18,255);
 SDL_RenderFillRect(renderer,&rect);
 const float left=rect.x+1,topY=rect.y+1,right=rect.x+rect.w-1,bottomY=rect.y+rect.h-1;
 const SDL_Vertex corners[]={{{left,topY},top,{}},{{right,topY},top,{}},
                             {{right,bottomY},bottom,{}},{{left,bottomY},bottom,{}}};
 constexpr int triangles[]={0,1,2,0,2,3};
 SDL_RenderGeometry(renderer,nullptr,corners,4,triangles,6);
 const SDL_Color rim=pressed?SDL_Color{122,93,50,255}:SDL_Color{177,150,102,255};
 SDL_SetRenderDrawColor(renderer,rim.r,rim.g,rim.b,rim.a);
 const int rimY=pressed?rect.y+rect.h-2:rect.y+1;
 SDL_RenderDrawLine(renderer,rect.x+1,rimY,rect.x+rect.w-2,rimY);
}

inline void draw(SDL_Renderer* renderer, SDL_Rect rect, Icon icon){
 if(rect.w<=0||rect.h<=0)return;
 const float size=float(std::min(rect.w,rect.h));
 const SDL_FRect bounds{rect.x+(rect.w-size)*.5f,rect.y+(rect.h-size)*.5f,size,size};
 constexpr SDL_Color dark{69,44,29,255},bronze{153,87,35,255};
 constexpr SDL_Color gold{226,160,65,255},light{255,224,142,255},paper{244,198,115,255};
 constexpr SDL_Color glass{73,98,98,255},screen{29,43,49,255},ribbon{137,62,50,255};
 auto shape=[&]<std::size_t N>(const SDL_FPoint (&points)[N],SDL_Color color){
  scenario_icons::fillConvex(renderer,bounds,points,color);
 };
 auto bar=[&](float x,float y,float width,float height,SDL_Color color){
  shape({{x,y},{x+width,y},{x+width,y+height},{x,y+height}},color);
 };

 switch(icon){
  case Icon::Puzzle:
   shape({{4,10},{12,12},{12,26},{2,25}},dark);
   shape({{5,11},{13,13},{13,24},{3.5f,23.5f}},paper);
   shape({{12,12},{20,10},{20,24},{12,26}},bronze);
   shape({{19,10},{29,11},{30,25},{19,24}},dark);
   shape({{19.5f,11.5f},{28,12},{28.5f,23.5f},{19.5f,22.5f}},gold);
   shape({{6,15},{11.5f,16},{11.5f,17},{6,16}},light);
   shape({{21,16},{26.5f,17},{26.5f,18.5f},{21,17.5f}},bronze);
   shape({{13,7},{16,3},{19,7},{20,20},{12,20}},dark);
   shape({{14,7.5f},{16,4.5f},{17,7.5f},{16.7f,19},{13.4f,19}},light);
   shape({{17,7.5f},{16,4.5f},{18.3f,7.5f},{19,19},{16.7f,19}},gold);
   shape({{12,19},{20,19},{22,22},{10,22}},bronze);
   bar(11,21,10,1,light);
   break;

  case Icon::Settings:
   shape({{4,5},{26,5},{27,19},{4,19}},dark);
   shape({{5,5},{25,5},{25,18},{5,18}},gold);
   bar(5,5,20,1.5f,light);
   bar(7,7.5f,16,8.5f,screen);
   shape({{7,7.5f},{14,7.5f},{7,15}},glass);
   bar(12,10,8,1,light);
   bar(12,13,6,1,gold);
   shape({{6,18},{25,18},{29,24},{29,27},{3,27},{3,24}},dark);
   shape({{6,19},{25,19},{28,24},{4,24}},gold);
   shape({{9,20},{22,20},{24,23},{7,23}},bronze);
   bar(9,21,4,1,light);
   bar(14,21,4,1,light);
   bar(19,21,3,1,light);
   bar(5,25,22,1,bronze);
   break;

  case Icon::Search:
   shape({{17,18},{21,16},{30,24},{30,27},{26,30},{23,28}},dark);
   shape({{18,19},{21,17.5f},{29,25},{26,28.5f},{24,27}},gold);
   shape({{20.5f,18.5f},{22,19},{28,25},{27,26}},light);
   shape({{10,3},{17,3},{22,8},{23,15},{19,22},{12,24},{5,20},{2,13},{4,7}},dark);
   shape({{10,3.8f},{17,4},{21.5f,8.5f},{22,14.7f},{18.5f,20.8f},
           {12,23},{6,19},{3.2f,13},{5,7.5f}},gold);
   shape({{10.5f,6.5f},{16,6.3f},{19.3f,9.5f},{20,14.5f},{17,19},
           {12,20.5f},{7.5f,17.5f},{5.8f,13},{7,9}},screen);
   shape({{9.5f,8},{13.5f,7.8f},{9,11},{7.4f,15},{6.8f,12}},glass);
   shape({{8,6},{13,4.8f},{10.3f,7},{6.7f,10},{4.8f,13.5f},{5.2f,10}},light);
   shape({{15.9f,9},{14.9f,14.8f},{10.5f,17},{11.8f,12}},paper);
   break;

  case Icon::Codex:
   shape({{7,4},{23,3},{27,6},{27,25},{11,29},{5,26},{5,7}},dark);
   shape({{8,21},{26,20},{26,25},{10,28},{7,26}},paper);
   shape({{9,25},{25,23},{25,24},{10,27},{7.5f,26}},bronze);
   shape({{7,4.5f},{23,3.8f},{26,6},{26,22},{10,26},{6,23},{6,7}},gold);
   shape({{9,6.5f},{23,5.5f},{24,7},{24,20.5f},{10,23.5f},{8,21.5f},{8,8}},bronze);
   shape({{7,6},{9,7},{9,23},{7,22}},light);
   shape({{11,13},{15,11},{18,7.5f},{21,11},{21,15},{22,19},{15,21},{16,17},{11.5f,17}},dark);
   shape({{12,13.5f},{15.5f,12},{18,9},{20.2f,11.5f},{20.4f,15.5f},{21,18.2f},
           {16.5f,19.5f},{17.4f,16},{12.5f,16}},paper);
   bar(17.5f,12,1.3f,1,dark);
   shape({{19,24},{22,23.2f},{22,29},{19,28},{18,29}},ribbon);
   break;

  case Icon::Save:
  case Icon::Load:
   bar(4,19,4,9,dark);
   bar(24,19,4,9,dark);
   bar(4,23,24,5,dark);
   bar(5,20,2.5f,5.5f,light);
   bar(24.5f,20,2.5f,5.5f,gold);
   shape({{5,24},{27,24},{27,26},{5,26}},light);
   bar(5,26,22,1.5f,bronze);
   if(icon==Icon::Save){
    bar(12.5f,4.5f,7,11,dark);
    shape({{8,13.5f},{24,13.5f},{16,23}},dark);
    bar(13.5f,5,5,10,gold);
    shape({{9.5f,14},{22.5f,14},{16,21.5f}},gold);
    bar(13.5f,5,1.5f,9,light);
    shape({{9.5f,14},{15,14},{16,20.5f}},light);
   }else{
    bar(12.5f,11,7,12,dark);
    shape({{16,3},{24,13},{8,13}},dark);
    bar(13.5f,11,5,11,gold);
    shape({{16,4.5f},{22.5f,12.5f},{9.5f,12.5f}},gold);
    bar(13.5f,12,1.5f,10,light);
    shape({{16,4.5f},{15,12.5f},{9.5f,12.5f}},light);
   }
   break;
 }
}

}
