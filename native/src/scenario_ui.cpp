#include "h3/renderer.hpp"
#include <algorithm>
#include <fstream>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace h3 {
namespace {
constexpr SDL_Color GoldColor{236,213,130,255},Muted{189,171,135,255},Green{125,195,111,255};
bool contains(SDL_Rect r,Point p){return p.x>=r.x&&p.y>=r.y&&p.x<r.x+r.w&&p.y<r.y+r.h;}
std::string shortened(const std::string&s,size_t count){size_t glyphs=0;for(size_t i=0;i<s.size();++i)if((static_cast<unsigned char>(s[i])&0xc0)!=0x80&&glyphs++==count)return s.substr(0,i)+"…";return s;}
}
void Desktop::selectMap(int index){
 scenarioHero_=-1;scenarioVideoPreset_=false;selectedMap_=std::clamp(index,0,int(mapLibrary_["entries"].size())-1);mapPage_=selectedMap_/6;mapLevel_=0;focus_=-1;
}
void Desktop::selectScenarioFaction(int faction){
 scenarioFaction_=faction;
 scenarioHero_=-1;
 scenarioVideoPreset_=false;
 focus_=-1;
}
const Desktop::ScenarioOpening* Desktop::scenarioOpening(){
 if(openingPreviewMap_==selectedMap_&&
    (openingPreviewFaction_==scenarioFaction_||(openingPreview_&&openingPreview_->generatedFaction<0)))
  return openingPreview_?&*openingPreview_:nullptr;
 openingPreviewMap_=selectedMap_;
 openingPreviewFaction_=scenarioFaction_;
 openingPreview_.reset();
 const auto& entry=mapLibrary_["entries"][selectedMap_];
 if(selectedMap_==0){
  openingPreview_.emplace();
 }else if(entry.value("playable",false)){
  // The actual importer chooses the starting player, hero and town. Cache
  // its result so the setup page always previews the same identity.
  Game preview;
  std::string error;
  if(preview.importScenario(root_/entry["scenarioFile"].get<std::string>(),error,scenarioFaction_)){
   const int faction=preview.scenarioRules.value("generatedStartingHero",false)?preview.town.faction:-1;
   openingPreview_=ScenarioOpening{std::move(preview.hero),faction};
  }
 }
 return openingPreview_?&*openingPreview_:nullptr;
}
void Desktop::scenarioHeroOption(SDL_Rect card,const ScenarioOpening& opening,bool videoMap){
 const bool canChooseHero=opening.generatedFaction>=0&&!videoMap;
 Hero selected=opening.hero;
 if(videoMap&&scenarioVideoPreset_)heroDefaults(selected,131);
 else if(canChooseHero&&scenarioHero_>=0)heroDefaults(selected,scenarioHero_);
 const std::string label=(canChooseHero?(scenarioHero_<0?"默认英雄 · ":"起始英雄 · "):"固定开局 · ")+shownHeroName(selected);
 if(canChooseHero){
  button(card,"",[this,faction=opening.generatedFaction]{
   const int base=faction*16;
   const int next=scenarioHero_<0?0:scenarioHero_-base+1;
   scenarioHero_=next>=16?-1:base+next;
  },true,false,"点击切换同阵营的起始英雄");
 }else panel(card);
 centerText(label,{card.x+39,card.y,card.w-47,card.h},12,GoldColor);
 heroPortrait(selected,{card.x+7,card.y+1,30,card.h-2});
}
void Desktop::scenario(){
 frontEndBackdrop("gamselb0");
 panel({12,10,776,53});text("开局选项",34,23,21,GoldColor);
 text("选择起始城镇",195,29,13,Muted);
 button({700,22,65,28},"返回",[this]{scene=Scene::Menu;sourceSlot_=-1;});
 for(int f=0;f<FactionCount;++f){
  SDL_Rect r{35+f%3*245,73+f/3*143,235,133};panel(r);
  art("original/"+Factions[f].background,{r.x+3,r.y+3,229,96},{},false);
  button({r.x+3,r.y+101,229,29},Factions[f].name+(f==scenarioFaction_?" · 已选择":""),[this,f]{selectScenarioFaction(f);},true,false,"选择"+Factions[f].name+"作为起始城镇；整张图片和文字均可点击（"+std::to_string(f+1)+"）");
  // The caption retains its layout, while the full illustrated card owns input.
  buttons_.back().rect=r;
  if(f==scenarioFaction_||contains(r,{mouseX_,mouseY_}))outline({r.x-2,r.y-2,r.w+4,r.h+4},f==scenarioFaction_?GoldColor:Muted);
 }
 const auto& entry=mapLibrary_["entries"][selectedMap_];
 const bool playable=entry.value("playable",false);
 const bool videoMap=entry["id"]=="dead-and-buried-1";
 const auto* opening=scenarioOpening();
 const bool canChooseHero=opening&&opening->generatedFaction>=0&&!videoMap;
 auto name=entry["title"].get<std::string>();
 text("当前地图："+shortened(name,28)+(selectedMap_==0?"（可游玩）":playable?"（原图探索）":"（仅预览）"),35,511,12,playable?Green:GoldColor);
 std::string openingNote=selectedMap_==0?"边境练习地图，支持九种起始城镇。":
     canChooseHero?"可为随机开局选择同阵营英雄。":"阵营选项仅影响地图中的随机城镇。";
 if(videoMap&&opening){
  auto hero=opening->hero;
  if(scenarioVideoPreset_)heroDefaults(hero,131);
  openingNote="开局英雄 · "+shownHeroName(hero);
  heroPortrait(hero,{275,523,30,25});
 }
 text(openingNote,35,531,11,Muted);
 button({525,510,225,40},playable?(selectedMap_==0?"开始游戏":"开始原图探索"):"暂不支持开始",[this]{startScenario();},playable,false,selectedMap_==0?"使用所选城镇开始边境练习地图（Enter）":"载入真实地图、原始对象与开局；可探索、拾取、占矿和战斗。部分剧情与英雄能力尚未完整支持（Enter）");
 if(videoMap){
  button({275,551,235,27},scenarioVideoPreset_?"视频开局 · 已选":"视频开局 · 元素城 / 200%",[this]{selectScenarioFaction(8);scenarioVideoPreset_=true;},true,false,"按视频选用元素城与鲁雄，以 200% 难度零资源开局");
 }else if(opening)scenarioHeroOption({275,551,235,27},*opening,false);
 const char*levels[]={"简单 · 50%","普通 · 100%","困难 · 130%","专家 · 160%","不可能 · 200%"};
 if(selectedMap_==0)centerText("难度 · 练习地图固定",{525,551,225,27},12,Muted);
 else button({525,551,225,27},"难度："+std::string(levels[scenarioVideoPreset_?4:scenarioDifficulty_]),[this]{scenarioVideoPreset_=false;scenarioDifficulty_=(scenarioDifficulty_+1)%5;},true,false,"切换五档难度；开局资源和电脑收入随难度变化");
 button({35,551,220,27},"选择场景",[this]{mapsFromMenu_=mapsAdvanced_=false;scene=Scene::Maps;mapPage_=selectedMap_/6;focus_=-1;},true,false,"打开场景列表");
}
void Desktop::mapOpeningOptions(){
 const auto& entry=mapLibrary_["entries"][selectedMap_];
 const auto* opening=scenarioOpening();
 if(!opening){
  text("当前场景没有可用的开局设置。",34,75,13,Muted,318);
  return;
 }
 text(selectedMap_==0?"起始城镇":"随机城镇阵营偏好",34,68,15,GoldColor);
 for(int faction=0;faction<FactionCount;++faction){
  const SDL_Rect choice{28+(faction%3)*111,108+(faction/3)*63,103,48};
  button(choice,Factions[faction].name,[this,faction]{
   if(faction!=scenarioFaction_)selectScenarioFaction(faction);
  });
  if(faction==scenarioFaction_)outline(choice,GoldColor);
 }
 if(selectedMap_!=0)text("可用阵营由场景规则决定。",34,300,12,Muted);
 text("起始英雄",34,345,15,GoldColor);
 const bool videoMap=entry["id"]=="dead-and-buried-1";
 scenarioHeroOption({28,377,326,37},*opening,videoMap);
 if(videoMap)button({28,433,326,39},scenarioVideoPreset_?"视频开局 · 已选":"视频开局 · 元素城 / 200%",[this]{
  selectScenarioFaction(8);scenarioVideoPreset_=true;
 },true,false,"按视频预设开始场景");
}
void Desktop::leaveMapLibrary(){
 if(mapsAdvanced_)mapsAdvanced_=false;
 else{
  scene=mapsFromMenu_?Scene::Menu:Scene::Scenario;
  mapsFromMenu_=false;
  sourceSlot_=-1;
 }
 focus_=-1;
}
void Desktop::mapLibrary(){
 if(!frontEndBackdrop("gamselb1"))frontEndBackdrop("gamselb0");
 if(!frontEndImage("gselpop1",{399,7,370,585}))panel({399,7,370,585});
 panel({10,10,370,533});text(mapsAdvanced_?"高级选项":"选择场景",34,22,22,GoldColor);
 button({700,22,65,28},"返回",[this]{leaveMapLibrary();});
 const auto&entries=mapLibrary_["entries"];
 if(mapsAdvanced_)mapOpeningOptions();
 else{
  text("场景名称",34,60,12,Muted);rightText("地图尺寸",{282,53,74,24},11,Muted);
  box({28,78,332,1},{161,134,81,255});
  int pages=(int(entries.size())+5)/6;
  for(int row=0;row<6;++row){
   int index=mapPage_*6+row;if(index>=int(entries.size()))break;const auto&item=entries[index];
   SDL_Rect r{28,82+row*58,332,53};
   const bool selected=index==selectedMap_;
   box(r,selected?SDL_Color{87,69,39,255}:row%2?SDL_Color{49,38,29,235}:SDL_Color{40,31,24,235});
   box({r.x,r.y+r.h-1,r.w,1},{108,95,64,255});
   if(selected){outline(r,GoldColor);box({r.x,r.y,3,r.h},GoldColor);}
   text(shortened(item["title"],24),r.x+11,r.y+7,14,GoldColor,228);
   text(shortened(item["variant"],29),r.x+11,r.y+31,10,Muted,223);
   rightText(std::to_string(item["width"].get<int>())+"×"+std::to_string(item["height"].get<int>()),
             {r.x+246,r.y+3,74,25},11,selected?GoldColor:Muted);
   button(r,"",[this,index]{selectMap(index);},true,true,item["title"].get<std::string>()+"："+(index==0?"可开始练习地图":"选择真实地图并开始探索；仍有未实现的原版规则"));
  }
  button({35,443,80,28},"上一页",[this]{--mapPage_;focus_=-1;},mapPage_>0);
  centerText(std::to_string(mapPage_+1)+" / "+std::to_string(pages),{119,444,126,26},13);
  button({250,443,80,28},"下一页",[this]{++mapPage_;focus_=-1;},mapPage_+1<pages);
  text(std::to_string(entries.size())+" 个场景",35,490,12,Muted,300);
 }
 const auto&item=entries[selectedMap_];
 text(shortened(item["title"],36),414,89,16,GoldColor,340);
 text(std::to_string(item["width"].get<int>())+"×"+std::to_string(item["height"].get<int>())+" · "+(item["levels"].get<int>()==2?"双层":"单层")+" · "+shortened(item["author"],24),414,116,10,Muted);
 SDL_Rect preview{453,135,226,226};box(preview,{13,13,11,255});
 if(selectedMap_==0){
  static const auto practice=Game::create();
  const int tileSize=std::min(preview.w/MapW,preview.h/MapH);
  const int left=preview.x+(preview.w-MapW*tileSize)/2,top=preview.y+(preview.h-MapH*tileSize)/2;
  for(int y=0;y<MapH;++y)for(int x=0;x<MapW;++x){const auto&t=*practice.tile({x,y});SDL_Color color=t.terrain==Terrain::Water?SDL_Color{35,77,135,255}:t.terrain==Terrain::Sand?SDL_Color{210,182,120,255}:t.terrain==Terrain::Dirt?SDL_Color{116,82,48,255}:SDL_Color{64,114,48,255};if(t.river)color={62,117,158,255};if(t.road)color={160,127,76,255};box({left+x*tileSize,top+y*tileSize,tileSize,tileSize},color);}
 }else{
  const auto&previews=item["previews"];mapLevel_=std::clamp(mapLevel_,0,int(previews.size())-1);art(previews[mapLevel_],preview,{},false);
 }
 outline(preview,{140,115,65,255});
 const std::string description=item.value("description",std::string{});
 const SDL_Rect descriptionBounds{414,369,342,54};
 if(!description.empty()&&SDL_RenderSetClipRect(renderer_,&descriptionBounds)==0){
  text(shortened(description,120),416,374,11,Muted,337);
  SDL_RenderSetClipRect(renderer_,nullptr);
 }
 for(int level=0;level<item["levels"].get<int>();++level)button({409+level*98,428,92,22},(level==0?"地上":"地下")+std::string(level==mapLevel_?" · 当前":""),[this,level]{mapLevel_=level;focus_=-1;},true,false,level==0?"预览地上层地形；图中不包含物件和事件":"预览地下层地形；图中不包含物件和事件");
 text(selectedMap_==0?"难度 · 练习地图固定":"难度",420,468,13,GoldColor);
 const char* difficulty[]={"50%","100%","130%","160%","200%"};
 for(int index=0;selectedMap_!=0&&index<5;++index){
  SDL_Rect r{508+index*32,456,30,63};
  centerText(difficulty[index],{r.x,r.y+49,r.w,14},9,GoldColor);
  button(r,"",[this,index]{scenarioVideoPreset_=false;scenarioDifficulty_=index;},
         true,true,"场景难度 "+std::string(difficulty[index])+"：直接选择，不改变当前游戏");
  if(index==(scenarioVideoPreset_?4:scenarioDifficulty_))outline(r,GoldColor);
 }
 if(toastUntil_>SDL_GetTicks64()&&toast_.starts_with("地图载入失败：")){
  panel({408,346,349,73});
  text(shortened(toast_,110),421,357,12,{235,182,150,255},323);
 }
#ifdef __IPHONEOS__
 button({35,549,220,31},"地图文件已内置",[]{},false,false,"iPad 不支持在访达中打开应用内地图目录");
#else
 button({35,549,220,31},"打开社区地图目录",[this]{
  auto path=(root_/"maps/community").string();std::string url="file://";constexpr char hex[]="0123456789ABCDEF";
  for(unsigned char c:path){if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='/'||c=='-'||c=='_'||c=='.')url+=char(c);else{url+='%';url+=hex[c>>4];url+=hex[c&15];}}
  if(SDL_OpenURL(url.c_str())!=0)say("无法打开地图目录："+std::string(SDL_GetError()));
 },true,false,"在访达中查看安装包内已下载的原始 H3M 文件");
#endif
 button({413,543,117,34},mapsAdvanced_?"场景列表":"高级选项",[this]{mapsAdvanced_=!mapsAdvanced_;focus_=-1;});
 if(mapsFromMenu_){
  button({535,543,217,34},"开始游戏",[this]{startScenario();},item.value("playable",false),false,"以右侧所选难度开始");
 }else button({535,543,217,34},selectedMap_==0?"使用练习地图":"选择此地图",[this]{scene=Scene::Scenario;focus_=-1;},item.value("playable",false),false,"选择场景后进入开局选项");
}
void Desktop::startScenario(){
 const auto&entry=mapLibrary_["entries"][selectedMap_];if(!entry.value("playable",false))return;
 showLoading(2);
 Game candidate;if(selectedMap_==0)candidate=Game::create(1999,scenarioFaction_);else{std::string error;if(!candidate.importScenario(root_/entry["scenarioFile"].get<std::string>(),error,scenarioFaction_,scenarioVideoPreset_?131:scenarioHero_,scenarioVideoPreset_?4:scenarioDifficulty_)){say("地图载入失败："+error);return;}}
 showLoading(20);
 mapsFromMenu_=mapsAdvanced_=false;menuView_=MenuView::Main;sessionActive_=true;
 heroListPage_=townListPage_=0;game=std::move(candidate);visitPopup_.reset();heroDirection_={1,0};battleMotion_.clear();autoCombat_=false;camX_=game.hero.pos.x+.5f;camY_=game.hero.pos.y+.5f;scene=Scene::Adventure;route_.clear();destination_.reset();marching_=false;pendingSpell_=sacrificeTarget_=-1;buildPage_=0;sourceSlot_=-1;recruitUnit_=game.town.faction*14;toastUntil_=0;toast_.clear();mouseX_=mouseY_=-1;scrollTick_=0;mouseLeftDown_=minimapDragging_=drag_=false;armyDrag_.reset();focus_=-1;nativePointer_.reset();persist();settle();
}
void Desktop::scenarioPreview(const std::filesystem::path&directory){
 std::filesystem::create_directories(directory);saveDir_=directory/"test-saves";scenarioRenderTests(directory);std::cout<<"Scenario cards and downloaded map library passed\n";
}
void Desktop::referenceScenarioPreview(const std::filesystem::path& path,const std::filesystem::path& directory){
 Game original;std::string error;
 if(!original.importScenario(path,error))throw std::runtime_error("Reference map: "+error);
 std::filesystem::create_directories(directory);
 SDL_SetWindowSize(window_,1133,744);
 cancelPointer();fixedAnimationTime_=1000;settings_.hdArtwork=false;preferOriginalHeroArt_=true;
 game=original;camX_=game.hero.pos.x+.5f;camY_=game.hero.pos.y+.5f;zoom_=1;
 nlohmann::json audit={{"scenario",game.scenarioName},{"dimensions",{game.mapWidth,game.mapHeight,game.mapLevels}},
  {"sourceSha256",game.scenarioRules["sourceSha256"]},{"originHeroTile",{game.hero.pos.x,game.hero.pos.y,game.mapLevel}},
  {"referenceBuild","VCMI iPad 1.7.5"},{"deviceComparison","manual"},{"artwork","classic"},{"nativePreviewFiles",nlohmann::json::array()}};
 auto shot=[&](Scene view,const char* name){
  scene=view;render();
  if(!screenshot(directory/name))throw std::runtime_error(std::string("Reference capture failed: ")+name);
  audit["nativePreviewFiles"].push_back(name);
 };
 shot(Scene::Adventure,"adventure.png");
 if(game.hasTown()){
  const auto* town=game.objectAt(game.town.pos);
  if(town&&town->type==ObjectType::Town)
   audit["townTile"]={town->pos.x,town->pos.y,town->level};
  shot(Scene::Town,"town.png");
 }
 // Use a real encounter on the opening map layer, but start it without any
 // travel or turns. The screenshot is a layout reference, not a playthrough.
 const Object* enemy=nullptr;int distance=0;
 for(const auto& object:game.objects){
  if(object.type!=ObjectType::Monster||object.level!=game.mapLevel||
     std::none_of(object.army.begin(),object.army.end(),[](const Stack& s){return !s.empty();}))continue;
  int next=std::abs(object.pos.x-game.hero.pos.x)+std::abs(object.pos.y-game.hero.pos.y);
  if(!enemy||next<distance){enemy=&object;distance=next;}
 }
 if(enemy){
  const int id=enemy->id;const Point target=enemy->pos;const int level=enemy->level;
  game.startBattle(id);
  if(game.battle){
   audit["battleTargetTile"]={target.x,target.y,level};
   shot(Scene::Battle,"battle.png");
  }
 }
 std::ofstream report(directory/"reference.json");
 if(!(report<<audit.dump(2)<<'\n'))throw std::runtime_error("Could not write reference audit");
 std::cout<<"Reference preview: "<<original.scenarioName<<" ("<<audit["nativePreviewFiles"].size()<<" scenes)\n";
}
void Desktop::scenarioRenderTests(const std::filesystem::path&directory){
 auto check=[](bool ok,const char*message){if(!ok)throw std::runtime_error(message);};
 int oldW,oldH;SDL_GetWindowSize(window_,&oldW,&oldH);auto previous=settings_;uint64_t clock=1000;
 auto reset=[&]{cancelPointer();battleMotion_.clear();game=Game::create();scene=Scene::Scenario;settings_=ClientSettings{};mapsFromMenu_=mapsAdvanced_=false;sessionActive_=false;scenarioFaction_=0;scenarioDifficulty_=1;selectMap(0);visitPopup_.reset();route_.clear();destination_.reset();marching_=autoCombat_=false;focus_=-1;mouseX_=mouseY_=-1;toastUntil_=0;fixedAnimationTime_=clock+=1000;};
 auto raw=[&](Point p){int w,h;SDL_GetWindowSize(window_,&w,&h);auto layout=displayLayout(w,h,w,h,false);return Point{int(std::lround(layout.pointX+(p.x+.5)*layout.pointScale)),int(std::lround(layout.pointY+(p.y+.5)*layout.pointScale))};};
 auto pointer=[&](Uint32 type,Point p){p=raw(p);SDL_Event e{};e.type=type;e.button.button=SDL_BUTTON_LEFT;e.button.x=p.x;e.button.y=p.y;handleNativeEvent(e,true);};
 auto tap=[&](Point p){pointer(SDL_MOUSEBUTTONDOWN,p);pointer(SDL_MOUSEBUTTONUP,p);};
 auto shot=[&](const std::string&name){toastUntil_=0;render();check(screenshot(directory/("selection-"+name+".png")),"Scenario screenshot failed");};
 nlohmann::json selections=nlohmann::json::array();
 for(auto size:{Point{640,480},Point{1512,982},Point{2390,1658}}){
  SDL_SetWindowSize(window_,size.x,size.y);reset();
  for(int faction=0;faction<FactionCount;++faction){
   scene=Scene::Scenario;render();auto before=game.toJson();Point picture{35+faction%3*245+110,73+faction/3*143+45};
   pointer(SDL_MOUSEBUTTONDOWN,picture);check(scenarioFaction_==(faction?faction-1:0),"Card selection triggered on pointer down");pointer(SDL_MOUSEBUTTONUP,picture);
   check(scenarioFaction_==faction&&game.toJson()==before,"Full card image did not select its faction or changed the game");
   if(size.x==1512)shot("faction-"+std::to_string(faction));
   render();tap({630,530});check(scene==Scene::Adventure&&game.town.faction==faction&&game.hero.army[0].unit==faction*14,"Selected faction was lost when starting the map");
   selections.push_back({{"window",{size.x,size.y}},{"faction",faction},{"imageClick",true},{"startedWithCorrectTownAndArmy",true}});
  }
 }
 SDL_SetWindowSize(window_,1280,800);reset();render();pointer(SDL_MOUSEBUTTONDOWN,{390,120});pointer(SDL_MOUSEBUTTONUP,{635,120});check(scenarioFaction_==0,"Dragging off a card selected another faction");
 tap({390,319});check(scenarioFaction_==4,"Caption click no longer selects a town");
 key(SDLK_9,KMOD_NONE);check(scenarioFaction_==8,"Number shortcut did not select the ninth faction");
 render();tap({120,562});check(scene==Scene::Maps,"Downloaded-map entry is missing from town selection");
 shot("library-practice");auto state=game.toJson();nlohmann::json maps=nlohmann::json::array();
 tap({584,475});check(scenarioDifficulty_==1&&game.toJson()==state,"Practice map exposed difficulty settings it cannot use");
 selectMap(1);render();tap({584,475});check(scenarioDifficulty_==2&&game.toJson()==state,"Scenario difficulty selector changed gameplay before starting");
 render();tap({551,475});check(scenarioDifficulty_==1,"Direct difficulty selector could not restore Normal");
 check(mapLibrary_["entries"].size()==16,"Runtime catalog omitted downloaded maps");
 for(int index=1;index<int(mapLibrary_["entries"].size());++index){
  mapPage_=index/6;render();tap({130,82+(index%6)*58+22});check(selectedMap_==index,"Map row could not be selected");
  const auto&entry=mapLibrary_["entries"][index];auto file=root_/entry["file"].get<std::string>();check(std::filesystem::is_regular_file(file),"Downloaded H3M was not included with the game");
  for(int level=0;level<entry["levels"].get<int>();++level){render();tap({410+level*98,447});check(mapLevel_==level,"Map layer switch did not select its level");shot("map-"+std::to_string(index)+"-"+std::to_string(level));}
  render();check(buttons_.back().enabled,"Imported community map remained disabled");tap({630,560});check(scene==Scene::Scenario&&game.toJson()==state,"Map selection changed gameplay before starting");
  render();
  const auto* opening=scenarioOpening();
  check(opening&&heroAppearance(opening->hero),"Built-in map opening is missing its Fengshen appearance");
  const auto expectedHero=opening->hero;
  const bool wayfarer=entry["id"]=="wayfarer-1";
  if(wayfarer){
   check(opening->generatedFaction<0&&heroDisplayName(expectedHero)=="闻仲","Wayfarer's fixed setup did not show Wen Zhong");
   tap({390,564});
   check(scenarioHero_<0&&game.toJson()==state,"Fixed opening accepted an independent hero selection");
   shot("wayfarer-opening");
  }
  tap({630,530});
  for(int acknowledgement=0;scene==Scene::Visit&&acknowledgement<5;++acknowledgement){render();key(SDLK_RETURN,KMOD_NONE);}
  check(scene==Scene::Adventure&&game.imported()&&game.scenarioId==entry["id"].get<std::string>()&&game.mapWidth==entry["width"]&&game.mapHeight==entry["height"]&&game.validate(),"Community start failed or substituted the practice map");
  check(game.hero.originalId==expectedHero.originalId&&game.hero.name==expectedHero.name&&
        heroDisplayName(game.hero)==heroDisplayName(expectedHero),"Opening preview did not match the hero on the map");
  shot("started-map-"+std::to_string(index));
  if(wayfarer){
   check(game.hero.originalId==0&&game.hero.name=="约克"&&game.hero.pos==Point{3,39}&&game.hero.xp==655,"Wayfarer reskin replaced the original hero");
   scene=Scene::Hero;shot("wayfarer-hero");
  }
  maps.push_back({{"id",entry["id"]},{"selected",true},{"originalFileExists",true},{"layers",entry["levels"]},{"playable",true},{"mode","original-exploration"},{"nativeObjects",game.objects.size()},{"nativeDecorations",game.decorations.size()},{"sourceHeroId",game.hero.originalId},{"sourceHeroName",game.hero.name},{"displayHeroName",heroDisplayName(game.hero)}});
  game=Game::create();scene=Scene::Maps;
 }
 key(SDLK_ESCAPE,KMOD_NONE);check(scene==Scene::Scenario,"Map list Escape opened the wrong screen");render();check(buttons_[10].enabled,"Scenario start remained disabled after importing maps");
 auto original=mapLibrary_["entries"][selectedMap_]["scenarioFile"];mapLibrary_["entries"][selectedMap_]["scenarioFile"]="assets/demo/scenarios/missing.json";key(SDLK_RETURN,KMOD_NONE);check(scene==Scene::Scenario&&game.toJson()==state&&!toast_.empty(),"Failed map load replaced the current game");mapLibrary_["entries"][selectedMap_]["scenarioFile"]=original;shot("community-start-enabled");
 render();tap({120,562});selectMap(0);render();tap({630,560});check(scene==Scene::Scenario,"Practice map could not be selected again");render();key(SDLK_RETURN,KMOD_NONE);check(scene==Scene::Adventure&&game.town.faction==8,"Practice map could not start after browsing community maps");
 scene=Scene::Maps;selectMap(0);render();SDL_Event wheel{};wheel.type=SDL_MOUSEWHEEL;wheel.wheel.y=-1;handleEvent(wheel);check(mapPage_==1,"Map list did not scroll to next page");key(SDLK_PAGEDOWN,KMOD_NONE);check(selectedMap_==6&&mapPage_==1,"Map page shortcut did not move selection");
 const auto& entries=mapLibrary_["entries"];
 const auto sevenLakes=std::find_if(entries.begin(),entries.end(),[](const auto& entry){return entry["id"]=="seven-lakes-1";});
 check(sevenLakes!=entries.end(),"Advanced options test needs Seven Lakes");
 const int selected=int(sevenLakes-entries.begin());
 selectMap(selected);mapsFromMenu_=true;menuView_=MenuView::NewGame;
 const auto beforeOptions=game.toJson();
 render();tap({472,560});check(mapsAdvanced_&&scene==Scene::Maps,"Advanced options left the scenario screen");
 render();tap({190,190});check(scenarioFaction_==4,"Advanced faction choice failed");
 render();tap({160,393});check(scenarioHero_==64,"Advanced hero choice failed for a generated opener");
 render();tap({584,475});check(scenarioDifficulty_==2,"Shared difficulty did not remain accessible from advanced options");
 shot("advanced-panel");
 key(SDLK_ESCAPE,KMOD_NONE);
 check(scene==Scene::Maps&&!mapsAdvanced_&&selectedMap_==selected&&scenarioFaction_==4&&scenarioHero_==64&&
       scenarioDifficulty_==2&&game.toJson()==beforeOptions,"Returning to the scenario list discarded opening settings");
 auto& entry=mapLibrary_["entries"][selectedMap_];const auto mapFile=entry["scenarioFile"];
 entry["scenarioFile"]="assets/demo/scenarios/missing.json";
 render();tap({630,560});render();
 check(scene==Scene::Maps&&toast_.starts_with("地图载入失败：")&&game.toJson()==beforeOptions,
       "Direct scene start hid the load failure or changed active gameplay");
 check(screenshot(directory/"selection-map-load-error.png"),"Map load error screenshot failed");
 entry["scenarioFile"]=mapFile;
 tap({630,560});check(scene==Scene::Adventure&&game.hero.originalId==64&&game.town.faction==4&&
                      game.scenarioRules["difficulty"]==2,"Advanced settings were lost when starting the scenario");
 game=Game::create();auto beforeDialog=game.toJson();visitPopup_=AdventureVisit{ObjectType::Site,"长地图事件","第一段：请阅读地图线索。\n第二段：英雄需要先完成任务。\n第三段：原图的事件文字应当能够完整翻页阅读。\n第四段：抵达地下层后，可以通过通道返回地上。\n第五段：确认关闭窗口后，再继续探索和战斗。"};scene=Scene::Visit;focus_=-1;render();check(buttons_.size()==3&&buttons_[1].enabled,"Long map events did not offer a next page");shot("long-event-first");tap({548,385});render();check(visitPage_==1,"Map event next-page button did not advance");shot("long-event-next");key(SDLK_RETURN,KMOD_NONE);check(scene==Scene::Adventure&&!visitPopup_&&game.toJson()==beforeDialog,"Enter did not acknowledge a paginated map event cleanly");
 visitPopup_=AdventureVisit{ObjectType::Artifact,artifactName(7),"获得了宝物。"};
 visitPopup_->artifact=7;scene=Scene::Visit;focus_=-1;shot("original-artifact-reward");
 check(artifactEffectText(7)=="攻击 +2"&&buttons_.size()==1,"Artifact reward lacks its original effect or has unintended actions");
 tap({400,420});check(scene==Scene::Adventure&&!visitPopup_&&game.toJson()==beforeDialog,
                     "Acknowledging a treasure popup applied a reward a second time");
 {
  Game fixture;std::string error;
  if(!fixture.importScenario(root_/"assets/demo/scenarios/seven-lakes-1.json",error))throw std::runtime_error("Chest UI fixture failed: "+error);
  std::erase_if(fixture.objects,[](const auto& object){return object.type==ObjectType::Monster;});
  Object chest;chest.id=50000;chest.name="宝箱";chest.type=ObjectType::Treasure;chest.sourceClass=101;
  chest.pos=chest.anchor=fixture.hero.pos;chest.level=fixture.mapLevel;chest.amount=1500;fixture.objects.push_back(chest);
  game=std::move(fixture);scene=Scene::Adventure;game.visit(chest.id);settle();render();
  auto unpaid=game.toJson();
  check(scene==Scene::Treasure&&!buttons_.back().enabled,"Chest started with a preconfirmed reward");
  key(SDLK_ESCAPE,KMOD_NONE);tap({400,418});check(game.toJson()==unpaid,"Closing or tapping before choice paid a reward");
  tap({477,325});render();check(treasureSelection_==1&&buttons_.back().enabled&&game.toJson()==unpaid,"Choosing reward paid before confirmation");
  shot("chest-gold-or-experience");
  const int xp=game.hero.xp,expected=game.experienceAward(1000),coins=game.resources[Gold];
  tap({400,418});
  check(!game.pendingTreasure()&&!game.objectById(chest.id)&&game.hero.xp==xp+expected&&game.resources[Gold]==coins,
        "Confirming experience did not consume exactly one chest reward");
 }
 game=Game::create();game.objects.clear();for(auto&t:game.tiles){t.seen=true;t.decor=Decor::None;t.terrain=Terrain::Grass;t.road=t.river=false;}game.hero.pos={18,14};game.hero.onBoat=true;scene=Scene::Adventure;camX_=18.5f;camY_=14.5f;zoom_=1;heroDirection_={1,0};route_.clear();destination_.reset();mouseX_=mouseY_=-1;shot("boat-flag-blue");
 auto center=mapScreen(game.hero.pos);SDL_Rect area{int((center.x-48)*pixelScale_),int((center.y-48)*pixelScale_),int(96*pixelScale_),int(64*pixelScale_)};std::vector<Uint8>pixels(size_t(area.w)*area.h*4);check(SDL_SetRenderTarget(renderer_,canvas_.texture)==0,"Boat color canvas unavailable");bool read=SDL_RenderReadPixels(renderer_,&area,SDL_PIXELFORMAT_RGBA32,pixels.data(),area.w*4)==0;SDL_SetRenderTarget(renderer_,nullptr);check(read,"Boat flag pixels unavailable");int bluePixels=0;for(size_t i=0;i<pixels.size();i+=4)bluePixels+=pixels[i]<24&&pixels[i+1]<24&&pixels[i+2]>120;check(bluePixels>20,"Embarked hero flag did not match friendly blue ownership");
 std::ofstream(directory/"scenario-selection-audit.json")<<nlohmann::json{{"townSelections",selections},{"wholeCardAndCaption",true},{"dragOffCancels",true},{"numberShortcuts",true},{"downloadedMaps",maps},{"originalMapsStartWithoutSubstitution",true},{"failedLoadKeepsGame",true},{"practiceMapSelectableAfterBrowsing",true},{"pagingAndLayers",true},{"boatFlagBlue",true},{"boatFlagBluePixels",bluePixels}}.dump(2)<<'\n';
 reset();SDL_SetWindowSize(window_,oldW,oldH);settings_=previous;scene=Scene::Town;fixedAnimationTime_=0;
}

}
