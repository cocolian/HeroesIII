#include "h3/renderer.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <stdexcept>

namespace h3 {
namespace {
constexpr SDL_Color GoldColor{236,213,130,255},Muted{189,171,135,255},Brown{54,38,24,255};
constexpr SDL_Color HudShadow{31,23,19,255},HudWell{38,27,22,255};
constexpr SDL_Color HudBrass{187,147,88,255},HudEdge{114,83,56,255},HudInk{243,222,177,255};
constexpr SDL_Color HudDim{160,137,112,255},HudSelection{111,187,178,255};
constexpr SDL_Rect MinimapAperture{22,27,144,144};
enum class HudGlyph {
 Crown, Layers, Journal, Rest, March, Spell, Puzzle, Settings, Locate, Help, Save, Load, Next, Hourglass,
 Sword, Shield, Spark, Book
};
void hudGlyph(SDL_Renderer* renderer,HudGlyph glyph,Point at,SDL_Color ink){
 SDL_SetRenderDrawColor(renderer,ink.r,ink.g,ink.b,ink.a);
 auto path=[&](std::initializer_list<Point> shape){
  std::array<SDL_Point,12> vertices;
  std::transform(shape.begin(),shape.end(),vertices.begin(),[&](Point p){return SDL_Point{at.x+p.x,at.y+p.y};});
  SDL_RenderDrawLines(renderer,vertices.data(),static_cast<int>(shape.size()));
 };
 auto mark=[&](int x,int y,int width,int height){
  const SDL_Rect rect{at.x+x,at.y+y,width,height};
  SDL_RenderFillRect(renderer,&rect);
 };
 switch(glyph){
  case HudGlyph::Crown:
   path({{0,4},{4,7},{7,1},{10,7},{14,4},{12,11},{2,11},{0,4}});
   mark(3,13,9,1);
   break;
  case HudGlyph::Layers:
   path({{0,5},{7,1},{14,5},{7,9},{0,5}});
   path({{1,8},{7,12},{13,8}});
   path({{1,11},{7,14},{13,11}});
   break;
  case HudGlyph::Journal:
   path({{12,3},{11,1},{3,1},{2,3},{2,11},{0,11},{1,14},{10,14},{11,12},{11,4},{14,4},{13,2}});
   mark(4,5,5,1);mark(4,8,5,1);
   break;
  case HudGlyph::Rest:
   path({{10,1},{6,2},{3,5},{2,8},{4,12},{8,14},{12,12},{14,8},{11,9},{8,7},{8,4},{10,1}});
   path({{12,1},{12,5}});path({{10,3},{14,3}});
   break;
  case HudGlyph::March:
   path({{0,4},{6,4},{8,2},{13,7},{8,12},{6,10},{0,10}});
   path({{7,7},{13,7}});
   break;
  case HudGlyph::Spell:
   path({{1,13},{9,5},{10,6},{2,14},{1,13}});
   path({{8,1},{8,5}});path({{6,3},{10,3}});
   path({{12,1},{12,5}});path({{10,3},{14,3}});
   mark(12,8,2,2);
   break;
  case HudGlyph::Puzzle:
   path({{0,2},{5,3},{9,1},{14,2},{14,12},{9,11},{5,14},{0,12},{0,2}});
   path({{5,4},{5,6}});path({{9,8},{9,10}});
   path({{8,3},{12,7}});path({{12,3},{8,7}});
   break;
  case HudGlyph::Settings:
   path({{6,1},{8,1},{8,3},{10,4},{12,3},{14,5},{12,7},{12,9},{14,10},{12,12},{10,11}});
   path({{10,11},{8,12},{8,14},{6,14},{6,12},{4,11},{2,12},{0,10},{2,9},{2,7},{0,5}});
   path({{0,5},{2,3},{4,4},{6,3},{6,1}});
   path({{7,5},{10,7},{7,10},{4,7},{7,5}});
   break;
  case HudGlyph::Locate:
   path({{7,1},{13,7},{7,13},{1,7},{7,1}});
   path({{7,0},{7,4}});path({{7,10},{7,14}});
   path({{0,7},{4,7}});path({{10,7},{14,7}});mark(7,7,1,1);
   break;
  case HudGlyph::Help:
   path({{3,4},{4,2},{9,1},{11,3},{11,5},{7,8},{7,10}});
   mark(6,12,2,2);
   break;
  case HudGlyph::Save:
   path({{1,1},{11,1},{13,3},{13,13},{1,13},{1,1}});
   path({{4,1},{4,5},{10,5},{10,1}});
   path({{4,13},{4,8},{10,8},{10,13}});
   break;
  case HudGlyph::Load:
   path({{0,12},{0,3},{5,3},{7,5},{14,5},{12,12},{0,12}});
   path({{1,10},{3,7},{12,7}});
   break;
  case HudGlyph::Next:
   path({{2,3},{6,7},{2,11}});path({{7,3},{11,7},{7,11}});
   path({{13,3},{13,11}});
   break;
  case HudGlyph::Hourglass:
   path({{2,1},{12,1},{11,4},{7,7},{11,10},{12,13},{2,13},{3,10},{7,7},{3,4},{2,1}});
   mark(4,11,7,1);
   break;
  case HudGlyph::Sword:
   path({{5,10},{11,2},{13,1},{12,4},{7,11}});
   path({{3,8},{8,13}});path({{5,11},{2,14}});
   break;
  case HudGlyph::Shield:
   path({{2,2},{7,1},{12,2},{12,8},{10,11},{7,14},{4,11},{2,8},{2,2}});
   path({{7,3},{7,10}});
   break;
  case HudGlyph::Spark:
   path({{7,0},{8,5},{13,7},{8,8},{7,14},{6,8},{1,7},{6,5},{7,0}});
   break;
  case HudGlyph::Book:
   path({{7,3},{3,1},{0,2},{0,11},{3,10},{7,12},{11,10},{14,11},{14,2},{11,1},{7,3},{7,12}});
   break;
 }
}
bool inside(SDL_Rect r,Point p){return p.x>=r.x&&p.y>=r.y&&p.x<r.x+r.w&&p.y<r.y+r.h;}
SDL_Rect minimapTileBounds(SDL_Rect map,int columns,int rows,Point tile){
 // Assign a pixel to the tile under the pixel's center, as for clicks.
 auto edge=[](int index,int extent,int count){return (index*extent+(count-1)/2)/count;};
 const int left=edge(tile.x,map.w,columns),right=edge(tile.x+1,map.w,columns);
 const int top=edge(tile.y,map.h,rows),bottom=edge(tile.y+1,map.h,rows);
 return {map.x+left,map.y+top,right-left,bottom-top};
}
}
Point Desktop::canvasLogicalSize()const{
 int w=0,h=0;SDL_GetWindowSize(window_,&w,&h);auto size=logicalCanvasSize(w,h,scene==Scene::Adventure,tabletBattleLayout());return {size[0],size[1]};
}
SDL_Rect Desktop::adventureMapRect()const{
 auto size=canvasLogicalSize();
 return {8,8,size.x-208,size.y-(tabletFrontEnd_?82:56)};
}
SDL_Rect Desktop::adventureMinimapRect()const{
 const auto size=canvasLogicalSize();
 const int tiles=std::max(game.mapWidth,game.mapHeight);
 const int width=(MinimapAperture.w*game.mapWidth+tiles/2)/tiles;
 const int height=(MinimapAperture.h*game.mapHeight+tiles/2)/tiles;
 return {size.x-192+MinimapAperture.x+(MinimapAperture.w-width)/2,
         MinimapAperture.y+(MinimapAperture.h-height)/2,width,height};
}
void Desktop::panAdventureMinimap(Point point){
 const auto map=adventureMinimapRect();
 camX_=std::clamp((point.x-map.x+.5f)/map.w,0.f,1.f)*game.mapWidth;
 camY_=std::clamp((point.y-map.y+.5f)/map.h,0.f,1.f)*game.mapHeight;
 const auto camera=mapCamera();
 camX_=camera[0];camY_=camera[1];
}
std::array<float,2> Desktop::mapCamera()const{
 auto map=adventureMapRect();float halfW=map.w/(64*zoom_),halfH=map.h/(64*zoom_);
 return {halfW>=game.mapWidth/2.f?game.mapWidth/2.f:std::clamp(camX_,halfW,game.mapWidth-halfW),halfH>=game.mapHeight/2.f?game.mapHeight/2.f:std::clamp(camY_,halfH,game.mapHeight-halfH)};
}
Point Desktop::mapScreenAt(Point p,SDL_Rect map,const std::array<float,2>& camera)const{
 return {int(map.x+(p.x+.5-camera[0])*32*zoom_+map.w/2),
         int(map.y+(p.y+.5-camera[1])*32*zoom_+map.h/2)};
}
Point Desktop::mapScreen(Point p)const{return mapScreenAt(p,adventureMapRect(),mapCamera());}
Point Desktop::mapPoint(Point p)const{auto map=adventureMapRect();auto camera=mapCamera();return {int(std::floor((p.x-map.x-map.w/2)/(32*zoom_)+camera[0])),int(std::floor((p.y-map.y-map.h/2)/(32*zoom_)+camera[1]))};}
void Desktop::toggleFullscreen(){
 bool next=(SDL_GetWindowFlags(window_)&SDL_WINDOW_FULLSCREEN_DESKTOP)==0;
 if(SDL_SetWindowFullscreen(window_,next?SDL_WINDOW_FULLSCREEN_DESKTOP:0)!=0){say(std::string("切换全屏失败：")+SDL_GetError());return;}
 fullscreen_=next;mouseX_=mouseY_=-1;scrollTick_=0;mouseLeftDown_=minimapDragging_=marketDragging_=recruitDragging_=drag_=false;armyDrag_.reset();optionsDragging_=-1;pressedButton_=-1;nativePointer_.reset();
}
void Desktop::resetRenderTextures(bool all){
 if(canvas_.texture)SDL_DestroyTexture(canvas_.texture);canvas_={};
 if(frontFrame_.texture)SDL_DestroyTexture(frontFrame_.texture);frontFrame_={};
 clearMenuContext();
 resetBattleTextures();clearOptionsBackdrop();
 frontComposited_=false;frontBackdropDrawn_=false;
 if(all){
  if(minimapTerrain_.texture)SDL_DestroyTexture(minimapTerrain_.texture);
  minimapTerrain_={};
  minimapPixels_.clear();
  clearArtworkCache();for(auto&[key,value]:images_)if(value.texture)SDL_DestroyTexture(value.texture);images_.clear();for(auto&[key,value]:texts_)if(value.texture)SDL_DestroyTexture(value.texture);texts_.clear();}
}
void Desktop::adventureFrame(){
 auto size=canvasLogicalSize();int width=size.x,height=size.y,side=width-192;
 if(tabletFrontEnd_){
  box({0,0,width,height},HudShadow);
  uiSurface({side,0,192,height},UiMaterial::Leather);
  box({side+2,2,188,height-4},HudWell);
  outline({side,0,192,height},HudEdge);
  box({side+1,1,1,height-2},HudBrass);
  const auto map=adventureMapRect();
  const SDL_Rect surround{map.x-4,map.y-4,map.w+8,map.h+8};
  outline(surround,HudEdge);
  outline({surround.x+2,surround.y+2,surround.w-4,surround.h-4},HudBrass);
  for(const int x:{surround.x,surround.x+surround.w-7}){
   box({x,surround.y,7,7},HudEdge);
   box({x+2,surround.y+2,3,3},HudBrass);
   box({x,surround.y+surround.h-7,7,7},HudEdge);
   box({x+2,surround.y+surround.h-5,3,3},HudBrass);
  }
  const auto active=ownerColor(0);
  uiSurface({5,height-28,side-10,27},UiMaterial::Leather);
  box({5,height-22,side-10,1},{Uint8((active.r+HudEdge.r*2)/3),
      Uint8((active.g+HudEdge.g*2)/3),Uint8((active.b+HudEdge.b*2)/3),255});
  box({7,height-66,side-14,16},HudWell);
  box({7,height-50,side-14,1},HudEdge);
  return;
 }
 if(width==800&&height==600){if(!originalImage("advmap.pcx",{0,0,800,600}))art("references/adventure-original.png",{0,0,800,600},{},false);return;}
 box({0,0,width,height},Brown);
 auto draw=[&](SDL_Rect source,SDL_Rect destination){originalImage("advmap.pcx",destination,source);};
 auto tile=[&](SDL_Rect source,SDL_Rect destination){
  for(int y=0;y<destination.h;y+=source.h)for(int x=0;x<destination.w;x+=source.w){int w=std::min(source.w,destination.w-x),h=std::min(source.h,destination.h-y);draw({source.x,source.y,w,h},{destination.x+x,destination.y+y,w,h});}
 };
 // Frame corners and buttons retain their size. Only empty leather/blue
 // areas extend; repeated thin border sections do not stretch ornaments.
 draw({0,0,32,32},{0,0,32,32});draw({576,0,32,32},{side-32,0,32,32});
 draw({0,522,32,32},{0,height-78,32,32});draw({576,522,32,32},{side-32,height-78,32,32});
 tile({32,0,544,8},{32,0,side-64,8});tile({0,32,8,490},{0,32,8,height-110});tile({600,32,8,490},{side-8,32,8,height-110});tile({32,546,544,8},{32,height-54,side-64,8});
 draw({0,554,8,24},{0,height-46,8,24});draw({8,554,592,24},{8,height-46,side-16,24});draw({600,554,8,24},{side-8,height-46,8,24});
 draw({608,0,192,399},{side,0,192,399});
 if(height>600){draw({616,400,176,170},{side+8,399,176,height-600});tile({608,400,8,170},{side,399,8,height-600});tile({792,400,8,170},{side+184,399,8,height-600});}
 draw({608,399,192,201},{side,height-201,192,201});
}
void Desktop::adventureRoute(){
 if(!settings_.showPath)return;
 auto arrows=route_;
 if(!arrows.empty()&&destination_){auto*target=game.objectAt(*destination_);if(target&&target->type==ObjectType::Monster&&Point{arrows.back().x,arrows.back().y}!=*destination_)arrows.push_back({destination_->x,destination_->y,0});}
 int spent=0;Point previous=game.hero.pos;
 const auto viewport=adventureMapRect();
 const auto camera=mapCamera();
 for(size_t i=0;i<arrows.size();++i){
  const auto&step=arrows[i];Point current{step.x,step.y};spent+=step.cost;
  int index=0; // The last tile uses the original destination cross.
  if(i+1<arrows.size()){
   Point incoming{current.x-previous.x,current.y-previous.y};
   Point outgoing{arrows[i+1].x-current.x,arrows[i+1].y-current.y};
   // ADAG contains eight clockwise directions, starting north, in three
   // banks: left turns, straight arrows, and right turns.
   const Point directions[]={{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
   auto found=std::find(std::begin(directions),std::end(directions),outgoing);
   if(found!=std::end(directions)){
    int turn=incoming.x*outgoing.y-incoming.y*outgoing.x;
    index=(turn<0?1:turn>0?17:9)+int(found-std::begin(directions));
   }
  }
  if(spent>game.hero.movement)index+=25;
  auto p=mapScreenAt(current,viewport,camera);int size=int(std::lround(32*zoom_));
  frame("adag.def",0,index,{p.x-size/2,p.y-size/2,size,size});
  previous=current;
 }
}
bool Desktop::adventureHeroRider(const Hero&hero,bool flip,bool walking){
 if(hero.onBoat||!heroAppearance(hero))return false;
 const auto p=mapScreen(hero.pos);
 const int size=int(std::lround(62*zoom_));
 const int bottom=p.y+int(std::lround(16*zoom_));
 const int bob=walking?int(std::lround((animationTime_/80%2)*2*zoom_)):0;
 return heroRider(hero,{p.x-size/2,bottom-size-bob,size,size},flip);
}
void Desktop::adventureHero(){
 if(game.imported()&&!game.activeHeroId)return;
 auto p=mapScreen(game.hero.pos);bool flip=heroDirection_.x<0;
 int group=heroDirection_.y>0?(heroDirection_.x?1:0):heroDirection_.y<0?(heroDirection_.x?3:4):2;
 if(marching_&&!route_.empty())group+=5;
 // Original hero and owner flag share a 96x64 canvas over 32px map tiles.
 // Its bottom edge meets the destination tile's bottom, not its center.
 auto scaled=[&](int n){return int(std::lround(n*zoom_));};
 SDL_Rect canvas{p.x-scaled(48),p.y-scaled(48),scaled(96),scaled(64)};
 if(adventureHeroRider(game.hero,flip,marching_&&!route_.empty()))
  canvas.x+=scaled(flip?12:-12);
 else
  frame(adventureHeroAsset(game.hero),group,int(animationTime_/80),canvas,flip);
 frame(game.hero.onBoat?ownerArt_["colors"][ownerName(0)].value("boatFlag",std::string("abf01g.def")):ownerHeroFlag(0),group,int(animationTime_/100),canvas,flip);
}
void Desktop::prepareFogFrames(){
 if(fogFramesReady_)return;
 fogFramesReady_=true;
 if(!frameCount("tshre.def"))return;
 const auto&animation=demo_["def"]["tshre.def"];
 const auto&frames=animation["groups"]["0"];
 std::vector<SDL_Surface*> pages;
 for(const auto&page:animation["pages"])pages.push_back(readSurface(page["file"],false));
 struct Candidate {FogFrame frame;std::array<int,8> alpha;};std::vector<Candidate> candidates;
 const Point samples[]={{1,1},{16,1},{30,1},{30,16},{30,30},{16,30},{1,30},{1,16}};
 for(size_t i=0;i<frames.size();++i){
  const auto&f=frames[i];auto*page=pages[f["page"].get<int>()];if(!page)continue;
  for(int transform=0;transform<4;++transform){
   Candidate candidate;candidate.frame={int(i),bool(transform&1),bool(transform&2)};
   for(size_t n=0;n<8;++n){
    int x=(candidate.frame.flipX?31-samples[n].x:samples[n].x)-f["offset"][0].get<int>();
    int y=(candidate.frame.flipY?31-samples[n].y:samples[n].y)-f["offset"][1].get<int>();
    int alpha=0;
    if(x>=0&&y>=0&&x<f["rect"][2].get<int>()&&y<f["rect"][3].get<int>()){
     x+=f["rect"][0].get<int>();y+=f["rect"][1].get<int>();
     alpha=static_cast<const Uint8*>(page->pixels)[y*page->pitch+x*4+3];
    }
    candidate.alpha[n]=alpha;
   }
   candidates.push_back(candidate);
  }
 }
 for(int mask=1;mask<256;++mask){
  std::array<int,8> expected;
  for(int n=0;n<8;++n){
   bool visible=mask&(1<<n);
   if(n%2)expected[n]=visible?0:255;
   else{
    bool a=mask&(1<<((n+7)%8)),b=mask&(1<<((n+1)%8));
    expected[n]=a&&b?0:(visible||a||b)?64:255;
   }
  }
  int best=std::numeric_limits<int>::max();
  for(const auto&candidate:candidates){
   int score=0;for(int n=0;n<8;++n){int d=candidate.alpha[n]-expected[n];score+=d*d*(n%2?4:1);}
   if(score<best){best=score;fogFrames_[mask]=candidate.frame;}
  }
 }
 for(auto*page:pages)if(page)SDL_FreeSurface(page);
}
void Desktop::adventureFog(){
 prepareFogFrames();auto clip=adventureMapRect();int size=int(std::lround(32*zoom_));
 const Point neighbors[]={{-1,-1},{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0}};
 auto camera=mapCamera();int firstX=std::max(0,int(std::floor(camera[0]-clip.w/(64*zoom_)))-1),lastX=std::min(game.mapWidth,int(std::ceil(camera[0]+clip.w/(64*zoom_)))+1);int firstY=std::max(0,int(std::floor(camera[1]-clip.h/(64*zoom_)))-1),lastY=std::min(game.mapHeight,int(std::ceil(camera[1]+clip.h/(64*zoom_)))+1);
 for(int y=firstY;y<lastY;++y)for(int x=firstX;x<lastX;++x){
  if(game.tile({x,y})->seen)continue;
  auto p=mapScreenAt({x,y},clip,camera),next=mapScreenAt({x+1,y+1},clip,camera);SDL_Rect tile{p.x-size/2,p.y-size/2,next.x-p.x,next.y-p.y};if(!SDL_HasIntersection(&tile,&clip))continue;
  unsigned mask=0;for(int i=0;i<8;++i){auto*t=game.tile({x+neighbors[i].x,y+neighbors[i].y});if(t&&t->seen)mask|=1u<<i;}
  if(!mask){
   // Full shroud must stay opaque even at fractional map zoom.
   box(tile,{0,0,0,255});frame("tshrc.def",0,int((unsigned(x)*73u^unsigned(y)*151u)%4),tile);
  }
  else{const auto&f=fogFrames_[mask];frame("tshre.def",0,f.index,tile,f.flipX,false,f.flipY);}
 }
}
void Desktop::drawMinimapTerrain(SDL_Rect dest){
 const int width=game.mapWidth,height=game.mapHeight;
 const bool missing=!minimapTerrain_.texture||minimapTerrain_.w!=width||minimapTerrain_.h!=height;
 if(missing){
  if(minimapTerrain_.texture)SDL_DestroyTexture(minimapTerrain_.texture);
  minimapTerrain_={SDL_CreateTexture(renderer_,SDL_PIXELFORMAT_RGBA8888,
                                    SDL_TEXTUREACCESS_STREAMING,width,height),width,height};
  if(minimapTerrain_.texture){
   SDL_SetTextureBlendMode(minimapTerrain_.texture,SDL_BLENDMODE_NONE);
   SDL_SetTextureScaleMode(minimapTerrain_.texture,SDL_ScaleModeNearest);
  }
  minimapPixels_.resize(size_t(width)*height);
 }

 const auto color=[](const Tile& tile)->Uint32{
  if(!tile.seen)return 0x000000ff;
  if(tile.terrain==Terrain::Water)return 0x1c4348ff;
  if(tile.terrain==Terrain::Sand)return 0xa49764ff;
  return 0x46632cff;
 };
 const auto begin=game.tiles.begin()+size_t(game.mapLevel)*width*height;
 if(minimapTerrain_.texture){
  bool changed=missing;
  for(size_t i=0;i<minimapPixels_.size();++i){
   const Uint32 current=color(begin[i]);
   if(minimapPixels_[i]!=current){
    minimapPixels_[i]=current;
    changed=true;
   }
  }
  if(!changed||SDL_UpdateTexture(minimapTerrain_.texture,nullptr,minimapPixels_.data(),width*sizeof(Uint32))==0){
   if(SDL_RenderCopy(renderer_,minimapTerrain_.texture,nullptr,&dest)==0)return;
  }
  SDL_DestroyTexture(minimapTerrain_.texture);
  minimapTerrain_={};
 }

 // Keep a readable map even if a device cannot allocate or update the texture.
 for(int y=0;y<height;++y)for(int x=0;x<width;++x){
  const auto& tile=begin[y*width+x];
  if(!tile.seen)continue;
  Uint32 c=color(tile);
  box(minimapTileBounds(dest,width,height,{x,y}),
      {Uint8(c>>24),Uint8(c>>16),Uint8(c>>8),255});
 }
}

void Desktop::drawAdventureMinimap(int sidebarX,SDL_Rect viewport,const std::array<float,2>& camera){
 auto aperture=MinimapAperture;aperture.x+=sidebarX;
 if(tabletFrontEnd_){
  const SDL_Rect plate{sidebarX+4,4,184,185};
  uiSurface(plate,UiMaterial::Leather);
  outline(plate,HudEdge);
  outline({plate.x+2,plate.y+2,plate.w-4,plate.h-4},HudWell);
  const SDL_Rect border{aperture.x-2,aperture.y-2,aperture.w+4,aperture.h+4};
  outline(border,HudBrass);
  centerText("N",{aperture.x,6,aperture.w,17},11,HudInk);
  centerText("S",{aperture.x,172,aperture.w,15},10,HudDim);
  centerText("W",{sidebarX+5,aperture.y,15,aperture.h},9,HudDim);
  centerText("E",{sidebarX+169,aperture.y,15,aperture.h},9,HudDim);
  for(const int x:{plate.x+5,plate.x+plate.w-7})
   for(const int y:{plate.y+5,plate.y+plate.h-7})
    box({x,y,2,2},HudBrass);
 }
 box(aperture,{0,0,0,255});
 const auto mini=adventureMinimapRect();
 drawMinimapTerrain(mini);
 auto span=[this](float center,int viewportSize,int pixels,int tiles){
  const float half=viewportSize/(64*zoom_),scale=float(pixels)/tiles;
  const int start=std::clamp(int(std::floor((center-half)*scale)),0,pixels-1);
  const int end=std::clamp(int(std::ceil((center+half)*scale)),start+1,pixels);
  return std::array<int,2>{start,end-start};
 };
 const auto [left,width]=span(camera[0],viewport.w,mini.w,game.mapWidth);
 const auto [top,height]=span(camera[1],viewport.h,mini.h,game.mapHeight);
 outline({mini.x+left,mini.y+top,width,height},tabletFrontEnd_?HudSelection:SDL_Color{211,45,36,255});
 for(const auto& object:game.objects){
  if(object.level!=game.mapLevel||
     !(object.type==ObjectType::Town||object.type==ObjectType::Mine||object.sourceClass==42||
       (Game::dwellingLocation(object.sourceClass)&&object.sourceClass!=78)))continue;
  const auto* tile=game.tile(object.pos);
  if(tile&&tile->seen)
   box(minimapTileBounds(mini,game.mapWidth,game.mapHeight,object.pos),ownerColor(object.owner));
 }
 if((!game.imported()||game.activeHeroId)&&game.tile(game.hero.pos))
  box(minimapTileBounds(mini,game.mapWidth,game.mapHeight,game.hero.pos),ownerColor(0));
}

void Desktop::adventure(){
 auto camera=mapCamera();camX_=camera[0];camY_=camera[1];
 auto sizeCanvas=canvasLogicalSize();int side=sizeCanvas.x-192,dx=sizeCanvas.x-800,dy=sizeCanvas.y-600;
 adventureFrame();SDL_Rect clip=adventureMapRect();SDL_RenderSetClipRect(renderer_,&clip);box(clip,{0,0,8,255});
 adventureTerrain();
 adventureObjects();
 adventureFog();SDL_RenderSetClipRect(renderer_,nullptr);
 drawAdventureMinimap(side,clip,camera);
 const bool tablet=tabletFrontEnd_;
 const int heroTop=sizeCanvas.y-(tablet?216:201);
 const int commandStep=std::clamp((heroTop-199)/8,22,33);
 const int commandsBottom=tablet?197+8*commandStep:399;
 const int rosterRows=tablet?7:5;
 const int rosterStep=tablet?(commandsBottom-228)/rosterRows:32;
 const int rosterHeight=tablet?rosterStep-1:32;
 const auto player=ownerColor(0);
 auto recessed=[this](SDL_Rect bounds,SDL_Color tint){
  box(bounds,tint);
  outline(bounds,HudEdge);
  box({bounds.x+1,bounds.y+1,bounds.w-2,1},HudShadow);
  box({bounds.x+1,bounds.y+bounds.h-2,bounds.w-2,1},{101,71,48,255});
 };
 if(tablet){
  uiSurface({side+4,193,184,heroTop-196},UiMaterial::Leather);
  outline({side+4,193,184,commandsBottom-192},HudEdge);
  box({side+5,194,182,1},HudBrass);
  box({side+72,197,63,commandsBottom-197},HudShadow);
 }
 auto openHero=[this]{scene=Scene::Hero;focus_=-1;};
 const auto heroIds=game.ownedHeroes();
 const bool hasHero=!game.imported()||std::find(heroIds.begin(),heroIds.end(),game.activeHeroId)!=heroIds.end();
 heroListPage_=std::clamp(heroListPage_,0,std::max(0,(int(heroIds.size())-1)/rosterRows));
 std::vector<int>townIds;
 if(game.imported())for(const auto& object:game.objects)if(object.type==ObjectType::Town&&object.owner==0)townIds.push_back(object.id);
 townListPage_=std::clamp(townListPage_,0,std::max(0,(int(townIds.size())-1)/rosterRows));
 auto rosterEntry=[&](int row,bool town){
  return SDL_Rect{(town?749:615)+dx,212+row*rosterStep,town?42:56,rosterHeight};
 };
 if(tablet)for(int row=0;row<rosterRows;++row)for(bool town:{false,true}){
  const auto r=rosterEntry(row,town);
  recessed(r,HudWell);
 }
 auto heroSlotPortrait=[&](const Hero& hero,SDL_Rect r){
  const int width=std::min(48,r.h*3/2);
  heroPortrait(hero,{r.x+4+(48-width)/2,r.y+(tablet?1:0),width,r.h-(tablet?2:0)});
 };
 const auto firstHero=rosterEntry(0,false);
 const auto firstTown=rosterEntry(0,true);
 if(!tablet||(!game.imported()&&hasHero))heroSlotPortrait(game.hero,firstHero);
 if(hasHero){
  const int meterHeight=firstHero.h-2, bottom=firstHero.y+firstHero.h-1;
  const auto fraction=[](int current,int maximum){return std::clamp(current/double(std::max(1,maximum)),0.,1.);};
  const int movementHeight=int(meterHeight*fraction(game.hero.movement,game.hero.maxMovement));
  const int manaHeight=int(meterHeight*fraction(game.hero.mana,game.maxMana()));
  box({611+dx,213,4,meterHeight},{20,28,17,255});
  box({611+dx,bottom-movementHeight,4,movementHeight},{54,166,50,255});
  box({669+dx,213,4,meterHeight},{16,23,36,255});
  box({669+dx,bottom-manaHeight,4,manaHeight},{56,102,211,255});
 }
 auto townSlotPortrait=[&](const Town& t,SDL_Rect r){
  const int width=std::min(42,r.h*42/32);
  frame("itpa.def",0,2+t.faction*2+(t.built[Castle]?18:0),{r.x+(r.w-width)/2,r.y+(tablet?1:0),width,r.h-(tablet?2:0)});
 };
 if(!tablet)frame("itpa.def",0,2+game.town.faction*2+(game.town.built[Castle]?18:0),{747+dx,212,48,32});
 else if(!game.imported()&&game.hasTown())townSlotPortrait(game.town,firstTown);
 for(int row=0;row<rosterRows&&heroListPage_*rosterRows+row<int(heroIds.size());++row){
  const int id=heroIds[heroListPage_*rosterRows+row];
  const auto& entry=game.heroes.at(id);
  const auto r=rosterEntry(row,false);
  if(tablet)heroSlotPortrait(entry.value,r);
  else heroPortrait(entry.value,{r.x,r.y,48,r.h});
  text(std::to_string(heroListPage_*rosterRows+row+1),r.x+43,r.y+r.h-15,9);
  if(id==game.activeHeroId)outline(r,tablet?HudSelection:GoldColor);
  button(r,"",[this,id,openHero]{if(id==game.activeHeroId)openHero();else activateHero(id);},true,true,
         shownHeroName(entry.value)+(entry.sleeping?"（休眠）":"")+(id==game.activeHeroId?"：打开英雄详情":"：点击选择并居中此英雄"));
 }
 for(int row=0;row<rosterRows&&townListPage_*rosterRows+row<int(townIds.size());++row){
  const int id=townIds[townListPage_*rosterRows+row];
  const auto& t=id==game.activeTownId?game.town:game.settlements.at(id);
  const auto r=rosterEntry(row,true);
  townSlotPortrait(t,r);
  if(id==game.activeTownId)outline(r,tablet?HudSelection:GoldColor);
  button(r,"",[this,id]{game.selectTown(id);scene=Scene::Town;focus_=-1;},true,true,"管理城镇："+game.objectById(id)->name);
 }
 auto rosterPager=[&](bool town,int count,int& page){
  if(count==0)return;
  const auto r=rosterEntry(0,town);
  for(bool next:{false,true}){
   const SDL_Rect area{r.x,next?(tablet?commandsBottom-14:380):197,r.w,14};
   const bool enabled=next?(page+1)*rosterRows<count:page>0;
   if(tablet){
    recessed(area,HudWell);
    const auto ink=enabled?HudInk:HudDim;
    const int x=area.x+area.w/2,y=area.y+area.h/2,dy=next?2:-2;
    const SDL_Point chevron[]={{x-5,y-dy},{x,y+dy},{x+5,y-dy}};
    SDL_SetRenderDrawColor(renderer_,ink.r,ink.g,ink.b,ink.a);
    SDL_RenderDrawLines(renderer_,chevron,3);
   }
   button(area,"",[pageIndex=&page,next]{*pageIndex+=next?1:-1;},enabled,true,
          std::string(next?"下一页":"上一页")+(town?"城镇":"英雄"));
  }
 };
 rosterPager(false,int(heroIds.size()),heroListPage_);
 rosterPager(true,int(townIds.size()),townListPage_);
 if(heroIds.empty()&&hasHero)button(firstHero,"",openHero,true,true,"英雄详情：属性、部队、阵型和魔法书（H）");
 if(townIds.empty())button(firstTown,"",[this]{if(game.hasTown())scene=Scene::Town;},game.hasTown(),true,"进入城镇界面，建设与招募部队（T）");

 if(tablet){
  const SDL_Rect card{side+4,heroTop,184,190};
  uiSurface(card,UiMaterial::Leather);
  outline(card,HudEdge);
  box({card.x+1,card.y+1,card.w-2,1},HudBrass);
  box({card.x+1,card.y+2,3,66},player);
 }else box({609+dx,399+dy,183,174},Brown);
 if(!tablet||hasHero){
  const SDL_Rect portraitArea{615+dx,heroTop+4,56,64};
  heroPortrait(game.hero,portraitArea);
  button(portraitArea,"",openHero,true,true,"打开当前英雄详情（H）");
  if(tablet){
   outline({portraitArea.x-1,portraitArea.y-1,portraitArea.w+2,portraitArea.h+2},HudBrass);
   const SDL_Rect nameArea{side+70,heroTop+8,112,24};
   recessed(nameArea,HudWell);
   SDL_RenderSetClipRect(renderer_,&nameArea);
   text(shownHeroName(game.hero),nameArea.x+6,nameArea.y+3,13,HudInk);
   SDL_RenderSetClipRect(renderer_,nullptr);
   constexpr HudGlyph attributes[]={HudGlyph::Sword,HudGlyph::Shield,HudGlyph::Spark,HudGlyph::Book};
   for(int i=0;i<4;++i){
    const SDL_Rect cell{side+70+i*28,heroTop+34,26,36};
    recessed(cell,HudWell);
    hudGlyph(renderer_,attributes[i],{cell.x+5,cell.y+3},HudBrass);
    centerText(std::to_string(game.primarySkill(i)),{cell.x,cell.y+16,cell.w,19},12,HudInk);
   }
  }else{
   text(shownHeroName(game.hero),682+dx,403+dy,12,GoldColor);
   text("攻 防 力 知",676+dx,426+dy,10);
   text(std::to_string(game.primarySkill(0))+"  "+std::to_string(game.primarySkill(1))+"  "+std::to_string(game.primarySkill(2))+"  "+std::to_string(game.primarySkill(3)),681+dx,445+dy,11);
  }
  for(int i=0;i<ArmySlots;++i){
   const auto& stack=game.hero.army[i];
   const SDL_Rect r{615+dx+i%4*43,heroTop+(tablet?78:75)+i/4*47,41,44};
   if(tablet)recessed(r,HudWell);
   else outline(r,Muted);
   if(stack.empty())continue;
   const std::string quantity=std::to_string(stack.count);
   if(tablet){
    portrait(stack.unit,{r.x+1,r.y+1,39,34});
    const SDL_Rect label{r.x+1,r.y+r.h-13,r.w-2,12};
    box(label,HudShadow);
    centerText(quantity,label,10,HudInk);
   }else{
    portrait(stack.unit,{r.x+1,r.y+1,39,40});
    text(quantity,r.x+3,r.y+30,10);
   }
  }
  if(tablet){
   const SDL_Rect movement{side+8,heroTop+172,106,14},mana{side+117,heroTop+172,65,14};
   recessed(movement,HudWell);
   recessed(mana,HudWell);
   centerText("行动 "+std::to_string(game.hero.movement)+" / "+std::to_string(game.hero.maxMovement),
              movement,9,HudInk);
   centerText("魔法 "+std::to_string(game.hero.mana),mana,9,HudInk);
  }
 }else centerText("当前没有英雄",{side+9,heroTop+10,174,36},13,Muted);

 std::string rollover;
 auto centerHero=[this]{camX_=game.hero.pos.x+.5f;camY_=game.hero.pos.y+.5f;mouseX_=mouseY_=-1;};
 auto control=[&](int row,int column,const char* caption,const std::string& hint,std::function<void()> action,bool enabled=true){
  constexpr int desktopY[]={197,229,261,293,325,358};
  const SDL_Rect r{680+dx+std::max(0,column)*32,tablet?197+row*commandStep:desktopY[row],
                   column<0?63:31,tablet?commandStep-2:row==4?28:row==5?29:30};
  if(tablet){
   constexpr HudGlyph glyphs[][2]={{HudGlyph::Crown,HudGlyph::Layers},{HudGlyph::Journal,HudGlyph::Rest},
    {HudGlyph::March,HudGlyph::Spell},{HudGlyph::Puzzle,HudGlyph::Settings},
    {HudGlyph::Locate,HudGlyph::Help},{HudGlyph::Save,HudGlyph::Load},
    {HudGlyph::Next,HudGlyph::Next},{HudGlyph::Hourglass,HudGlyph::Hourglass}};
   const bool pressed=enabled&&mouseLeftDown_&&pressedScene_==scene&&pressedButton_==int(buttons_.size());
   uiControlFace(r,row==7?UiMaterial::Garnet:UiMaterial::Leather,enabled);
   const auto ink=enabled?HudInk:HudDim;
   const int lift=pressed?1:0;
   if(column<0){
    hudGlyph(renderer_,glyphs[row][0],{r.x+4,r.y+(r.h-15)/2+lift},ink);
    centerText(caption,{r.x+18,r.y+lift,r.w-18,r.h},10,ink);
   }else if(r.h>=27){
    hudGlyph(renderer_,glyphs[row][column],{r.x+(r.w-15)/2,r.y+3+lift},ink);
    centerText(caption,{r.x,r.y+17+lift,r.w,r.h-17},8,ink);
   }else{
    hudGlyph(renderer_,glyphs[row][column],{r.x+(r.w-15)/2,r.y+(r.h-15)/2+lift},ink);
   }
  }else if(!enabled){
   box(r,{0,0,0,115});
  }
  button(r,"",std::move(action),enabled,true,hint);
  if(inside(r,{mouseX_,mouseY_}))rollover=hint;
 };
 control(0,0,"王国","王国总览：查看英雄、城镇、驻军与日收入",[this]{scene=Scene::Overview;overviewPage_=0;});
 control(0,1,"图层",game.mapLevels==2?"当前为"+std::string(game.mapLevel?"地下":"地上")+"层；通过地下通道抵达另一层":"地上/地下切换：本地图没有地下层",[]{},false);
 control(1,0,"任务","任务记录：查看已触发的地图剧情和奖励",[this]{scene=Scene::Journal;journalPage_=0;},game.imported());
 control(1,1,"休眠","英雄休眠：切换当前英雄的休眠状态",[this]{if(game.heroes.contains(game.activeHeroId))game.heroes[game.activeHeroId].sleeping=!game.heroes[game.activeHeroId].sleeping;persist();},game.imported()&&(!tablet||hasHero));
 control(2,0,"行军","移动英雄（M）：先点击地图规划路线，再点击此按钮行军",[this]{marching_=!route_.empty();},!route_.empty());
 control(2,1,"魔法","打开魔法书（C）；需要先在魔法行会购买魔法书",[this]{openSpellbook();},game.hero.spellbook&&(!tablet||hasHero));
 control(3,0,"藏宝","藏宝图（P）：查看方尖碑揭开的圣杯位置；在目标格按 D 挖掘",[this]{scene=Scene::Puzzle;marching_=false;});
 control(3,1,"设置","系统选项",[this]{openOptions();});
 if(tablet){
  control(4,0,"定位","将地图视野移到当前英雄",centerHero,hasHero);
  control(4,1,"帮助","查看地图和战斗的触屏操作",[this]{scene=Scene::Help;focus_=-1;});
  control(5,0,"快存","将当前进度写入快速存档（S）",[this]{saveManually();},sessionActive_);
  control(5,1,"读档","打开本地存档列表",[this]{openMenuLoad();});
 }
 control(tablet?6:4,-1,"下一英雄","选择下一位英雄（N）",[this,centerHero]{
  auto ids=game.ownedHeroes();std::erase_if(ids,[this](int id){return game.heroes[id].sleeping;});
  if(ids.size()<2){centerHero();return;}
  auto at=std::find(ids.begin(),ids.end(),game.activeHeroId);
  activateHero(at==ids.end()||++at==ids.end()?ids.front():*at);
 },!tablet||hasHero);
 control(tablet?7:5,-1,"结束回合","结束回合（E）：结算城镇及矿山收入，恢复行动力",[this]{say(game.endDay());persist();settle();},!game.result);
 if(rollover.empty()&&inside(clip,{mouseX_,mouseY_}))if(auto*object=adventureObjectAt({mouseX_,mouseY_})){
  auto hero=game.heroes.find(object->id);
  rollover=hero==game.heroes.end()?object->name:shownHeroName(hero->second.value);
  bool rogues=std::any_of(game.hero.army.begin(),game.hero.army.end(),[](auto&s){return !s.empty()&&(creatureAbility(s.unit).flags&1024);});int visions=rogues?3:game.adventureSpellActive(Visions)?game.hero.adventureSpellMastery[Visions]:-1;if(visions>=0&&(rogues||std::hypot(object->pos.x-game.hero.pos.x,object->pos.y-game.hero.pos.y)<=std::max(3,game.primarySkill(2)*std::max(1,visions)))){if(object->type==ObjectType::Monster){auto reaction=game.neutralReaction(object->id);rollover+=" · "+std::to_string(armyCount(object->army))+" 名 · "+(reaction.intent==NeutralIntent::JoinFree?"愿意加入":reaction.intent==NeutralIntent::JoinPaid?"要求金币后加入":reaction.intent==NeutralIntent::Flee?"准备逃走":"准备战斗");}else if((object->type==ObjectType::EnemyHero&&visions>=2)||(object->type==ObjectType::Town&&visions==3)){if(game.heroes.contains(object->id)){const auto&h=game.heroes.at(object->id).value;if(h.adventureSpellDay[Disguise]==game.day)rollover+=" · 部队经过伪装";else rollover+=" · "+std::to_string(h.level)+" 级 · "+std::to_string(armyCount(h.army))+" 名部队";}else rollover+=" · 驻军 "+std::to_string(armyCount(object->army));}}

  if(object->type==ObjectType::Windmill||object->type==ObjectType::WaterWheel)rollover+=object->visited?"（本周已领取）":"（本周尚未领取）";
  if(object->type==ObjectType::Well)rollover+=game.hero.wellDay==game.day?"（今日已饮用魔法井）":"（恢复魔法，每日限一次）";
  if(object->type==ObjectType::Obelisk)rollover+=object->visited?"（已拜访）":"（尚未拜访）";
  if(object->type==ObjectType::Shrine)rollover+="：传授一级法术，需要魔法书";
  if(object->sourceClass==42)rollover+=(object->owner==0?"（己方）":"（未占领）")+std::string("：航海行动力 +500 / 日");
  if(object->type==ObjectType::Mine)rollover+=(object->owner==0?"（己方）":"（未占领）")+std::string("：每日 +")+std::to_string(Game::mineYield(object->resource))+" "+ResourceNames[object->resource];
 }
 static const std::string defaultStatus="冒险地图";
 const auto& statusText=!rollover.empty()?rollover:toastUntil_>SDL_GetTicks64()?toast_:game.log.empty()?defaultStatus:game.log.back();
 const int footerY=sizeCanvas.y-22;
 const int month=(game.day-1)/28+1,week=(game.day-1)%28/7+1,day=(game.day-1)%7+1;
 if(tablet){
  const SDL_Rect status{8,sizeCanvas.y-46,side-16,24};
  recessed(status,HudWell);
  const SDL_Rect line{status.x+8,status.y+2,status.w-16,status.h-4};
  SDL_RenderSetClipRect(renderer_,&line);
  int pixels=0;
  TTF_SizeUTF8(font(11),statusText.c_str(),&pixels,nullptr);
  if(pixels>line.w*pixelScale_)text(statusText,line.x,line.y+3,11,HudInk);
  else centerText(statusText,line,11,HudInk);
  SDL_RenderSetClipRect(renderer_,nullptr);
  const int resourceWidth=std::clamp((side-16)*2/3,ResourceCount*72,side-16);
  resourceBar(footerY+1,resourceWidth,side-8-resourceWidth);
  const SDL_Rect calendar{side+4,footerY,184,20};
  recessed(calendar,HudWell);
  centerText(std::to_string(month)+" 月  ·  "+std::to_string(week)+" 周  ·  "+std::to_string(day)+" 日",calendar,11,HudInk);
 }else{
  const int saveX=clip.x+clip.w-146;
  const SDL_Rect status{9,sizeCanvas.y-45,saveX-15,18};
  box(status,Brown);
  SDL_RenderSetClipRect(renderer_,&status);
  text(statusText,14,sizeCanvas.y-43,10,GoldColor,status.w-10);
  SDL_RenderSetClipRect(renderer_,nullptr);
  button({saveX,sizeCanvas.y-47,69,24},"快存",[this]{saveManually();},sessionActive_,false,"将当前进度写入快速存档（S）");
  button({saveX+75,sizeCanvas.y-47,69,24},"读档",[this]{openMenuLoad();},true,false,"打开本地存档列表");
  resourceBar(footerY,sizeCanvas.x-200);
  if(!originalImage("aresbar.pcx",{606+dx,footerY,189,19},SDL_Rect{595,0,199,22}))box({606+dx,footerY,189,19},{132,18,12,255});
  text("第 "+std::to_string(month)+" 月  第 "+std::to_string(week)+" 周  第 "+std::to_string(day)+" 日",613+dx,sizeCanvas.y-20,10);
 }
}
}
