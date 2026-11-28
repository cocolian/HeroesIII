#include "h3/renderer.hpp"
#include "scenario_icons.hpp"
#include <algorithm>
#include <fstream>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace h3 {
namespace {
constexpr SDL_Color GoldColor{236,213,130,255},Muted{189,171,135,255};
constexpr SDL_Color Bronze{185,145,74,255},PanelEdge{81,93,131,255};
constexpr SDL_Color Indigo{31,44,78,255},Inset{27,40,74,255},DeepInset{20,32,60,255},Selected{61,80,125,255};
constexpr SDL_Color ListInk{225,228,235,255},ListMuted{171,183,209,255};
constexpr SDL_Rect MapListToggle{228,20,136,36};
constexpr const char* SeatNames[]={"红","蓝","褐","绿","橙","紫","青","粉"};
constexpr SDL_Color SeatColors[]={{178,62,55,255},{72,121,204,255},{160,127,89,255},{70,151,84,255},
                                 {202,117,59,255},{137,90,168,255},{57,151,152,255},{188,105,144,255}};
constexpr SDL_Rect ScenarioDifficultyControl{455,467,53,63};
constexpr int ScenarioDifficultyStep=56;
constexpr const char* DifficultyNames[]={"简单","普通","困难","专家","极难"};
constexpr const char* DifficultyRates[]={"50%","100%","130%","160%","200%"};
bool contains(SDL_Rect r,Point p){return p.x>=r.x&&p.y>=r.y&&p.x<r.x+r.w&&p.y<r.y+r.h;}
std::string shortened(const std::string&s,size_t count){size_t glyphs=0;for(size_t i=0;i<s.size();++i)if((static_cast<unsigned char>(s[i])&0xc0)!=0x80&&glyphs++==count)return s.substr(0,i)+"…";return s;}
int mapSize(const nlohmann::json& entry){
 const int extent=std::max(entry["width"].get<int>(),entry["height"].get<int>());
 return 36*((std::clamp(extent,1,144)+35)/36);
}
std::string mapSizeName(int tiles){
 switch(tiles){
  case 0:return "全部";
  case 36:return "小";
  case 72:return "中";
  case 108:return "大";
  case 144:return "特大";
  default:return std::to_string(tiles);
 }
}
std::string mapDimensions(const nlohmann::json& entry){
 return std::to_string(entry["width"].get<int>())+"×"+std::to_string(entry["height"].get<int>());
}
std::string scenarioVictory(const nlohmann::json& rule){
 const auto details=rule.value("details",nlohmann::json::object());
 const int type=rule.value("type",255);
 std::string text;
 switch(type){
  case 5:text="击败指定英雄";break;
  case 6:text=std::string("占领")+(details.value("coordinates",nlohmann::json::object()).value("z",0)==1?"地下":"地上")+"指定城镇";break;
  case 7:text="击败指定野外部队";break;
  case 8:text="占领所有野外生物巢穴";break;
  case 9:text="占领所有矿场";break;
  case 10:text="将"+artifactName(details.value("artifact_type",-1))+"送至指定城镇";break;
  case 11:text="击败所有野外部队";break;
  case 255:return "击败所有敌人";
  default:return "特殊胜利条件尚未支持";
 }
 if(details.value("allow_normal_win",0))text+="，或击败所有敌人";
 return text;
}
std::string scenarioLoss(const nlohmann::json& rule){
 switch(rule.value("type",255)){
  case 0:return "失去指定城镇";
  case 1:return "失去指定英雄";
  case 2:return "在第 "+std::to_string(rule.value("details",nlohmann::json::object()).value("days",0))+" 天结束前未获胜";
  case 255:return "失去所有城镇和英雄";
  default:return "特殊失败条件尚未支持";
 }
}
void scenarioSeatFlag(SDL_Renderer* renderer,SDL_FRect bounds,int seat,bool local){
 using scenario_icons::fillConvex;
 const auto cloth=SeatColors[seat];
 const SDL_Color light{Uint8((cloth.r*3+255)/4),Uint8((cloth.g*3+255)/4),Uint8((cloth.b*3+255)/4),255};
 fillConvex(renderer,bounds,{{7,4},{10,6},{10,27},{7,29}},Bronze);
 fillConvex(renderer,bounds,{{10,6},{26,7},{23,13},{26,18},{10,17}},cloth);
 fillConvex(renderer,bounds,{{10,6},{26,7},{24,10},{10,9}},light);
 if(local)fillConvex(renderer,bounds,{{4,28},{13,28},{15,32},{2,32}},GoldColor);
}
void scenarioConditionMark(SDL_Renderer* renderer,SDL_FRect bounds,bool victory,int type){
 using scenario_icons::fillConvex;
 const SDL_Color accent=victory?GoldColor:SDL_Color{232,133,125,255};
 fillConvex(renderer,bounds,{{3,6},{11,2},{24,2},{29,7},{29,22},{23,29},{9,29},{3,23}},accent);
 fillConvex(renderer,bounds,{{5,7},{12,4},{23,4},{27,8},{27,21},{22,27},{10,27},{5,22}},Indigo);
 if(victory&&(type==6||type==8||type==9)){
  fillConvex(renderer,bounds,{{10,18},{22,18},{22,23},{10,23}},accent);
  fillConvex(renderer,bounds,{{10,11},{13,11},{13,20},{10,20}},accent);
  fillConvex(renderer,bounds,{{19,11},{22,11},{22,20},{19,20}},accent);
 }else if(victory&&type==10){
  fillConvex(renderer,bounds,{{16,6},{24,13},{16,24},{8,13}},accent);
  fillConvex(renderer,bounds,{{16,9},{20,13},{16,17},{12,13}},Indigo);
 }else if(victory){
  fillConvex(renderer,bounds,{{13,18},{21,8},{24,7},{24,11},{16,20}},ListInk);
  fillConvex(renderer,bounds,{{9,16},{18,22},{16,24},{8,18}},accent);
  fillConvex(renderer,bounds,{{10,19},{13,21},{9,25},{7,23}},accent);
 }else if(type==2){
  fillConvex(renderer,bounds,{{9,8},{23,8},{16,17}},accent);
  fillConvex(renderer,bounds,{{9,24},{16,15},{23,24}},accent);
 }else{
  fillConvex(renderer,bounds,{{9,9},{23,9},{22,18},{16,24},{10,18}},accent);
  fillConvex(renderer,bounds,{{11,13},{21,13},{21,16},{11,16}},Indigo);
 }
}
}
std::vector<int> Desktop::matchingMaps()const{
 std::vector<int> result;
 const auto& entries=mapLibrary_["entries"];
 for(int i=0;i<int(entries.size());++i)if(!mapSizeFilter_||mapSize(entries[i])==mapSizeFilter_)result.push_back(i);
 return result;
}
void Desktop::scrollMapList(int rows){
 if(rows&&mapListCollapsed_)return;
 const int last=std::max(0,int(matchingMaps().size())-MapListRows);
 mapListOffset_=std::clamp(mapListOffset_+rows,0,last);
 focus_=-1;
}
void Desktop::moveMapSelection(int steps){
 if(mapListCollapsed_)return;
 const auto matches=matchingMaps();
 if(matches.empty())return;
 const auto current=std::find(matches.begin(),matches.end(),selectedMap_);
 const int position=current==matches.end()?0:int(current-matches.begin());
 selectMap(matches[std::clamp(position+steps,0,int(matches.size())-1)]);
}
void Desktop::revealMapSelection(){
 auto matches=matchingMaps();
 auto current=std::find(matches.begin(),matches.end(),selectedMap_);
 if(current==matches.end()){
  mapSizeFilter_=0;
  matches=matchingMaps();
  current=std::find(matches.begin(),matches.end(),selectedMap_);
 }
 scrollMapList(0);
 const int position=int(current-matches.begin());
 if(position<mapListOffset_)mapListOffset_=position;
 else if(position>=mapListOffset_+MapListRows)mapListOffset_=position-MapListRows+1;
}
void Desktop::selectMap(int index){
 const int selected=std::clamp(index,0,int(mapLibrary_["entries"].size())-1);
 if(selected!=selectedMap_){scenarioHero_=-1;scenarioVideoPreset_=false;mapLevel_=0;selectedMap_=selected;}
 revealMapSelection();
}
void Desktop::selectScenarioFaction(int faction){
 if(faction<0||faction>=FactionCount||faction==scenarioFaction_)return;
 if(selectedMap_!=0){
  const auto* opening=scenarioOpening();
  if(!opening||!opening->setup.hasVariableTown||!opening->setup.allowedFactions[faction])return;
 }
 scenarioFaction_=faction;
 scenarioHero_=-1;
 scenarioVideoPreset_=false;
 focus_=-1;
}
const Desktop::ScenarioOpening* Desktop::scenarioOpening(){
 if(openingPreviewMap_==selectedMap_&&
    (openingPreviewFaction_==scenarioFaction_||(openingPreview_&&!openingPreview_->setup.hasVariableTown)))
  return openingPreview_?&*openingPreview_:nullptr;
 openingPreviewMap_=selectedMap_;
 openingPreviewFaction_=scenarioFaction_;
 openingPreview_.reset();
 const auto& entry=mapLibrary_["entries"][selectedMap_];
 if(selectedMap_==0){
  openingPreview_.emplace();
  auto& opening=*openingPreview_;
  opening.townFaction=scenarioFaction_;
  opening.setup.hasVariableTown=true;
  opening.setup.allowedFactions.fill(true);
  opening.setup.humanSlots[0]=true;
  opening.setup.activeSlots[0]=opening.setup.activeSlots[1]=true;
  opening.setup.alliedSlots[0]=true;
  opening.victory="占领黑鸦堡";
  opening.loss="起始英雄的部队全灭";
  opening.victoryType=6;
  opening.lossType=1;
 }else if(entry.value("playable",false)){
  // The actual importer chooses the starting player, hero and town. Cache
  // its result so the setup page always previews the same identity.
  Game preview;
  ScenarioSetupInfo setup;
  std::string error;
  if(preview.importScenario(root_/entry["scenarioFile"].get<std::string>(),error,scenarioFaction_,-1,-1,&setup)){
   const auto& rules=preview.scenarioRules["additional"];
   auto& opening=openingPreview_.emplace();
   opening.hero=std::move(preview.hero);
   opening.townFaction=preview.hasTown()?preview.town.faction:-1;
   opening.generatedFaction=preview.scenarioRules.value("generatedStartingHero",false)?opening.townFaction:-1;
   opening.setup=setup;
   const auto& win=rules["victory_condition"];
   const auto& loss=rules["loss_condition"];
   opening.victory=scenarioVictory(win);
   opening.loss=scenarioLoss(loss);
   opening.victoryType=win.value("type",255);
   opening.lossType=loss.value("type",255);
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
  const auto cycle=[this,faction=opening.generatedFaction](int direction){
   const int base=faction*16;
   const int position=scenarioHero_>=base&&scenarioHero_<base+16?scenarioHero_-base+1:0;
   const int next=(position+direction+17)%17;
   scenarioHero_=next==0?-1:base+next-1;
  };
  if(mapsAdvanced_){
   button({card.x,card.y,36,card.h},"‹",[cycle]{cycle(-1);},true,false,"上一个起始英雄");
   card.x+=40;
   card.w-=40;
  }
  button(card,"",[cycle]{cycle(1);},true,false,"下一个起始英雄");
 }else panel(card);
 centerText(label,{card.x+39,card.y,card.w-(canChooseHero?62:47),card.h},12,GoldColor);
 heroPortrait(selected,{card.x+7,card.y+1,30,card.h-2});
 if(canChooseHero){
  const int x=card.x+card.w-17,y=card.y+card.h/2;
  SDL_SetRenderDrawColor(renderer_,GoldColor.r,GoldColor.g,GoldColor.b,GoldColor.a);
  SDL_RenderDrawLine(renderer_,x,y-5,x+5,y);
  SDL_RenderDrawLine(renderer_,x+5,y,x,y+5);
 }
}
void Desktop::scenario(){
 frontEndBackdrop("gamselb0");
 panel({12,10,776,53});text("开局选项",34,23,21,GoldColor);
 text("选择起始城镇",195,29,13,Muted);
 button({700,22,65,28},"返回",[this]{scene=Scene::Menu;sourceSlot_=-1;});
 const auto* opening=scenarioOpening();
 for(int f=0;f<FactionCount;++f){
  SDL_Rect r{35+f%3*245,73+f/3*143,235,133};panel(r);
  art("original/"+Factions[f].background,{r.x+3,r.y+3,229,96},{},false);
  const bool available=opening&&opening->setup.hasVariableTown&&opening->setup.allowedFactions[f];
  const bool selected=opening&&f==opening->townFaction;
  button({r.x+3,r.y+101,229,29},Factions[f].name+(selected?(available?" · 已选择":" · 地图指定"):""),[this,f]{selectScenarioFaction(f);},available,false,
         available?"点击选择"+Factions[f].name+"（"+std::to_string(f+1)+"）":"此场景无法选择"+Factions[f].name+"作为开局城镇");
  // The caption retains its layout, while the full illustrated card owns input.
  buttons_.back().rect=r;
  if(selected||(available&&contains(r,{mouseX_,mouseY_})))outline({r.x-2,r.y-2,r.w+4,r.h+4},selected?GoldColor:Muted);
 }
 const auto& entry=mapLibrary_["entries"][selectedMap_];
 const bool playable=entry.value("playable",false);
 const bool videoMap=entry["id"]=="dead-and-buried-1";
 const bool canChooseHero=opening&&opening->generatedFaction>=0&&!videoMap;
 auto name=entry["title"].get<std::string>();
 text("当前地图："+shortened(name,28)+(selectedMap_==0?"（可游玩）":playable?"（原图探索）":"（仅预览）"),35,511,12,playable?GoldColor:Muted);
 std::string openingNote=selectedMap_==0?"边境练习地图，支持九种起始城镇。":
     canChooseHero?"可为随机开局选择同阵营英雄。":opening&&opening->setup.hasVariableTown?
     "阵营偏好只应用于地图中的可变城镇。":"该地图已指定开局。";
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
 button({35,551,220,27},"选择场景",[this]{mapsFromMenu_=mapsAdvanced_=mapListCollapsed_=false;scene=Scene::Maps;revealMapSelection();},true,false,"打开场景列表");
}
void Desktop::mapOpeningOptions(){
 const auto& entry=mapLibrary_["entries"][selectedMap_];
 const auto* opening=scenarioOpening();
 if(!opening){
  text("当前场景没有可用的开局设置。",34,75,13,Muted,318);
  return;
 }
 const auto& setup=opening->setup;
 const auto startHeading=[this](const std::string& title,const std::string& note,int y){
  const SDL_Rect bar{28,y,326,26};
  box(bar,Indigo);outline(bar,PanelEdge);
  text(title,bar.x+8,bar.y+3,13,GoldColor);
  centerText(note,{bar.x+104,bar.y,bar.w-108,bar.h},11,ListMuted);
 };
 startHeading("起始城镇",setup.hasVariableTown?"选择阵营":"地图指定",61);
 if(setup.hasVariableTown){
  for(int faction=0;faction<FactionCount;++faction){
   const SDL_Rect choice{28+(faction%3)*111,108+(faction/3)*63,103,48};
   const bool enabled=setup.allowedFactions[faction];
   const bool selected=faction==opening->townFaction&&enabled;
   box(choice,selected?Selected:enabled?Inset:DeepInset);
   outline(choice,selected?GoldColor:PanelEdge);
   if(selected)box({choice.x+1,choice.y+1,choice.w-2,3},Bronze);
   centerText(Factions[faction].name,choice,13,selected?GoldColor:enabled?ListInk:ListMuted);
   button(choice,Factions[faction].name,[this,faction]{selectScenarioFaction(faction);},enabled,true,
          enabled?"选择起始城镇："+Factions[faction].name:"本场景无法选择此起始城镇");
  }
  if(selectedMap_!=0)text("此阵营用于地图中允许自选阵营的城镇。",34,301,11,ListMuted);
 }else{
  const SDL_Rect townCard{28,108,326,184};
  panel(townCard);
  if(opening->townFaction>=0){
   const auto& faction=Factions[opening->townFaction];
   art("original/"+faction.background,{33,113,316,141},{},false);
   centerText(faction.name+" · 地图指定",{33,256,316,29},14,GoldColor);
  }else centerText("没有起始城镇",townCard,14,Muted);
 }
 const bool videoMap=entry["id"]=="dead-and-buried-1";
 startHeading("起始英雄",opening->generatedFaction>=0&&!videoMap?"选择同阵营英雄":"地图指定",340);
 scenarioHeroOption({28,377,326,37},*opening,videoMap);
 if(videoMap)button({28,433,326,39},scenarioVideoPreset_?"视频开局 · 已选":"视频开局 · 元素城 / 200%",[this]{
  selectScenarioFaction(8);scenarioVideoPreset_=true;
 },true,false,"按视频预设开始场景");
 const auto activePlayers=std::count(setup.activeSlots.begin(),setup.activeSlots.end(),true);
 const int seatY=videoMap?477:426;
 startHeading("本局席位",std::to_string(activePlayers)+" 席",seatY);
 const int columns=videoMap?4:2;
 const int width=326/columns-4;
 const int height=videoMap?12:17;
 int seat=0;
 for(int player=0;player<8;++player)if(setup.activeSlots[player]){
  const bool local=player==setup.player;
  const SDL_Rect marker{28+(seat%columns)*(width+4),seatY+30+(seat/columns)*(height+2),width,height};
  box(marker,local?Selected:DeepInset);
  outline(marker,local?Bronze:PanelEdge);
  box({marker.x+1,marker.y+1,4,marker.h-2},SeatColors[player]);
  centerText(std::string(SeatNames[player])+"方 · "+(local?"你":"电脑"),
             {marker.x+5,marker.y,videoMap?marker.w-5:69,marker.h},videoMap?9:11,local?GoldColor:ListInk);
  if(!videoMap){
   centerText(setup.humanSlots[player]?"地图允许玩家":"电脑席位",
              {marker.x+76,marker.y,marker.w-77,marker.h},10,ListMuted);
  }
  ++seat;
 }
}
void Desktop::leaveMapLibrary(){
 if(mapsAdvanced_)mapsAdvanced_=false;
 else if(mapListCollapsed_)mapListCollapsed_=false;
 else{
  scene=mapsFromMenu_?Scene::Menu:Scene::Scenario;
  mapsFromMenu_=false;
  sourceSlot_=-1;
 }
 focus_=-1;
}
void Desktop::mapPreview(SDL_Rect preview,const nlohmann::json& item){
 box(preview,{13,15,22,255});
 if(selectedMap_==0){
  static const auto practice=Game::create();
  const int tileSize=std::min((preview.w-2)/MapW,(preview.h-2)/MapH);
  const int left=preview.x+(preview.w-MapW*tileSize)/2,top=preview.y+(preview.h-MapH*tileSize)/2;
  for(int y=0;y<MapH;++y)for(int x=0;x<MapW;++x){
   const auto& tile=*practice.tile({x,y});
   SDL_Color color=tile.terrain==Terrain::Water?SDL_Color{35,77,135,255}:tile.terrain==Terrain::Sand?
       SDL_Color{210,182,120,255}:tile.terrain==Terrain::Dirt?SDL_Color{116,82,48,255}:SDL_Color{64,114,48,255};
   if(tile.river)color={62,117,158,255};
   if(tile.road)color={160,127,76,255};
   box({left+x*tileSize,top+y*tileSize,tileSize,tileSize},color);
  }
 }else{
  const auto& previews=item["previews"];
  if(!previews.empty()){
   const int width=item["width"].get<int>(),height=item["height"].get<int>();
   const float scale=std::min(float(preview.w-2)/width,float(preview.h-2)/height);
   const int w=int(std::lround(width*scale)),h=int(std::lround(height*scale));
   const int level=std::clamp(mapLevel_,0,int(previews.size())-1);
   art(previews[level],{preview.x+(preview.w-w)/2,preview.y+(preview.h-h)/2,w,h},{},false);
  }
 }
 outline(preview,PanelEdge);
}
void Desktop::mapLibrary(){
 box({0,0,800,600},{28,25,30,255});
 frontBackdropDrawn_=true;
 const SDL_Rect frame{16,14,768,570};
 box(frame,Indigo);outline(frame,Bronze);
 outline({frame.x+3,frame.y+3,frame.w-6,frame.h-6},PanelEdge);
 const SDL_Rect catalog{22,21,350,513},details{382,21,395,513};
 box(catalog,Inset);outline(catalog,PanelEdge);
 box(details,Inset);outline(details,PanelEdge);
 const auto keycap=[this](SDL_Rect r,const std::string& label,std::function<void()> action,
                          bool enabled=true,bool selected=false,bool primary=false,const std::string& hint={}){
  box(r,!enabled?DeepInset:primary?SDL_Color{213,181,114,255}:selected?Selected:Indigo);
  outline(r,enabled&&(selected||primary||contains(r,{mouseX_,mouseY_}))?GoldColor:PanelEdge);
  centerText(label,r,primary?16:12,!enabled?ListMuted:primary?DeepInset:selected?GoldColor:ListInk);
  button(r,label,std::move(action),enabled,true,hint);
 };
 text(mapsAdvanced_?"高级选项":mapListCollapsed_?"地图预览":"选择场景",34,27,19,GoldColor);
 text("场景资料",402,28,17,GoldColor);
 keycap({690,22,74,28},"返回",[this]{leaveMapLibrary();});
 box({28,52,334,1},PanelEdge);
 box({393,52,373,1},PanelEdge);
 const auto& entries=mapLibrary_["entries"];
 const auto& item=entries[selectedMap_];
 if(!mapsAdvanced_){
  keycap(MapListToggle,mapListCollapsed_?"显示场景列表":"收起场景列表",[this]{mapListCollapsed_=!mapListCollapsed_;focus_=-1;},
         true,false,false,mapListCollapsed_?"恢复原来的筛选与滚动位置":"预览所选地图，保留场景资料");
 }
 if(mapsAdvanced_)mapOpeningOptions();
 else if(mapListCollapsed_){
  const SDL_Rect expanded{28,100,334,340};
  if(selectedMap_==0||!item["previews"].empty())mapPreview(expanded,item);
  else centerText("此场景没有地形预览",expanded,14,ListMuted);
 }
 else{
  std::vector<int> sizes{0};
  for(const auto& entry:entries)sizes.push_back(mapSize(entry));
  std::sort(sizes.begin(),sizes.end());
  sizes.erase(std::unique(sizes.begin(),sizes.end()),sizes.end());
  const int filterWidth=std::min(68,334/int(sizes.size())-4);
  for(int column=0;column<int(sizes.size());++column){
   const int size=sizes[column];
   const SDL_Rect r{28+column*(filterWidth+6),58,filterWidth,24};
   keycap(r,mapSizeName(size),[this,size]{
    if(size==mapSizeFilter_)return;
    mapSizeFilter_=size;
    mapListOffset_=0;
    const auto matches=matchingMaps();
    if(!matches.empty()&&std::find(matches.begin(),matches.end(),selectedMap_)==matches.end())
     selectMap(matches.front());
    else revealMapSelection();
   },true,size==mapSizeFilter_,false,size?"筛选"+mapSizeName(size)+"型场景":"显示全部地图尺寸");
  }
  const auto matches=matchingMaps();
  const int count=int(matches.size());
  const int last=std::max(0,count-MapListRows);
  mapListOffset_=std::clamp(mapListOffset_,0,last);
  constexpr int rowHeight=MapListViewport.h/MapListRows;
  constexpr SDL_Rect header{MapListViewport.x,86,MapListViewport.w,18};
  box(header,Indigo);
  text("场景名称",38,87,11,GoldColor);
  centerText("尺寸",{260,86,61,18},11,GoldColor);
  centerText("层",{322,86,34,18},11,GoldColor);
  box(MapListViewport,DeepInset);
  for(int row=0;row<MapListRows;++row){
   const SDL_Rect r{MapListViewport.x,MapListViewport.y+row*rowHeight,MapListViewport.w,rowHeight};
   box({r.x,r.y+r.h-1,r.w,1},PanelEdge);
   if(mapListOffset_+row>=count)continue;
   const int index=matches[mapListOffset_+row];
   const auto& entry=entries[index];
   const bool selected=index==selectedMap_;
   box({r.x,r.y,r.w,r.h-1},selected?Selected:row%2?Inset:DeepInset);
   if(selected)box({r.x,r.y,3,r.h-1},GoldColor);
   const auto name=entry["title"].get<std::string>();
   const auto variant=entry["variant"].get<std::string>();
   const bool showVariant=!variant.empty()&&variant!=name;
   const SDL_Rect nameCell{r.x+9,r.y+1,217,r.h-2};
   SDL_RenderSetClipRect(renderer_,&nameCell);
   text(shortened(name,19),nameCell.x,r.y+(showVariant?0:8),13,selected?GoldColor:ListInk);
   if(showVariant)text(shortened(variant,27),nameCell.x,r.y+17,10,ListMuted);
   SDL_RenderSetClipRect(renderer_,nullptr);
   box({256,r.y,1,r.h-1},PanelEdge);
   box({321,r.y,1,r.h-1},PanelEdge);
   centerText(mapDimensions(entry),{257,r.y,64,r.h},11,ListInk);
   centerText(entry["levels"].get<int>()==2?"2":"1",{322,r.y,34,r.h},11,ListMuted);
   button(r,"",[this,index]{selectMap(index);},true,true,name+(showVariant?" · "+variant:"")+" · "+mapDimensions(entry));
  }
  const SDL_Rect track{359,104,6,MapListViewport.h};
  box(track,DeepInset);
  if(last){
   const int thumb=std::max(16,track.h*MapListRows/count);
   box({track.x,track.y+mapListOffset_*(track.h-thumb)/last,track.w,thumb},Bronze);
  }
  keycap({28,513,74,19},"向上",[this]{scrollMapList(-MapListRows);},mapListOffset_>0);
  keycap({282,513,74,19},"向下",[this]{scrollMapList(MapListRows);},mapListOffset_<last);
  centerText(count?std::to_string(mapListOffset_+1)+"–"+std::to_string(std::min(count,mapListOffset_+MapListRows))+" / "+std::to_string(count):"无匹配场景",
             {110,513,165,19},11,ListMuted);
 }
 const auto* opening=scenarioOpening();
 const auto section=[this](SDL_Rect r){
  box(r,DeepInset);outline(r,PanelEdge);
 };
 section({402,58,360,121});
 text("场景名称",414,65,11,GoldColor);
 const bool largePreview=mapListCollapsed_&&!mapsAdvanced_;
 const SDL_Rect titleClip{414,81,largePreview?336:227,29};
 SDL_RenderSetClipRect(renderer_,&titleClip);
 text(shortened(item["title"],largePreview?30:21),414,82,18,ListInk);
 SDL_RenderSetClipRect(renderer_,nullptr);
 text(mapDimensions(item)+" · "+(item["levels"].get<int>()==2?"双层":"单层"),414,116,12,ListMuted);
 text(shortened(item["author"],24),414,139,11,ListMuted);
 if(!largePreview)mapPreview({650,64,104,109},item);
 section({402,185,360,99});
 text("场景简报",414,192,13,GoldColor);
 const SDL_Rect descriptionBounds{414,213,336,65};
 SDL_RenderSetClipRect(renderer_,&descriptionBounds);
 text(item.value("description",std::string{}),414,214,13,ListInk,335);
 SDL_RenderSetClipRect(renderer_,nullptr);
 section({402,291,360,81});
 box({413,331,337,1},PanelEdge);
 const auto drawCondition=[&](int y,const char* label,bool victory){
  if(opening)scenarioConditionMark(renderer_,{413.f,float(y+5),29.f,29.f},victory,
                                   victory?opening->victoryType:opening->lossType);
  text(label,451,y+3,11,GoldColor);
  const SDL_Rect content{451,y+17,301,22};
  SDL_RenderSetClipRect(renderer_,&content);
  text(opening?(victory?opening->victory:opening->loss):"待载入地图",content.x,content.y,11,ListInk,content.w);
  SDL_RenderSetClipRect(renderer_,nullptr);
 };
 drawCondition(292,"胜利条件",true);
 drawCondition(332,"失败条件",false);
 section({402,379,360,51});
 if(opening){
  const auto& setup=opening->setup;
  const auto seats=std::count(setup.activeSlots.begin(),setup.activeSlots.end(),true);
  const auto humans=std::count(setup.humanSlots.begin(),setup.humanSlots.end(),true);
  text("盟军（含己方）",414,383,11,GoldColor);
  text("敌军",588,383,11,GoldColor);
  rightText(std::to_string(seats)+" 席 · "+std::to_string(humans)+" 可由玩家控制",{627,382,123,16},9,ListMuted);
  box({578,398,1,26},PanelEdge);
  int positions[2]{};
  for(int i=0;i<8;++i)if(setup.activeSlots[i]){
   const int group=setup.alliedSlots[i]?0:1;
   const int x=(group==0?412:586)+positions[group]++*20;
   scenarioSeatFlag(renderer_,{float(x),398.f,20.f,26.f},i,i==setup.player);
  }
  if(!positions[1])text("无",589,404,11,ListMuted);
 }else text("此场景未载入开局资料",414,397,11,ListMuted);
 for(int level=0;level<item["levels"].get<int>();++level){
  const SDL_Rect layer{409+level*98,436,92,24};
  keycap(layer,level==0?"地上":"地下",[this,level]{mapLevel_=level;focus_=-1;},true,level==mapLevel_,false,
         level==0?"预览地上层地形":"预览地下层地形");
 }
 section({402,466,360,65});
 if(selectedMap_==0)text("练习图 · 固定难度",414,489,13,GoldColor);
 else{
  auto mapDifficulty=opening?opening->setup.authoredDifficulty:std::nullopt;
  if(auto field=item.find("authoredDifficulty");!mapDifficulty&&field!=item.end()&&field->is_number_integer()){
   const double value=field->get<double>();
   if(value>=0&&value<=4)mapDifficulty=int(value);
  }
  text("地图难度",409,477,10,GoldColor);
  text(mapDifficulty?DifficultyNames[*mapDifficulty]:"未知",412,499,12,ListInk);
 }
 for(int index=0;selectedMap_!=0&&index<5;++index){
  auto r=ScenarioDifficultyControl;
  r.x+=index*ScenarioDifficultyStep;
  const bool selected=index==(scenarioVideoPreset_?4:scenarioDifficulty_);
  box(r,selected?Selected:Indigo);
  outline(r,selected?GoldColor:PanelEdge);
  if(selected)box({r.x+3,r.y+2,r.w-6,2},Bronze);
  scenario_icons::chessPiece(renderer_,{r.x+8,r.y+6,r.w-16,31},index,selected);
  centerText(DifficultyNames[index],{r.x,r.y+37,r.w,12},10,selected?GoldColor:ListInk);
  centerText(DifficultyRates[index],{r.x,r.y+49,r.w,13},10,selected?GoldColor:ListMuted);
  button(r,"",[this,index]{scenarioVideoPreset_=false;scenarioDifficulty_=index;},
         true,true,std::string("开局难度：")+DifficultyNames[index]+" "+DifficultyRates[index]);
 }
 if(toastUntil_>SDL_GetTicks64()&&toast_.starts_with("地图载入失败：")){
  const SDL_Rect error{402,337,360,70};
  box(error,{81,41,40,255});outline(error,Bronze);
  text(shortened(toast_,110),414,345,12,{245,214,196,255},335);
 }
 box({22,542,755,35},Inset);outline({22,542,755,35},PanelEdge);
#ifndef __IPHONEOS__
 keycap({28,546,162,30},"打开社区地图目录",[this]{
  auto path=(root_/"maps/community").string();std::string url="file://";constexpr char hex[]="0123456789ABCDEF";
  for(unsigned char c:path){if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='/'||c=='-'||c=='_'||c=='.')url+=char(c);else{url+='%';url+=hex[c>>4];url+=hex[c&15];}}
  if(SDL_OpenURL(url.c_str())!=0)say("无法打开地图目录："+std::string(SDL_GetError()));
 },true,false,false,"在访达中查看安装包内已下载的原始 H3M 文件");
#endif
 keycap({413,545,120,31},mapsAdvanced_?(mapListCollapsed_?"地图预览":"场景列表"):"高级选项",
        [this]{mapsAdvanced_=!mapsAdvanced_;focus_=-1;});
 if(mapsFromMenu_){
  keycap({542,545,222,31},"开始游戏",[this]{startScenario();},item.value("playable",false),false,true,"以所选难度开始");
 }else keycap({542,545,222,31},selectedMap_==0?"使用练习地图":"选择此地图",[this]{mapListCollapsed_=false;scene=Scene::Scenario;focus_=-1;},
               item.value("playable",false),false,true,"选择场景后进入开局选项");
}
void Desktop::startScenario(){
 const auto&entry=mapLibrary_["entries"][selectedMap_];if(!entry.value("playable",false))return;
 showLoading(2);
 Game candidate;if(selectedMap_==0)candidate=Game::create(1999,scenarioFaction_);else{std::string error;if(!candidate.importScenario(root_/entry["scenarioFile"].get<std::string>(),error,scenarioFaction_,scenarioVideoPreset_?131:scenarioHero_,scenarioVideoPreset_?4:scenarioDifficulty_)){say("地图载入失败："+error);return;}}
 showLoading(20);
 mapsFromMenu_=mapsAdvanced_=mapListCollapsed_=false;menuView_=MenuView::Main;sessionActive_=true;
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
 cancelPointer();fixedAnimationTime_=1000;settings_.hdArtwork=false;preferOriginalHeroArt_=true;tabletFrontEnd_=true;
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
  shot(Scene::Build,"town-build.png");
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
  scene=Scene::Adventure;render();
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
 auto reset=[&]{cancelPointer();battleMotion_.clear();game=Game::create();scene=Scene::Scenario;settings_=ClientSettings{};mapsFromMenu_=mapsAdvanced_=mapListCollapsed_=false;sessionActive_=false;scenarioFaction_=0;scenarioDifficulty_=1;mapSizeFilter_=mapListOffset_=0;selectMap(0);visitPopup_.reset();route_.clear();destination_.reset();marching_=autoCombat_=false;focus_=-1;mouseX_=mouseY_=-1;toastUntil_=0;fixedAnimationTime_=clock+=1000;};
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
 const int lastOffset=int(mapLibrary_["entries"].size())-MapListRows;
 const auto rowPoint=[&](int index){return Point{130,MapListViewport.y+(index-mapListOffset_)*(MapListViewport.h/MapListRows)+14};};
 const Point listToggle{MapListToggle.x+MapListToggle.w/2,MapListToggle.y+MapListToggle.h/2};
 tap({341,522});check(mapListOffset_==lastOffset&&selectedMap_==0,"Scroll-down button did not reach the end of the catalog");
 render();tap(listToggle);
 check(mapListCollapsed_&&scene==Scene::Maps,"Scenario list did not collapse into its map preview");
 shot("library-collapsed");
 tap({135,180});key(SDLK_DOWN,KMOD_NONE);
 SDL_Event hiddenWheel{};hiddenWheel.type=SDL_MOUSEWHEEL;hiddenWheel.wheel.y=1;handleEvent(hiddenWheel);
 check(selectedMap_==0&&mapListOffset_==lastOffset&&game.toJson()==state,"A hidden map row handled pointer or keyboard input");
 tap(listToggle);
 check(!mapListCollapsed_&&mapListOffset_==lastOffset&&selectedMap_==0,"Reopening the map list lost the selection or scroll position");
 render();tap({66,522});check(mapListOffset_==0&&selectedMap_==0&&game.toJson()==state,"Scrolling back changed the selected map");
 render();tap({136,70});
 const auto smallMaps=matchingMaps();
 check(mapSizeFilter_==36&&smallMaps.size()==2&&smallMaps.front()==0,"Small filter did not show the two matching catalog entries");
 key(SDLK_DOWN,KMOD_NONE);check(selectedMap_==smallMaps.back()&&mapListOffset_==0,"Keyboard traversal escaped the active size filter");
 render();tap(listToggle);key(SDLK_ESCAPE,KMOD_NONE);
 check(!mapListCollapsed_&&scene==Scene::Maps&&mapSizeFilter_==36&&selectedMap_==smallMaps.back(),
       "Returning from terrain preview discarded the map-size filter or selection");
 render();tap({209,70});
 const auto largestMaps=matchingMaps();
 check(mapSizeFilter_==144&&largestMaps.size()+smallMaps.size()==mapLibrary_["entries"].size()&&
       selectedMap_==largestMaps.front()&&game.toJson()==state,"Changing the filter failed to select a matching, playable entry");
 render();tap({61,70});check(mapSizeFilter_==0&&matchingMaps().size()==mapLibrary_["entries"].size()&&
       selectedMap_==largestMaps.front(),"Clearing the filter changed a still-visible selection");
 selectMap(0);
 render();
 tap({584,475});check(scenarioDifficulty_==1&&game.toJson()==state,"Practice map exposed difficulty settings it cannot use");
 selectMap(1);render();tap({584,475});check(scenarioDifficulty_==2&&game.toJson()==state,"Scenario difficulty selector changed gameplay before starting");
 for(int index=0;index<5;++index){
  render();
  tap({ScenarioDifficultyControl.x+ScenarioDifficultyStep*index+ScenarioDifficultyControl.w/2,
       ScenarioDifficultyControl.y+18});
  check(scenarioDifficulty_==index&&game.toJson()==state,"A chess-piece difficulty control did not select its own level");
 }
 render();tap({551,475});check(scenarioDifficulty_==1,"Direct difficulty selector could not restore Normal");
 const auto* fixed=scenarioOpening();
 check(fixed&&fixed->victory=="占领地下指定城镇"&&fixed->loss=="失去所有城镇和英雄","Wayfarer objectives did not come from the selected map");
 render();tap({472,560});render();
 check(mapsAdvanced_&&!fixed->setup.hasVariableTown&&fixed->setup.humanSlots[0]&&
       fixed->setup.activeSlots[1],"Fixed opening lost its map-defined seats or town");
 tap({192,195});check(scenarioFaction_==8,"Fixed town accepted an unavailable faction change");
 key(SDLK_ESCAPE,KMOD_NONE);
 check(mapLibrary_["entries"].size()==16,"Runtime catalog omitted downloaded maps");
 for(int index=1;index<int(mapLibrary_["entries"].size());++index){
  mapListOffset_=std::min(index,lastOffset);render();tap(rowPoint(index));check(selectedMap_==index,"Map row could not be selected");
  const auto&entry=mapLibrary_["entries"][index];auto file=root_/entry["file"].get<std::string>();check(std::filesystem::is_regular_file(file),"Downloaded H3M was not included with the game");
  for(int level=0;level<entry["levels"].get<int>();++level){render();tap({410+level*98,453});check(mapLevel_==level,"Map layer switch did not select its level");shot("map-"+std::to_string(index)+"-"+std::to_string(level));}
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
 scene=Scene::Maps;selectMap(0);render();SDL_Event wheel{};wheel.type=SDL_MOUSEWHEEL;wheel.wheel.y=-1;handleEvent(wheel);
 check(mapListOffset_==3&&selectedMap_==0,"Map list wheel did not scroll independently of selection");
 key(SDLK_PAGEDOWN,KMOD_NONE);
 check(selectedMap_==MapListRows&&selectedMap_>=mapListOffset_&&selectedMap_<mapListOffset_+MapListRows,"Map page shortcut did not reveal the new selection");
 const auto& entries=mapLibrary_["entries"];
 const auto sevenLakes=std::find_if(entries.begin(),entries.end(),[](const auto& entry){return entry["id"]=="seven-lakes-1";});
 check(sevenLakes!=entries.end(),"Advanced options test needs Seven Lakes");
 const int selected=int(sevenLakes-entries.begin());
 selectMap(selected);mapsFromMenu_=true;menuView_=MenuView::NewGame;
 const auto beforeOptions=game.toJson();
 render();tap({472,560});check(mapsAdvanced_&&scene==Scene::Maps,"Advanced options left the scenario screen");
 render();tap({190,190});check(scenarioFaction_==4,"Advanced faction choice failed");
 render();tap({160,393});check(scenarioHero_==64,"Advanced hero choice failed for a generated opener");
 render();tap({46,393});check(scenarioHero_==-1,"Previous opening hero did not return to the scene default");
 render();tap({46,393});check(scenarioHero_==79,"Previous opening hero did not wrap within the chosen faction");
 render();tap({160,393});render();tap({160,393});check(scenarioHero_==64,"Next opening hero did not wrap to the chosen faction's first hero");
 render();tap({614,475});check(scenarioDifficulty_==2,"Shared difficulty did not remain accessible from advanced options");
 shot("advanced-panel");
 key(SDLK_ESCAPE,KMOD_NONE);
 check(scene==Scene::Maps&&!mapsAdvanced_&&selectedMap_==selected&&scenarioFaction_==4&&scenarioHero_==64&&
       scenarioDifficulty_==2&&game.toJson()==beforeOptions,"Returning to the scenario list discarded opening settings");
 render();tap(rowPoint(selected));
 check(selectedMap_==selected&&scenarioHero_==64&&scenarioDifficulty_==2,"Reselecting a highlighted map discarded its opening settings");
 auto& entry=mapLibrary_["entries"][selectedMap_];const auto mapFile=entry["scenarioFile"];
 entry["scenarioFile"]="assets/demo/scenarios/missing.json";
 render();tap({630,560});render();
 check(scene==Scene::Maps&&toast_.starts_with("地图载入失败：")&&game.toJson()==beforeOptions,
       "Direct scene start hid the load failure or changed active gameplay");
 check(screenshot(directory/"selection-map-load-error.png"),"Map load error screenshot failed");
 entry["scenarioFile"]=mapFile;
 tap(listToggle);render();tap({472,560});check(mapListCollapsed_&&mapsAdvanced_,"Collapsed scenario preview lost its advanced options");
 key(SDLK_ESCAPE,KMOD_NONE);check(mapListCollapsed_&&!mapsAdvanced_,"Advanced options did not return to the expanded terrain preview");
 render();tap({630,560});check(scene==Scene::Adventure&&!mapListCollapsed_&&game.hero.originalId==64&&game.town.faction==4&&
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
 const bool previousTablet=tabletFrontEnd_;
 tabletFrontEnd_=true;SDL_SetWindowSize(window_,1133,744);scene=Scene::Maps;selectMap(selected);shot("library-tablet");
 const auto allyFixture=std::find_if(entries.begin(),entries.end(),[](const auto& entry){return entry["id"]=="ira-the-mage-1";});
 check(allyFixture!=entries.end(),"Scenario flags test needs the Ira map");
 selectMap(int(allyFixture-entries.begin()));
 const auto* allies=scenarioOpening();
 check(allies&&allies->setup.player==1&&allies->setup.alliedSlots==std::array<bool,8>{false,true,true},
       "Alliance flags used the remapped player color or incorrect team");
 shot("library-alliances-tablet");
 tabletFrontEnd_=previousTablet;
 std::ofstream(directory/"scenario-selection-audit.json")<<nlohmann::json{{"townSelections",selections},{"wholeCardAndCaption",true},{"dragOffCancels",true},{"numberShortcuts",true},{"downloadedMaps",maps},{"originalMapsStartWithoutSubstitution",true},{"failedLoadKeepsGame",true},{"practiceMapSelectableAfterBrowsing",true},{"pagingAndLayers",true},{"sizeFilters",true},{"wheelScrollKeepsSelection",true},{"boatFlagBlue",true},{"boatFlagBluePixels",bluePixels}}.dump(2)<<'\n';
 reset();SDL_SetWindowSize(window_,oldW,oldH);settings_=previous;scene=Scene::Town;fixedAnimationTime_=0;
}

}
