#include "h3/renderer.hpp"
#include <algorithm>
#include <fstream>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace h3 {
namespace {
constexpr SDL_Color GoldColor{243,222,177,255},Muted{200,199,210,255};
constexpr SDL_Color Bronze{194,157,97,255},DarkBronze{86,101,141,255};
constexpr SDL_Color Inset{35,48,80,255},DeepInset{26,35,59,255},Selected{61,82,115,255};
constexpr const char* SeatNames[]={"红","蓝","褐","绿","橙","紫","青","粉"};
constexpr SDL_Color SeatColors[]={{178,62,55,255},{72,121,204,255},{160,127,89,255},{70,151,84,255},
                                 {202,117,59,255},{137,90,168,255},{57,151,152,255},{188,105,144,255}};
bool contains(SDL_Rect r,Point p){return p.x>=r.x&&p.y>=r.y&&p.x<r.x+r.w&&p.y<r.y+r.h;}
std::string shortened(const std::string&s,size_t count){size_t glyphs=0;for(size_t i=0;i<s.size();++i)if((static_cast<unsigned char>(s[i])&0xc0)!=0x80&&glyphs++==count)return s.substr(0,i)+"…";return s;}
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
}
void Desktop::selectMap(int index){
 const int selected=std::clamp(index,0,int(mapLibrary_["entries"].size())-1);
 if(selected!=selectedMap_){scenarioHero_=-1;scenarioVideoPreset_=false;mapLevel_=0;selectedMap_=selected;}
 mapPage_=selectedMap_/6;focus_=-1;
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
  opening.victory="占领黑鸦堡";
  opening.loss="起始英雄的部队全灭";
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
   opening.victory=scenarioVictory(rules["victory_condition"]);
   opening.loss=scenarioLoss(rules["loss_condition"]);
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
  uiControlFace(card,UiMaterial::Indigo,true);
  button(card,"",[this,faction=opening.generatedFaction]{
   const int base=faction*16;
   const int next=scenarioHero_<0?0:scenarioHero_-base+1;
   scenarioHero_=next>=16?-1:base+next;
  },true,true,"点击切换同阵营的起始英雄");
 }else uiFrame(card,UiMaterial::Recess);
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
 uiFrame({12,10,776,53},UiMaterial::Indigo);text("开局选项",34,23,21,GoldColor);
 text("选择起始城镇",195,29,13,Muted);
 uiControl({700,22,65,28},"返回",[this]{scene=Scene::Menu;sourceSlot_=-1;},UiMaterial::Indigo);
 const auto* opening=scenarioOpening();
 for(int f=0;f<FactionCount;++f){
  SDL_Rect r{35+f%3*245,73+f/3*143,235,133};uiFrame(r,UiMaterial::Recess);
  art("original/"+Factions[f].background,{r.x+3,r.y+3,229,96},{},false);
  const bool available=opening&&opening->setup.hasVariableTown&&opening->setup.allowedFactions[f];
  const bool selected=opening&&f==opening->townFaction;
  uiControl({r.x+3,r.y+101,229,29},Factions[f].name+(selected?(available?" · 已选择":" · 地图指定"):""),[this,f]{selectScenarioFaction(f);},selected?UiMaterial::Brass:UiMaterial::Indigo,available,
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
 uiControl({525,510,225,40},playable?(selectedMap_==0?"开始游戏":"开始原图探索"):"暂不支持开始",[this]{startScenario();},UiMaterial::Brass,playable,selectedMap_==0?"使用所选城镇开始边境练习地图（Enter）":"载入真实地图、原始对象与开局；可探索、拾取、占矿和战斗。部分剧情与英雄能力尚未完整支持（Enter）");
 if(videoMap){
  uiControl({275,551,235,27},scenarioVideoPreset_?"视频开局 · 已选":"视频开局 · 元素城 / 200%",[this]{selectScenarioFaction(8);scenarioVideoPreset_=true;},UiMaterial::Indigo,true,"按视频选用元素城与鲁雄，以 200% 难度零资源开局");
 }else if(opening)scenarioHeroOption({275,551,235,27},*opening,false);
 const char*levels[]={"简单 · 50%","普通 · 100%","困难 · 130%","专家 · 160%","不可能 · 200%"};
 if(selectedMap_==0)centerText("难度 · 练习地图固定",{525,551,225,27},12,Muted);
 else uiControl({525,551,225,27},"难度："+std::string(levels[scenarioVideoPreset_?4:scenarioDifficulty_]),[this]{scenarioVideoPreset_=false;scenarioDifficulty_=(scenarioDifficulty_+1)%5;},UiMaterial::Indigo,true,"切换五档难度；开局资源和电脑收入随难度变化");
 uiControl({35,551,220,27},"选择场景",[this]{mapsFromMenu_=mapsAdvanced_=false;scene=Scene::Maps;mapPage_=selectedMap_/6;focus_=-1;},UiMaterial::Indigo,true,"打开场景列表");
}
void Desktop::mapOpeningOptions(){
 const auto& entry=mapLibrary_["entries"][selectedMap_];
 const auto* opening=scenarioOpening();
 if(!opening){
  text("当前场景没有可用的开局设置。",34,75,13,Muted,318);
  return;
 }
 const auto& setup=opening->setup;
 text("起始城镇",34,69,15,GoldColor);
 if(setup.hasVariableTown){
  for(int faction=0;faction<FactionCount;++faction){
   const SDL_Rect choice{28+(faction%3)*111,108+(faction/3)*63,103,48};
   const bool enabled=setup.allowedFactions[faction];
   const bool selected=faction==opening->townFaction&&enabled;
   box(choice,selected?Selected:enabled?Inset:DeepInset);
   outline(choice,selected?GoldColor:DarkBronze);
   if(selected)box({choice.x+1,choice.y+1,choice.w-2,3},Bronze);
   centerText(Factions[faction].name,choice,13,selected?GoldColor:enabled?Muted:SDL_Color{130,111,86,255});
   button(choice,Factions[faction].name,[this,faction]{selectScenarioFaction(faction);},enabled,true,
          enabled?"选择起始城镇："+Factions[faction].name:"本场景无法选择此起始城镇");
  }
  if(selectedMap_!=0)text("只会更改由玩家选择阵营的随机城镇。",34,300,12,Muted);
 }else{
  const SDL_Rect townCard{28,108,326,184};
  uiFrame(townCard,UiMaterial::Recess);
  if(opening->townFaction>=0){
   const auto& faction=Factions[opening->townFaction];
   art("original/"+faction.background,{33,113,316,141},{},false);
   centerText(faction.name+" · 地图指定",{33,256,316,29},14,GoldColor);
  }else centerText("没有起始城镇",townCard,14,Muted);
 }
 box({28,332,326,1},DarkBronze);
 text("起始英雄",34,345,15,GoldColor);
 const bool videoMap=entry["id"]=="dead-and-buried-1";
 scenarioHeroOption({28,377,326,37},*opening,videoMap);
 if(videoMap)uiControl({28,433,326,39},scenarioVideoPreset_?"视频开局 · 已选":"视频开局 · 元素城 / 200%",[this]{
  selectScenarioFaction(8);scenarioVideoPreset_=true;
 },UiMaterial::Indigo,true,"按视频预设开始场景");
 text("本局席位",34,478,12,GoldColor);
 int seat=0;
 for(int player=0;player<8;++player)if(setup.activeSlots[player]){
  const SDL_Rect marker{34+(seat%4)*81,496+(seat/4)*19,75,17};
  box(marker,Inset);
  outline(marker,player==setup.player?Bronze:DarkBronze);
  box({marker.x+5,marker.y+4,9,9},SeatColors[player]);
  centerText(std::string(SeatNames[player])+(player==setup.player?" · 你":" · 电脑"),
             {marker.x+17,marker.y,marker.w-19,marker.h},10,player==setup.player?GoldColor:Muted);
  ++seat;
 }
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
 uiSurface({0,0,800,600},UiMaterial::Recess);
 frontBackdropDrawn_=true;
 uiFrame({18,15,356,521},UiMaterial::Indigo);
 uiFrame({389,15,393,521},UiMaterial::Indigo);
 uiFrame({18,542,764,43},UiMaterial::Recess);
 text(mapsAdvanced_?"高级选项":"选择场景",34,26,20,GoldColor);
 text("场景资料",414,29,17,GoldColor);
 box({28,53,332,1},DarkBronze);
 box({409,53,353,1},DarkBronze);
 uiControl({688,20,76,30},"返回",[this]{leaveMapLibrary();},UiMaterial::Indigo);
 const auto&entries=mapLibrary_["entries"];
 if(mapsAdvanced_)mapOpeningOptions();
 else{
  rightText(std::to_string(entries.size())+" 个场景",{235,24,120,27},12,Muted);
  box({28,56,332,23},DeepInset);
  text("场景名称",37,61,12,GoldColor);rightText("地图尺寸",{282,55,70,24},12,GoldColor);
  box({28,78,332,1},Bronze);
  const int pages=(int(entries.size())+5)/6;
  for(int row=0;row<6;++row){
   int index=mapPage_*6+row;
   SDL_Rect r{28,82+row*58,332,53};
   if(index>=int(entries.size())){
    box(r,row%2?Inset:DeepInset);
    box({r.x,r.y+r.h-1,r.w,1},DarkBronze);
    continue;
   }
   const auto&item=entries[index];
   const bool selected=index==selectedMap_;
   const auto name=item["title"].get<std::string>();
   const auto variant=item["variant"].get<std::string>();
   const bool showVariant=!variant.empty()&&variant!=name;
   box(r,selected?Selected:row%2?Inset:DeepInset);
   box({r.x,r.y+r.h-1,r.w,1},DarkBronze);
   if(selected){outline(r,GoldColor);box({r.x,r.y,3,r.h},GoldColor);}
   text(shortened(name,24),r.x+11,r.y+(showVariant?6:15),15,GoldColor,228);
   if(showVariant)text(shortened(variant,29),r.x+11,r.y+31,11,Muted,223);
   rightText(std::to_string(item["width"].get<int>())+"×"+std::to_string(item["height"].get<int>()),
             {r.x+246,r.y,74,r.h},12,selected?GoldColor:Muted);
   button(r,"",[this,index]{selectMap(index);},true,true,name);
  }
  box({28,438,332,1},DarkBronze);
  uiControl({35,445,103,37},"上一页",[this]{--mapPage_;focus_=-1;},UiMaterial::Indigo,mapPage_>0);
  centerText(std::to_string(mapPage_+1)+" / "+std::to_string(pages),{141,445,105,37},13);
  uiControl({250,445,103,37},"下一页",[this]{++mapPage_;focus_=-1;},UiMaterial::Indigo,mapPage_+1<pages);
 }
 const auto&item=entries[selectedMap_];
 const auto* opening=scenarioOpening();
 box({409,65,353,147},DeepInset);
 outline({409,65,353,147},DarkBronze);
 text(shortened(item["title"],25),421,80,17,GoldColor,183);
 text(std::to_string(item["width"].get<int>())+"×"+std::to_string(item["height"].get<int>())+" · "+(item["levels"].get<int>()==2?"双层":"单层"),421,134,12,Muted);
 text(shortened(item["author"],21),421,155,11,Muted,183);
 if(opening){
  const auto& setup=opening->setup;
  const auto seats=std::count(setup.activeSlots.begin(),setup.activeSlots.end(),true);
  const auto humans=std::count(setup.humanSlots.begin(),setup.humanSlots.end(),true);
  text("席位 "+std::to_string(seats)+" · 可由玩家控制 "+std::to_string(humans),421,180,11,Muted);
 }
 SDL_Rect preview{615,74,137,128};box(preview,{13,13,11,255});
 if(selectedMap_==0){
  static const auto practice=Game::create();
  const int tileSize=std::min(preview.w/MapW,preview.h/MapH);
  const int left=preview.x+(preview.w-MapW*tileSize)/2,top=preview.y+(preview.h-MapH*tileSize)/2;
  for(int y=0;y<MapH;++y)for(int x=0;x<MapW;++x){const auto&t=*practice.tile({x,y});SDL_Color color=t.terrain==Terrain::Water?SDL_Color{35,77,135,255}:t.terrain==Terrain::Sand?SDL_Color{210,182,120,255}:t.terrain==Terrain::Dirt?SDL_Color{116,82,48,255}:SDL_Color{64,114,48,255};if(t.river)color={62,117,158,255};if(t.road)color={160,127,76,255};box({left+x*tileSize,top+y*tileSize,tileSize,tileSize},color);}
 }else{
  const auto& previews=item["previews"];
  if(!previews.empty()){
   mapLevel_=std::clamp(mapLevel_,0,int(previews.size())-1);
   const float scale=std::min(float(preview.w)/item["width"].get<int>(),float(preview.h)/item["height"].get<int>());
   const int w=int(std::lround(item["width"].get<int>()*scale)),h=int(std::lround(item["height"].get<int>()*scale));
   art(previews[mapLevel_],{preview.x+(preview.w-w)/2,preview.y+(preview.h-h)/2,w,h},{},false);
  }
 }
 outline(preview,Bronze);
 const std::string description=item.value("description",std::string{});
 if(!description.empty()){
  box({409,222,353,93},DeepInset);
  outline({409,222,353,93},DarkBronze);
  text("场景简报",421,232,13,GoldColor);
  const SDL_Rect descriptionBounds{420,254,329,53};
  SDL_RenderSetClipRect(renderer_,&descriptionBounds);
  text(shortened(description,96),421,255,12,Muted,327);
  SDL_RenderSetClipRect(renderer_,nullptr);
 }
 if(opening){
  box({409,325,353,87},DeepInset);
  outline({409,325,353,87},DarkBronze);
  box({420,368,331,1},DarkBronze);
  // A pennant and a split shield identify the two condition rows even in grayscale.
  box({421,343,1,11},Bronze);
  box({422,343,8,2},GoldColor);
  box({422,345,7,1},GoldColor);
  box({422,346,5,1},Bronze);
  text("胜利",438,339,12,GoldColor);
  text(opening->victory,478,339,12,Muted,272);
  box({421,385,9,5},Bronze);
  box({422,390,7,1},Bronze);
  box({423,391,5,1},Bronze);
  box({424,392,3,1},Bronze);
  box({425,385,1,2},Inset);
  box({424,387,1,2},Inset);
  text("失败",438,381,12,GoldColor);
  text(opening->loss,478,381,12,Muted,272);
 }
 for(int level=0;level<item["levels"].get<int>();++level){
  const SDL_Rect layer{409+level*98,423,92,34};
  const bool selected=level==mapLevel_;
  box(layer,selected?Selected:Inset);
  outline(layer,selected?Bronze:DarkBronze);
  centerText(level==0?"地上":"地下",layer,12,selected?GoldColor:Muted);
  button(layer,"",[this,level]{mapLevel_=level;focus_=-1;},true,true,level==0?"预览地上层地形":"预览地下层地形");
 }
 text(selectedMap_==0?"难度 · 练习地图固定":"难度",414,482,13,GoldColor);
 const char* difficulty[]={"50%","100%","130%","160%","200%"};
 for(int index=0;selectedMap_!=0&&index<5;++index){
  SDL_Rect r{455+index*56,464,53,55};
  const char* level[]={"易","普","难","专","极"};
  const bool selected=index==(scenarioVideoPreset_?4:scenarioDifficulty_);
  box(r,selected?Selected:Inset);
  outline(r,selected?GoldColor:DarkBronze);
  box({r.x+8,r.y+30,r.w-16,1},selected?Bronze:DarkBronze);
  centerText(level[index],{r.x,r.y+2,r.w,27},14,selected?GoldColor:Muted);
  centerText(difficulty[index],{r.x,r.y+32,r.w,21},11,GoldColor);
  button(r,"",[this,index]{scenarioVideoPreset_=false;scenarioDifficulty_=index;},
         true,true,"场景难度 "+std::string(difficulty[index])+"：直接选择，不改变当前游戏");
 }
 if(toastUntil_>SDL_GetTicks64()&&toast_.starts_with("地图载入失败：")){
  panel({408,346,349,73});
  text(shortened(toast_,110),421,357,12,{235,182,150,255},323);
 }
#ifndef __IPHONEOS__
 uiControl({35,549,220,31},"打开社区地图目录",[this]{
  auto path=(root_/"maps/community").string();std::string url="file://";constexpr char hex[]="0123456789ABCDEF";
  for(unsigned char c:path){if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='/'||c=='-'||c=='_'||c=='.')url+=char(c);else{url+='%';url+=hex[c>>4];url+=hex[c&15];}}
  if(SDL_OpenURL(url.c_str())!=0)say("无法打开地图目录："+std::string(SDL_GetError()));
 },UiMaterial::Indigo,true,"在访达中查看安装包内已下载的原始 H3M 文件");
#endif
 uiControl({413,547,120,33},mapsAdvanced_?"场景列表":"高级选项",[this]{mapsAdvanced_=!mapsAdvanced_;focus_=-1;},UiMaterial::Indigo);
 if(mapsFromMenu_){
  uiControl({542,547,222,33},"开始游戏",[this]{startScenario();},UiMaterial::Brass,item.value("playable",false),"以所选难度开始");
 }else uiControl({542,547,222,33},selectedMap_==0?"使用练习地图":"选择此地图",[this]{scene=Scene::Scenario;focus_=-1;},UiMaterial::Brass,item.value("playable",false),"选择场景后进入开局选项");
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
 tap({341,470});check(mapPage_==1&&selectedMap_==0,"Outer edge of the next-page button did not page the list");
 render();tap({129,470});check(mapPage_==0&&selectedMap_==0&&game.toJson()==state,"Returning a page changed the selected map");
 render();
 tap({584,475});check(scenarioDifficulty_==1&&game.toJson()==state,"Practice map exposed difficulty settings it cannot use");
 selectMap(1);render();tap({584,475});check(scenarioDifficulty_==2&&game.toJson()==state,"Scenario difficulty selector changed gameplay before starting");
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
  mapPage_=index/6;render();tap({130,82+(index%6)*58+22});check(selectedMap_==index,"Map row could not be selected");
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
 render();tap({614,475});check(scenarioDifficulty_==2,"Shared difficulty did not remain accessible from advanced options");
 shot("advanced-panel");
 key(SDLK_ESCAPE,KMOD_NONE);
 check(scene==Scene::Maps&&!mapsAdvanced_&&selectedMap_==selected&&scenarioFaction_==4&&scenarioHero_==64&&
       scenarioDifficulty_==2&&game.toJson()==beforeOptions,"Returning to the scenario list discarded opening settings");
 render();tap({130,82+(selected%6)*58+22});
 check(selectedMap_==selected&&scenarioHero_==64&&scenarioDifficulty_==2,"Reselecting a highlighted map discarded its opening settings");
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
