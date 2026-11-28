#pragma once

#include <SDL.h>
#include <algorithm>
#include <array>
#include <cstddef>

namespace h3::scenario_icons {

// Points are supplied in winding order on a 32-by-32 design grid.
template<std::size_t N>
inline void fillConvex(SDL_Renderer* renderer, SDL_FRect bounds, const SDL_FPoint (&points)[N], SDL_Color color){
 static_assert(N>=3);
 std::array<SDL_Vertex,N> vertices{};
 std::array<int,(N-2)*3> triangles{};
 for(std::size_t i=0;i<N;++i)
  vertices[i]={{bounds.x+bounds.w*points[i].x/32.f,bounds.y+bounds.h*points[i].y/32.f},color,{}};
 for(std::size_t i=0;i<N-2;++i){
  triangles[3*i]=0;
  triangles[3*i+1]=int(i)+1;
  triangles[3*i+2]=int(i)+2;
 }
 SDL_RenderGeometry(renderer,nullptr,vertices.data(),int(N),triangles.data(),int(triangles.size()));
}

namespace detail {
inline void disc(SDL_Renderer* renderer, SDL_FRect bounds, float x, float y, float radius, SDL_Color color){
 constexpr SDL_FPoint octagon[]={{0,-1},{.707f,-.707f},{1,0},{.707f,.707f},
                                {0,1},{-.707f,.707f},{-1,0},{-.707f,-.707f}};
 SDL_FPoint points[8]{};
 for(std::size_t i=0;i<8;++i)points[i]={x+radius*octagon[i].x,y+radius*octagon[i].y};
 fillConvex(renderer,bounds,points,color);
}
}

// Indices follow the scenario difficulty order from pawn to king.
inline void chessPiece(SDL_Renderer* renderer, SDL_Rect rect, int piece, bool selected){
 if(rect.w<=0||rect.h<=0||piece<0||piece>4)return;
 const float size=float(std::min(rect.w,rect.h));
 const SDL_FRect bounds{rect.x+(rect.w-size)*.5f,rect.y+(rect.h-size)*.5f,size,size};
 auto shape=[&]<std::size_t N>(const SDL_FPoint (&points)[N],SDL_Color color){
  fillConvex(renderer,bounds,points,color);
 };
 const SDL_Color rim{89,51,23,255};
 const SDL_Color gold=selected?SDL_Color{236,176,74,255}:SDL_Color{201,143,62,255};
 const SDL_Color light=selected?SDL_Color{255,224,146,255}:SDL_Color{244,195,105,255};
 const SDL_Color shade=selected?SDL_Color{172,100,34,255}:SDL_Color{140,79,28,255};
 const SDL_FPoint stem[]={{13,13},{19,13},{20,20},{24,25},{8,25},{12,20}};
 const SDL_FPoint stemHighlight[]={{13.6f,15},{15.2f,15},{14.8f,20},{12.5f,24},{10.5f,24},{12.7f,20}};
 const SDL_FPoint stemShade[]={{17.3f,15},{19,15},{20,20},{24,25},{19,25},{17.5f,20}};
 if(piece!=1){
  shape(stem,gold);
  shape(stemShade,shade);
  shape(stemHighlight,light);
 }

 switch(piece){
  case 0:{
   detail::disc(renderer,bounds,16,10,5.5f,rim);
   detail::disc(renderer,bounds,16,9.5f,4.7f,gold);
   detail::disc(renderer,bounds,14.8f,8.2f,1.7f,light);
   shape({{11,14},{21,14},{20,16},{12,16}},shade);
   shape({{12.5f,13.5f},{19.5f,13.5f},{20.5f,15},{11.5f,15}},light);
   break;
  }
  case 1:{
   shape({{10,25},{10,21},{13,15},{18,10},{22,11},{24,17},{24,25}},rim);
   shape({{11,24},{11,21},{14,15},{18,11},{21.5f,12},{23,17},{23,24}},gold);
   shape({{19,11},{22,12},{23,17},{23,24},{20,24},{20,17}},shade);
   shape({{9,10},{16.5f,5.5f},{22.5f,7.5f},{23,11},{18,16},{7,17},{5.5f,14}},rim);
   shape({{9,10.5f},{17,6.5f},{22,8},{21,12},{17,15},{7.5f,16},{6.5f,14}},gold);
   shape({{18,7},{17.5f,2},{23.5f,7},{22,10}},gold);
   shape({{8,11.5f},{15.5f,7.5f},{17,8},{11,12.5f},{7.5f,14}},light);
   detail::disc(renderer,bounds,16,9.7f,1.1f,rim);
   break;
  }
  case 2:{
   shape({{9,9},{23,9},{23,13},{20.5f,16},{11.5f,16},{9,13}},rim);
   shape({{9.5f,9},{22.5f,9},{22,13},{20,15},{12,15},{10,13}},gold);
   for(int x:{8,14,20})
    shape({{float(x),6},{float(x+4),6},{float(x+4),11},{float(x),11}},gold);
   shape({{8,11},{24,11},{24,12.5f},{8,12.5f}},light);
   break;
  }
  case 3:{
   shape({{8,10.5f},{24,10.5f},{21.5f,16},{10.5f,16}},rim);
   shape({{8.5f,11},{23.5f,11},{21,15},{11,15}},gold);
   shape({{7.5f,7},{13.2f,12.7f},{9.5f,13.2f}},gold);
   shape({{12,12.6f},{16,5},{20,12.6f}},gold);
   shape({{19,12.7f},{24.5f,7},{22.5f,13.2f}},gold);
   shape({{13,11.5f},{16,5},{16,12.5f}},light);
   shape({{11,14},{21,14},{20,16},{12,16}},shade);
   detail::disc(renderer,bounds,7.4f,7.2f,1.8f,light);
   detail::disc(renderer,bounds,16,4.7f,2.2f,light);
   detail::disc(renderer,bounds,24.6f,7.2f,1.8f,light);
   break;
  }
  case 4:{
   shape({{15,2},{17,2},{17,13},{15,13}},light);
   shape({{12,5},{20,5},{20,7.5f},{12,7.5f}},light);
   shape({{8,12},{10,9.5f},{13.5f,9.5f},{17.5f,13},{16,16},{11,16}},rim);
   shape({{14.5f,13},{18.5f,9.5f},{22,9.5f},{24,12},{21,16},{16,16}},rim);
   shape({{9,12},{11,10.5f},{13,10.5f},{16.5f,13.5f},{16,15},{11.5f,15}},gold);
   shape({{15.5f,13.5f},{19,10.5f},{21,10.5f},{23,12},{20.5f,15},{16,15}},gold);
   shape({{11,13},{21,13},{20.5f,14.5f},{11.5f,14.5f}},light);
   break;
  }
 }

 shape({{9,24},{23,24},{26,27},{26,30},{6,30},{6,27}},rim);
 shape({{9,24.5f},{23,24.5f},{25,27},{7,27}},light);
 shape({{7,27},{25,27},{25,29},{7,29}},shade);
}

}
