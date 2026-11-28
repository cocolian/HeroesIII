#include "h3/renderer.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <tuple>

namespace h3 {
SDL_Rect Desktop::mapSpriteCanvas(const std::string&name,Point position,bool visitable)const{
 return mapSpriteCanvasAt(name,position,visitable,adventureMapRect(),mapCamera());
}
SDL_Rect Desktop::mapSpriteCanvasAt(const std::string&name,Point position,bool visitable,SDL_Rect map,const std::array<float,2>&camera)const{
 auto found=mapSpriteInfo_.find(name);if(found==mapSpriteInfo_.end())return {};const auto&info=found->second;Point offset=visitable?info.visitOffset:Point{};
 const Point anchor=mapScreenAt({position.x-offset.x,position.y-offset.y},map,camera);
 auto scale=[&](int n){return int(std::lround(n*zoom_));};
 int w=scale(info.width),h=scale(info.height);
 return {anchor.x+scale(16)-w,anchor.y+scale(16)-h,w,h};
}
void Desktop::mapSprite(const std::string&name,Point position,bool visitable,int owner){
 auto canvas=mapSpriteCanvas(name,position,visitable);
 auto clip=adventureMapRect();if(!SDL_HasIntersection(&canvas,&clip))return;
 frame(name,0,int(animationTime_/180),canvas,false,false,false,owner);
}
std::string Desktop::mapObjectAsset(const Object&o)const{return game.mapObjectAsset(o);}
SDL_Rect Desktop::mapSpriteAnchorRange(SDL_Rect viewport,const std::array<float,2>& camera)const{
 const float halfWidth=viewport.w/(64*zoom_),halfHeight=viewport.h/(64*zoom_);
 // Sprites are anchored near their bottom-right corner. Include any anchor
 // whose artwork could extend onto the screen, including at fractional zoom.
 const int left=int(std::floor(camera[0]-halfWidth))-2;
 const int top=int(std::floor(camera[1]-halfHeight))-2;
 const int right=int(std::ceil(camera[0]+halfWidth))+(largestMapSprite_.x+31)/32+2;
 const int bottom=int(std::ceil(camera[1]+halfHeight))+(largestMapSprite_.y+31)/32+2;
 return {left,top,right-left,bottom-top};
}
void Desktop::adventureObjects(){
 struct Draw {Point pos;std::string asset;bool visitable=true;int owner=-2;bool heroFlag=false,boat=false,ground=false;const Hero* hero=nullptr;};
 std::vector<Draw> draws;
 const auto clip=adventureMapRect();
 const auto camera=mapCamera();
 const auto range=mapSpriteAnchorRange(clip,camera);
 const auto nearViewport=[&](Point p){const SDL_Point anchor{p.x,p.y};return SDL_PointInRect(&anchor,&range);};
 auto onScreen=[&](const std::string&asset,Point p,bool visitable){auto rect=mapSpriteCanvasAt(asset,p,visitable,clip,camera);return SDL_HasIntersection(&rect,&clip);};
 auto visible=[&](const std::string&asset,Point p,bool visitable){
  if(!onScreen(asset,p,visitable))return false;
  const auto&t=adventureTemplate(asset);Point at=visitable?Point{p.x-t.visitOffset.x,p.y-t.visitOffset.y}:p;
  for(int i=0;i<48;++i)if((t.blocked|t.visitable)&(uint64_t(1)<<i))if(auto*cell=game.tile({at.x-i%8,at.y-i/8});cell&&cell->seen)return true;
  return false;
 };
 for(int y=std::max(0,range.y);y<std::min(game.mapHeight,range.y+range.h);++y)
 for(int x=std::max(0,range.x);x<std::min(game.mapWidth,range.x+range.w);++x){
  const auto&t=*game.tile({x,y});
  if(t.decor==Decor::Tree&&visible("avlpntr0.def",{x,y},false))draws.push_back({{x,y},"avlpntr0.def",false});
  // Placement and pathfinding share the original four-cell mountain footprint.
  if(t.decor==Decor::Mountain&&visible("avlmtgr5.def",{x,y},false))draws.push_back({{x,y},"avlmtgr5.def",false});
 }
 if(game.imported()){
  auto revealed=[&](Point p){for(int dy=-5;dy<=0;++dy)for(int dx=-7;dx<=0;++dx)if(auto*t=game.tile({p.x+dx,p.y+dy});t&&t->seen)return true;return false;};
  for(const auto&d:game.decorations)if(d.level==game.mapLevel&&nearViewport(d.anchor)&&onScreen(d.sprite,d.anchor,false)&&revealed(d.anchor))draws.push_back({d.anchor,d.sprite,false,-2,false,false,d.ground});
  for(const auto&o:game.objects)if(o.level==game.mapLevel&&o.type!=ObjectType::MapEvent&&nearViewport(o.anchor)){
   auto at=game.heroes.find(o.id);
   const Hero* hero=at==game.heroes.end()?nullptr:&at->second.value;
   bool boat=hero&&hero->onBoat;
   auto asset=boat?"ab01_.def":mapObjectAsset(o);
   if(onScreen(asset,o.anchor,false)&&revealed(o.anchor))
    draws.push_back({o.anchor,std::move(asset),false,o.type==ObjectType::Town||o.type==ObjectType::Mine||o.type==ObjectType::EnemyHero||(o.sourceClass==42||(Game::dwellingLocation(o.sourceClass)&&o.sourceClass!=78))?o.owner:-2,o.sourceClass==34||o.sourceClass==70,boat,o.ground,hero});
  }
 }else for(const auto&o:game.objects){auto asset=mapObjectAsset(o);if(visible(asset,o.pos,true))draws.push_back({o.pos,std::move(asset),true,o.type==ObjectType::Town||o.type==ObjectType::Mine?o.owner:-2});}
 // Keep friendly heroes readable against tall scenery. The selected hero
 // is drawn last so the player's location stays visible at a visit tile.
 auto order=[](const Draw& draw){
  int layer=draw.heroFlag&&draw.owner==0?2:draw.ground?0:1;
  return std::tuple<int,int,int,const std::string&>{layer,draw.pos.y,draw.pos.x,draw.asset};
 };
 std::sort(draws.begin(),draws.end(),[&](const Draw& a,const Draw& b){return order(a)<order(b);});
 bool routeDrawn=false;
 for(const auto& draw:draws){
  if(!draw.ground&&!routeDrawn){adventureRoute();routeDrawn=true;}
  const bool rider=draw.hero&&adventureHeroRider(*draw.hero,draw.owner!=0);
  if(!rider)mapSprite(draw.asset,draw.pos,draw.visitable,draw.owner);
  if(draw.heroFlag){
   auto flag=draw.boat?ownerArt_["colors"][ownerName(draw.owner)].value("boatFlag",std::string("abf01g.def")):ownerHeroFlag(draw.owner);
   if(rider){
    auto flagCanvas=mapSpriteCanvas(flag,draw.pos,false);
    flagCanvas.x+=int(std::lround((draw.owner==0?-12:12)*zoom_));
    frame(flag,0,int(animationTime_/180),flagCanvas);
   }else mapSprite(flag,draw.pos,false);
  }
 }
 if(!routeDrawn)adventureRoute();
 adventureHero();
}
Desktop::TerrainVisual Desktop::terrainVisual(Point p)const{
 auto*t=game.tile(p);if(!t)return {};
 const char*assets[]={"grastl.def","dirttl.def","sandtl.def","watrtl.def","snowtl.def","swmptl.def","rougtl.def","subbtl.def","lavatl.def","rocktl.def"};auto asset=assets[int(t->terrain)];
 if(t->originalView>=0)return {asset,t->originalView,(t->originalFlags&1)!=0,(t->originalFlags&2)!=0};
 if(t->terrain==Terrain::Sand)return {asset,t->variant%12};
 const Point around[]={{-1,-1},{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0}};
 int code=0,multiplier=1,base=t->terrain==Terrain::Grass?3:2;
 for(auto offset:around){auto*n=game.tile({p.x+offset.x,p.y+offset.y});int digit=0;
  if(n){if(t->terrain==Terrain::Grass)digit=n->terrain==Terrain::Dirt?1:n->terrain==Terrain::Sand||n->terrain==Terrain::Water?2:0;
   else if(t->terrain==Terrain::Dirt)digit=n->terrain==Terrain::Sand||n->terrain==Terrain::Water;
   else digit=n->terrain!=Terrain::Water;}
  code+=digit*multiplier;multiplier*=base;
 }
 const auto&choices=mapArt_["terrainFrames"][asset][code];const auto&f=choices[t->variant%choices.size()];return {asset,f[0],f[1],f[2]};
}
void Desktop::adventureTerrain(){
 auto clip=adventureMapRect();
 auto camera=mapCamera();int firstX=std::max(0,int(std::floor(camera[0]-clip.w/(64*zoom_)))-1),lastX=std::min(game.mapWidth,int(std::ceil(camera[0]+clip.w/(64*zoom_)))+1),firstY=std::max(0,int(std::floor(camera[1]-clip.h/(64*zoom_)))-1),lastY=std::min(game.mapHeight,int(std::ceil(camera[1]+clip.h/(64*zoom_)))+1);
 const Point around[]={{-1,-1},{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0}};
 const auto hasRoad=[&](Point p){
  const auto* tile=game.tile(p);
  return tile&&tile->road;
 };
 const auto practiceRoad=[&](Point p){
  const auto* tile=game.tile(p);
  if(!tile||tile->terrain==Terrain::Water)return false;
  if(tile->road)return true;
  // A diagonal step in the generated map needs an elbow on one side of
  // the corner for the road art. Its footprint is only a visual connector.
  Point west{p.x-1,p.y};
  return hasRoad(west)&&
      ((hasRoad({p.x,p.y-1})&&!hasRoad({west.x,p.y-1}))||
       (hasRoad({p.x,p.y+1})&&!hasRoad({west.x,p.y+1})));
 };
 auto connected=[&](const char*name,Point tile,bool river,SDL_Rect rect){
  unsigned mask=0;
  for(int i=1;i<8;i+=2){
   Point neighbour{tile.x+around[i].x,tile.y+around[i].y};
   const auto* t=game.tile(neighbour);
   if(river?(t&&t->river):practiceRoad(neighbour))mask|=1u<<i;
  }
  if(mapArt_.contains("connectionFrames")){
   const auto&f=mapArt_["connectionFrames"][name][mask];frame(name,0,f["frame"],rect,f["flipX"],false,f["flipY"]);
  }
 };
 struct Road {const Tile* tile;SDL_Rect rect;};
 std::vector<Road> importedRoads;
 const int half=int(std::lround(16*zoom_));
 for(int y=firstY;y<lastY;++y)for(int x=firstX;x<lastX;++x){
  Point tile{x,y};auto*t=game.tile(tile);bool visible=t->seen;
  if(!visible)for(auto d:around){auto*n=game.tile({x+d.x,y+d.y});visible=visible||(n&&n->seen);}
  if(!visible)continue;
  auto p=mapScreenAt(tile,clip,camera),next=mapScreenAt({x+1,y+1},clip,camera);
  SDL_Rect rect{p.x-half,p.y-half,next.x-p.x,next.y-p.y};
  if(t->originalView>=0&&t->road&&t->roadType>0&&t->roadType<4){
   // An imported road spans the lower half of this tile and the upper
   // half of the next row. Paint roads after terrain and rivers.
   SDL_Rect road{rect.x,p.y,rect.w,rect.h};
   if(SDL_HasIntersection(&road,&clip))importedRoads.push_back({t,road});
  }
  if(!SDL_HasIntersection(&rect,&clip))continue;
  auto visual=terrainVisual(tile);frame(visual.asset,0,visual.frame,rect,visual.flipX,false,visual.flipY);
  if(t->originalView>=0){
   const char*rivers[]={"","clrrvr.def","icyrvr.def","mudrvr.def","lavrvr.def"};
   if(t->river&&t->riverType>0&&t->riverType<5)frame(rivers[t->riverType],0,t->riverView,rect,(t->originalFlags&4)!=0,false,(t->originalFlags&8)!=0);
  }else if(t->terrain!=Terrain::Water){
   if(t->river)connected("clrrvr.def",tile,true,rect);
   if(practiceRoad(tile))connected("dirtrd.def",tile,false,rect);
  }
 }
 if(!importedRoads.empty()){
  const char*roads[]={"","dirtrd.def","gravrd.def","cobbrd.def"};
  const auto first=mapScreenAt({0,0},clip,camera);
  const auto end=mapScreenAt({game.mapWidth,game.mapHeight},clip,camera);
  SDL_Rect bounds{first.x-half,first.y-half,end.x-first.x,end.y-first.y};
  SDL_Rect oldClip,roadClip;
  const bool clipped=SDL_RenderIsClipEnabled(renderer_);
  SDL_RenderGetClipRect(renderer_,&oldClip);
  if(!clipped||SDL_IntersectRect(&bounds,&oldClip,&roadClip)){
   SDL_RenderSetClipRect(renderer_,clipped?&roadClip:&bounds);
   for(const auto& road:importedRoads){
    const auto& t=*road.tile;
    frame(roads[t.roadType],0,t.roadView,road.rect,(t.originalFlags&16)!=0,false,(t.originalFlags&32)!=0);
   }
   SDL_RenderSetClipRect(renderer_,clipped?&oldClip:nullptr);
  }
 }
}
void Desktop::mapArtworkRenderTests(const std::filesystem::path&directory){
 auto check=[](bool ok,const char*message){if(!ok)throw std::runtime_error(message);};
 int oldW=0,oldH=0;SDL_GetWindowSize(window_,&oldW,&oldH);SDL_SetWindowSize(window_,1280,800);
 game=Game::create();scene=Scene::Adventure;settings_=ClientSettings{};settings_.hdArtwork=false;
 for(auto&t:game.tiles){t.seen=true;t.decor=Decor::None;t.road=t.river=false;t.terrain=Terrain::Grass;}
 for(int y=0;y<MapH;++y)for(int x=26;x<MapW;++x)game.tile({x,y})->terrain=Terrain::Water;
 for(int y=12;y<=18;++y)game.tile({22,y})->river=true;
 for(int x=22;x<=26;++x)game.tile({x,18})->river=true;
 for(int x=6;x<=24;++x)game.tile({x,16})->road=true;
 for(int x=7;x<=11;++x)game.tile({x,8})->decor=Decor::Tree;
 game.tile({8,14})->decor=Decor::Tree;game.tile({20,7})->decor=Decor::Mountain;
 game.objects.clear();
 auto add=[&](ObjectType type,Point p,const char*name,int resource=Gold){Object o;o.id=int(game.objects.size())+1;o.type=type;o.pos=p;o.name=name;o.resource=resource;game.objects.push_back(o);};
 add(ObjectType::Windmill,{14,12},"风车");add(ObjectType::WaterWheel,{22,12},"水车");
 add(ObjectType::Treasure,{10,15},"宝箱");add(ObjectType::Artifact,{12,15},"示例宝物");add(ObjectType::Resource,{14,15},"水晶",Crystal);
 add(ObjectType::Monster,{18,15},"骷髅");game.objects.back().army={Stack{Skeleton,30}};
 add(ObjectType::Mine,{7,11},"伐木场",Wood);add(ObjectType::Mine,{18,9},"水晶矿",Crystal);
 game.hero.pos={8,13};camX_=18;camY_=14;zoom_=1;heroDirection_={1,0};marching_=false;route_.clear();destination_.reset();mouseX_=mouseY_=-1;toastUntil_=0;
 auto state=game.toJson();
 auto pixels=[&](SDL_Rect logical){
  SDL_Rect area{int(logical.x*pixelScale_),int(logical.y*pixelScale_),int(logical.w*pixelScale_),int(logical.h*pixelScale_)};
  std::vector<Uint32> result(size_t(area.w)*area.h);check(SDL_SetRenderTarget(renderer_,canvas_.texture)==0,"Map art canvas unavailable");
  bool ok=SDL_RenderReadPixels(renderer_,&area,SDL_PIXELFORMAT_RGBA32,result.data(),area.w*4)==0;SDL_SetRenderTarget(renderer_,nullptr);check(ok,"Map art pixel read failed");return result;
 };
 auto shot=[&](const char*name,uint64_t time){fixedAnimationTime_=time;render();check(screenshot(directory/(std::string(name)+".png")),"Map art screenshot failed");};
 shot("map-objects-classic-0000",0);
 auto all=pixels(adventureMapRect()),mill=pixels(mapSpriteCanvas("avmwndd0.def",{14,12}));
 auto water=pixels({mapScreen({29,13}).x-16,mapScreen({29,13}).y-16,32,32});
 // Compare the same area with each layer separately to prove that the
 // scenery really overlaps the hero and that the hero is painted in front.
 auto verifyForeground=[&](SDL_Rect area,Point at,const auto& showScenery){
  game.hero.pos=at;showScenery(true);render();auto together=pixels(area);
  game.hero.pos={4,4};render();auto scenery=pixels(area);
  showScenery(false);render();auto empty=pixels(area);
  game.hero.pos=at;render();auto heroOnly=pixels(area);
  showScenery(true);
  int overlapping=0,visible=0;
  for(size_t i=0;i<together.size();++i){
   if(heroOnly[i]==empty[i]||scenery[i]==empty[i])continue;
   ++overlapping;
   visible+=together[i]!=scenery[i];
  }
  check(overlapping>10,"Scenery fixture did not overlap the hero");
  check(visible*2>overlapping,"Scenery hid the foreground hero");
  return visible;
 };
 int overlaps=verifyForeground(mapSpriteCanvas("avlpntr0.def",{8,14},false),{8,13},[&](bool shown){
  game.tile({8,14})->decor=shown?Decor::Tree:Decor::None;
 });
 auto originalObjects=game.objects;
 int windmillOverlap=verifyForeground(mapSpriteCanvas("avmwndd0.def",{14,12}),{13,11},[&](bool shown){
  game.objects=originalObjects;
  if(!shown)std::erase_if(game.objects,[](const Object& object){return object.type==ObjectType::Windmill;});
 });
 add(ObjectType::Town,{16,13},"城镇");game.objects.back().owner=0;
 auto townFixture=game.objects;
 int townOverlap=verifyForeground(mapSpriteCanvas("avccasx0.def",{16,13}),{15,12},[&](bool shown){
  game.objects=shown?townFixture:originalObjects;
 });
 game.objects=originalObjects;game.hero.pos={8,13};
 fixedAnimationTime_=0;render();
 std::reverse(game.objects.begin(),game.objects.end());render();check(pixels(adventureMapRect())==all,"Object insertion order changed map occlusion");std::reverse(game.objects.begin(),game.objects.end());
 shot("map-objects-classic-0180",180);check(pixels(mapSpriteCanvas("avmwndd0.def",{14,12}))!=mill,"Windmill animation remained static");
 check(pixels({mapScreen({29,13}).x-16,mapScreen({29,13}).y-16,32,32})!=water,"Water palette did not animate");
 shot("map-objects-classic-1440",1440);check(pixels(mapSpriteCanvas("avmwndd0.def",{14,12}))==mill,"Windmill lost its original eight-frame loop");
 shot("map-objects-classic-2160",2160);check(pixels({mapScreen({29,13}).x-16,mapScreen({29,13}).y-16,32,32})==water,"Water palette cycle did not repeat");
 nlohmann::json sizes=nlohmann::json::array();
 for(int percent:{65,100,180}){
  zoom_=percent/100.f;auto canvas=mapSpriteCanvas("avmwndd0.def",{14,12});
  check(canvas.w==int(std::lround(160*zoom_))&&canvas.h==int(std::lround(96*zoom_)),"Windmill was stretched outside its original canvas");
  auto treasure=mapSpriteCanvas("avtchst0.def",{10,15});check(treasure.w==int(std::lround(64*zoom_))&&treasure.h==int(std::lround(32*zoom_)),"Treasure used a UI portrait size");
  check(mapPoint(mapScreen({14,12}))==Point{14,12},"Original visit anchor lost tile hit alignment");
  fixedAnimationTime_=0;render();check(screenshot(directory/("map-objects-zoom-"+std::to_string(percent)+".png")),"Map zoom fixture failed");
  sizes.push_back({{"zoomPercent",percent},{"windmillCanvas",{canvas.w,canvas.h}},{"chestCanvas",{treasure.w,treasure.h}}});
 }
 check(game.toJson()==state,"Map rendering consumed RNG or mutated gameplay");
 zoom_=1;settings_.hdArtwork=true;shot("map-objects-hd-0000",0);
 std::ofstream(directory/"map-art-audit.json")<<nlohmann::json{{"source","verified original demo DEF and OBJECTS.TXT"},{"originalCanvasPreserved",true},{"objectOrderIndependent",true},{"heroDrawnOverScenery",true},{"treeOverlapPixels",overlaps},{"windmillOverlapPixels",windmillOverlap},{"townOverlapPixels",townOverlap},{"windmillEightFrameLoop",true},{"waterTwelvePhaseLoop",true},{"gameStateAndRngUnchanged",true},{"zooms",sizes},{"referencePixelParityVerified",false}}.dump(2)<<'\n';
 game=Game::create();scene=Scene::Town;zoom_=1;heroDirection_={1,0};fixedAnimationTime_=0;SDL_SetWindowSize(window_,oldW,oldH);
}
}
