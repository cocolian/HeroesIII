#include "h3/renderer.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <stdexcept>
#include <tuple>
namespace h3 {
namespace {
std::string searchFold(std::string text){
 for(auto& c:text)if(static_cast<unsigned char>(c)<128)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
 return text;
}
const char* mapSearchCategory(ObjectType type){
 switch(type){
  case ObjectType::Town:return "城镇";
  case ObjectType::EnemyHero:return "英雄";
  case ObjectType::Mine:return "矿场";
  case ObjectType::Resource:return "资源";
  case ObjectType::Treasure:return "宝箱";
  case ObjectType::Artifact:return "宝物";
  case ObjectType::Monster:return "野怪";
  case ObjectType::Boat:return "船只";
  default:return "地点";
 }
}
}
void Desktop::openMapSearch(){
 if(scene!=Scene::Adventure)return;
 if(mapSearchBackdrop_.texture)SDL_DestroyTexture(mapSearchBackdrop_.texture);
 mapSearchBackdrop_=presentedScene_==Scene::Adventure?copyCanvas():Image{};
 marching_=false;
 scene=Scene::MapSearch;
 focus_=-1;
 mapSearchQuery_.clear();
 mapSearchComposition_.clear();
 updateMapSearch();
 if(!tabletFrontEnd_)SDL_StartTextInput();
}
void Desktop::closeMapSearch(){
 SDL_StopTextInput();
 mapSearchComposition_.clear();
 if(mapSearchBackdrop_.texture)SDL_DestroyTexture(mapSearchBackdrop_.texture);
 mapSearchBackdrop_={};
 scene=Scene::Adventure;
 focus_=-1;
 mouseX_=mouseY_=-1;
}
void Desktop::updateMapSearch(){
 mapSearchResults_.clear();
 const auto query=searchFold(mapSearchQuery_);
 auto append=[&](std::string label,const char* category,Point pos){
  const auto* tile=game.tile(pos);
  if(!tile||!tile->seen)return;
  if(label.empty())label=category;
  if(searchFold(label).find(query)!=std::string::npos||searchFold(category).find(query)!=std::string::npos)
   mapSearchResults_.push_back({std::move(label),category,pos});
 };
 for(const auto& object:game.objects){
  if(object.level!=game.mapLevel||object.ground||object.type==ObjectType::MapEvent)continue;
  if(object.type==ObjectType::EnemyHero&&object.id==game.activeHeroId)continue;
  auto hero=game.heroes.find(object.id);
  append(hero==game.heroes.end()?object.name:shownHeroName(hero->second.value),mapSearchCategory(object.type),object.pos);
 }
 if(!game.imported()||game.heroes.contains(game.activeHeroId))append(shownHeroName(game.hero),"英雄",game.hero.pos);
 std::stable_sort(mapSearchResults_.begin(),mapSearchResults_.end(),[](const auto& a,const auto& b){
  return std::tie(a.label,a.pos.y,a.pos.x)<std::tie(b.label,b.pos.y,b.pos.x);
 });
 mapSearchOffset_=mapSearchSelection_=0;
}
void Desktop::moveMapSearchSelection(int step){
 if(mapSearchResults_.empty())return;
 mapSearchSelection_=std::clamp(mapSearchSelection_+step,0,int(mapSearchResults_.size())-1);
 if(mapSearchSelection_<mapSearchOffset_)mapSearchOffset_=mapSearchSelection_;
 if(mapSearchSelection_>=mapSearchOffset_+MapSearchRows)mapSearchOffset_=mapSearchSelection_-MapSearchRows+1;
 focus_=-1;
}
void Desktop::locateMapSearchResult(){
 if(mapSearchSelection_>=int(mapSearchResults_.size()))return;
 const auto result=mapSearchResults_[mapSearchSelection_];
 closeMapSearch();
 camX_=result.pos.x+.5f;
 camY_=result.pos.y+.5f;
 const auto clamped=mapCamera();
 camX_=clamped[0];camY_=clamped[1];scrollTick_=0;
 say("已定位 "+result.label);
}
void Desktop::mapSearchKey(SDL_Keycode code,SDL_Keymod mod){
 if(code==SDLK_ESCAPE){closeMapSearch();return;}
 if((code==SDLK_BACKSPACE)&&mapSearchComposition_.empty()&&!mapSearchQuery_.empty()){
  size_t last=mapSearchQuery_.size()-1;
  while(last>0&&(static_cast<unsigned char>(mapSearchQuery_[last])&0xC0)==0x80)--last;
  mapSearchQuery_.erase(last);updateMapSearch();return;
 }
 if(!mapSearchComposition_.empty())return;
 if(code==SDLK_RETURN||code==SDLK_KP_ENTER){
  if(tabletFrontEnd_&&SDL_IsScreenKeyboardShown(window_))SDL_StopTextInput();
  else locateMapSearchResult();
  return;
 }
 if(code==SDLK_UP||code==SDLK_DOWN)moveMapSearchSelection(code==SDLK_UP?-1:1);
 if(code==SDLK_PAGEUP||code==SDLK_PAGEDOWN)moveMapSearchSelection(code==SDLK_PAGEUP?-MapSearchRows:MapSearchRows);
 if(code==SDLK_F4||code==SDLK_F11||((mod&KMOD_GUI)&&code==SDLK_f))toggleFullscreen();
}
void Desktop::drawMapSearch(){
 if(!drawSceneContext(mapSearchBackdrop_))adventure();
 buttons_.clear();
 constexpr SDL_Color gold{240,216,150,255},ink{245,231,206,255},muted{192,171,139,255};
 constexpr SDL_Color line{128,98,67,255},inset{43,32,26,255};
 panel(MapSearchBounds);
 text("搜索地图物体",214,69,21,gold);
 text("本层已探索区域",216,100,12,muted);
 const SDL_Rect field{214,121,326,36},clear{547,121,39,36};
 box(field,inset);outline(field,SDL_IsTextInputActive()?gold:line);
 const SDL_Rect edit{221,124,313,30};
 SDL_RenderSetClipRect(renderer_,&edit);
 const auto phrase=mapSearchQuery_+mapSearchComposition_;
 text(phrase.empty()?"输入名称或类别":phrase,edit.x+2,edit.y+7,14,phrase.empty()?muted:ink);
 SDL_RenderSetClipRect(renderer_,nullptr);
 button(field,"",[]{SDL_StartTextInput();},true,true,"输入对象名称或类别");
 button(clear,"×",[this]{mapSearchQuery_.clear();mapSearchComposition_.clear();updateMapSearch();SDL_StartTextInput();},!phrase.empty(),false,"清空搜索");
 box(MapSearchList,inset);outline(MapSearchList,line);
 const int count=int(mapSearchResults_.size());
 if(!count)centerText("没有符合条件的已探索物体",MapSearchList,14,muted);
 for(int row=0;row<MapSearchRows&&mapSearchOffset_+row<count;++row){
  const int index=mapSearchOffset_+row;
  const auto& match=mapSearchResults_[index];
  const SDL_Rect bounds{MapSearchList.x,MapSearchList.y+row*35,MapSearchList.w,34};
  const bool selected=index==mapSearchSelection_;
  if(selected){box(bounds,{90,62,40,255});outline(bounds,gold);}
  else box({bounds.x+2,bounds.y+bounds.h,bounds.w-4,1},line);
  const SDL_Rect name{bounds.x+11,bounds.y+2,248,bounds.h-4};
  SDL_RenderSetClipRect(renderer_,&name);
  text(match.label,name.x,name.y+7,14,selected?gold:ink);
  SDL_RenderSetClipRect(renderer_,nullptr);
  rightText(match.category+"  "+std::to_string(match.pos.x+1)+","+std::to_string(match.pos.y+1),
            {bounds.x+250,bounds.y,bounds.w-261,bounds.h},11,muted);
  button(bounds,"",[this,index]{mapSearchSelection_=index;SDL_StopTextInput();},true,true,match.label+" · "+match.category);
 }
 button({214,455,82,29},"向上",[this]{moveMapSearchSelection(-MapSearchRows);},mapSearchOffset_>0);
 button({504,455,82,29},"向下",[this]{moveMapSearchSelection(MapSearchRows);},mapSearchOffset_+MapSearchRows<count);
 centerText(std::to_string(count)+" 个物体",{310,455,180,29},12,muted);
 button({214,496,130,36},"取消",[this]{closeMapSearch();});
 button({440,496,146,36},"定位到地图",[this]{locateMapSearchResult();},count>0,false,"将视野移到所选物体");
}
void Desktop::mapSearchRenderTests(const std::filesystem::path& directory){
 auto check=[](bool value,const char* message){if(!value)throw std::runtime_error(message);};
 const auto original=game;
 const auto oldCamera=std::array{camX_,camY_,zoom_};
 game=Game::create();
 game.objects.clear();
 game.mapLevels=2;
 game.tiles.resize(size_t(game.mapWidth)*game.mapHeight*2);
 const Point target{22,14},hidden{23,15};
 game.tile(target)->seen=true;
 game.tile(hidden)->seen=false;
 game.objects.push_back({.id=101,.type=ObjectType::Mine,.pos=target,.name="测试矿场"});
 game.objects.push_back({.id=102,.type=ObjectType::Mine,.pos=hidden,.name="迷雾矿场"});
 game.objects.push_back({.id=103,.type=ObjectType::Mine,.pos=target,.name="地下矿场",.level=1});
 game.objects.push_back({.id=104,.type=ObjectType::MapEvent,.pos=target,.name="隐藏事件"});
 scene=Scene::Adventure;camX_=5;camY_=6;zoom_=1;render();
 const auto state=game.toJson();
 const auto originalCamera=mapCamera();
 key(SDLK_SLASH,KMOD_NONE);
 check(scene==Scene::MapSearch,"Map search shortcut is unavailable");
 auto type=[this](const char* query){
  SDL_Event input{};input.type=SDL_TEXTINPUT;SDL_strlcpy(input.text.text,query,sizeof(input.text.text));
  handleEvent(input);
 };
 type("矿场");render();
 check(mapSearchResults_.size()==1&&mapSearchResults_.front().pos==target,
       "Map search exposed fog, another layer or the wrong result");
 check(screenshot(directory/"map-search-filtered.png"),"Map search screenshot failed");
 type("XYZ");render();
 check(mapSearchResults_.empty(),"Empty search still returned a location");
 locateMapSearchResult();
 check(scene==Scene::MapSearch&&game.toJson()==state,"Empty search changed the game");
 check(screenshot(directory/"map-search-empty.png"),"Empty map search screenshot failed");
 key(SDLK_ESCAPE,KMOD_NONE);
 check(scene==Scene::Adventure&&mapCamera()==originalCamera&&game.toJson()==state,"Cancel search changed the map");
 render();openMapSearch();type("矿场");
 key(SDLK_BACKSPACE,KMOD_NONE);
 check(mapSearchQuery_=="矿","Search backspace split a UTF-8 character");
 render();click({510,512},false);
 check(scene==Scene::Adventure&&mapCamera()!=originalCamera&&game.toJson()==state,
       "Locating an object failed or altered the game");
 game=original;
 camX_=oldCamera[0];camY_=oldCamera[1];zoom_=oldCamera[2];
}
void Desktop::adventureSpellPanel(){
 adventure();buttons_.clear();mapDialog({128,70,544,460});centerText("时空之门 · 选择城镇",{150,85,500,40},22,{236,213,130,255});auto towns=game.portalTowns();int pages=std::max(1,(int(towns.size())+5)/6);locationPage_=std::clamp(locationPage_,0,pages-1);
 originalButton({370,475,64,32},"icancel.def",0,[this]{scene=Scene::Adventure;},true,-1,"取消时空之门，不消耗魔法值");
 for(int i=0;i<6&&locationPage_*6+i<int(towns.size());++i){int id=towns[locationPage_*6+i];auto*o=game.objectById(id);const auto&t=game.settlements.at(id);bool occupied=std::any_of(game.heroes.begin(),game.heroes.end(),[&](auto&h){return h.first!=game.activeHeroId&&h.second.level==o->level&&h.second.value.pos==o->pos;});button({162,143+i*48,476,38},o->name+" · "+Factions[t.faction].name+(occupied?"（城门已有英雄）":""),[this,id]{auto error=game.castAdventure(TownPortal,{-1,-1},id);say(error);if(error.empty()){scene=Scene::Adventure;camX_=game.hero.pos.x+.5f;camY_=game.hero.pos.y+.5f;route_.clear();persist();settle();}},!occupied);}
 if(pages>1){button({162,475,90,30},"上一页",[this]{--locationPage_;},locationPage_>0);button({548,475,90,30},"下一页",[this]{++locationPage_;},locationPage_+1<pages);}
}
void Desktop::worldSurvey(){
 adventure();buttons_.clear();mapDialog({55,45,690,510});centerText(Spells[worldSurveySpell_].name,{75,58,650,35},23,{236,213,130,255});int mastery=game.hero.adventureSpellMastery[worldSurveySpell_];bool terrain=worldSurveySpell_==ViewEarth&&mastery==3;float size=std::min(620.f/game.mapWidth,365.f/game.mapHeight);int ox=int(400-game.mapWidth*size/2),oy=110;
 const SDL_Color colors[]={{49,79,25,255},{92,70,46,255},{167,139,83,255},{37,65,106,255},{190,199,209,255},{50,65,42,255},{116,86,54,255},{73,65,60,255},{91,37,22,255},{17,15,14,255}};
 for(int y=0;y<game.mapHeight;++y)for(int x=0;x<game.mapWidth;++x){auto*t=game.tile({x,y});box({ox+int(x*size),oy+int(y*size),int(std::ceil(size)),int(std::ceil(size))},terrain||t->seen?colors[int(t->terrain)]:SDL_Color{0,0,0,255});}
 for(const auto&o:game.objects)if(o.level==game.mapLevel){bool show=worldSurveySpell_==ViewEarth?(o.type==ObjectType::Resource||(mastery>=2&&o.type==ObjectType::Mine)):(o.type==ObjectType::Artifact||(mastery>=2&&o.type==ObjectType::EnemyHero)||(mastery==3&&o.type==ObjectType::Town));if(show)box({ox+int(o.pos.x*size)-1,oy+int(o.pos.y*size)-1,std::max(3,int(size)),std::max(3,int(size))},o.type==ObjectType::Mine?SDL_Color{220,220,220,255}:o.type==ObjectType::EnemyHero?SDL_Color{230,70,60,255}:SDL_Color{245,218,80,255});}
 centerText(worldSurveySpell_==ViewEarth?"金色：资源  白色：矿山":"金色：宝物与城镇  红色：英雄",{80,480,640,24},12,{236,213,130,255});originalButton({370,510,64,32},"iokay.def",0,[this]{scene=Scene::Adventure;},true,-1,"关闭透视地图；探索迷雾保持原有状态");
}
}
