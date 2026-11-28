#include "h3/renderer.hpp"
#include "options_style.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace h3 {
namespace {
constexpr int X=77,Y=42;
constexpr SDL_Color GoldColor{244,215,146,255},LightInk{251,236,212,255},Muted{212,186,154,255};
constexpr SDL_Color Rail{144,107,73,255},Inset{45,28,20,255};
constexpr int TabX=X+18,TabY=Y+18,TabStep=206,TabWidth=198;
constexpr int ContentX=X+22,ContentY=Y+86,ContentWidth=340;
constexpr int RightX=X+385,RightWidth=238;
constexpr int VolumeLevels=10,VolumeWidth=190;
constexpr int MuteY=ContentY+168,ProgressY=Y+342,ActionY=Y+337;
constexpr int SettingY=ContentY+40,SettingStep=43;
}
void Desktop::applyOptions(){if(audio_)audio_->settings(settings_);std::string error;if(!settings_.save(saveDir_/"client-options.json",error))say(error);}
void Desktop::openOptions(){
 if(scene==Scene::Options)return;
 clearOptionsBackdrop();
 if(presentedScene_==scene)optionsBackdrop_=copyCanvas();
 optionsReturn_=scene;
 if(scene==Scene::Battle)optionsTab_=OptionsTab::Battle;
 else if(!tabletFrontEnd_||scene==Scene::Menu)optionsTab_=OptionsTab::General;
 scene=Scene::Options;
 focus_=-1;
 marching_=false;
 optionsDragging_=-1;
 armyDrag_.reset();
 mouseLeftDown_=false;
 pressedButton_=-1;
}
SDL_Rect Desktop::volumeTrack(int kind)const{
 if(optionsTab_!=OptionsTab::General)return {};
 return {RightX+24,ContentY+58+66*kind,VolumeWidth,26};
}
void Desktop::optionVolume(int kind,int x){
 const auto track=volumeTrack(kind);
 if(track.w==0)return;
 const int offset=std::clamp(x-track.x,0,track.w-1);
 const int level=offset*VolumeLevels/track.w;
 int& volume=kind?settings_.effects:settings_.music;
 if(volume==level)return;
 volume=level;
 applyOptions();
}
std::string Desktop::audioTheme()const{
 Scene context=scene;
 if(context==Scene::Menu&&menuContext_.texture){
  context=menuView_==MenuView::ConfirmQuit?quitReturn_:menuLoadReturn_;
  if(context==Scene::Menu&&menuView_==MenuView::ConfirmQuit)context=menuLoadReturn_;
 }
 if(context==Scene::Options)context=optionsReturn_;
 if(context==Scene::Codex)context=codexReturn_;
 for(int depth=0;depth<4;depth++){if(context==Scene::Market)context=marketReturn_;else if(context==Scene::Army)context=armyReturn_;else if(context==Scene::Split)context=splitReturn_;else break;}
 if(context==Scene::Menu||context==Scene::Scenario||context==Scene::Help)return "menu.main";
 if(game.battle||battleMotion_.active())return audio_?audio_->battleTheme():"combat.1";
 if(context==Scene::Outcome)return game.result>0?"report.scenario-win":"report.ultimate-loss";
 if(game.report)return game.result>0?"report.scenario-win":game.result<0?"report.ultimate-loss":game.report->won?"report.win":"report.loss";
 if(context==Scene::Town||context==Scene::Build||context==Scene::BuildConfirm||context==Scene::Fort||context==Scene::Recruit||context==Scene::MageGuild||context==Scene::University)return "town."+Factions[game.town.faction].key;
 const auto*tile=game.tile(game.hero.pos);return std::string("terrain.")+(tile&&tile->terrain==Terrain::Dirt?"dirt":tile&&tile->terrain==Terrain::Sand?"sand":tile&&tile->terrain==Terrain::Water?"water":"grass");
}
void Desktop::updateAudio(){
 auto events=game.takeEvents();
 if(scene!=Scene::Adventure)adventureDawnDay_=0;
 else if(tabletFrontEnd_)for(const auto& event:events)
  if(event.type==GameEventType::NewDay&&event.detail==game.day){
   adventureDawnDay_=event.detail;
   adventureDawnStarted_=animationTime_;
  }
 auto motionEvents=battleMotion_.takeEvents();if(!audio_)return;audio_->consume(events);audio_->consume(motionEvents);auto theme=audioTheme();audio_->music(theme,!theme.starts_with("report."));
 std::vector<std::pair<float,AmbientCue>> nearby;
 Scene context=scene==Scene::Options?optionsReturn_:scene;if(context==Scene::Market)context=marketReturn_;
 if(context==Scene::Adventure&&!game.battle&&!game.report)for(const auto&object:game.objects){
  const auto*tile=game.tile(object.pos);if(!tile||!tile->seen)continue;float dx=object.pos.x+.5f-camX_,dy=object.pos.y+.5f-camY_,distance=std::hypot(dx,dy);if(distance>=6)continue;
  std::string name;if(object.type==ObjectType::Mine){const char*files[]={"loopmine.wav","looplumb.wav","loopmine.wav","loopmerc.wav","loopsulf.wav","loopcrys.wav","loopgemp.wav"};name=files[object.resource];}
  else if(object.type==ObjectType::TradingPost)name="loopmark.wav";else if(object.type==ObjectType::Well)name="loopfoun.wav";
  if(!name.empty())nearby.push_back({distance,{name,uint64_t(object.id),.28f*(1-distance/6),std::clamp(dx/6,-1.f,1.f)}});
 }
 std::stable_sort(nearby.begin(),nearby.end(),[](const auto&a,const auto&b){return a.first<b.first;});std::vector<AmbientCue> cues;for(const auto&entry:nearby){if(cues.size()==8)break;cues.push_back(entry.second);}audio_->ambients(cues);
}
void Desktop::options(){
 if(!drawOptionsBackdrop()){
  const int oldX=mouseX_,oldY=mouseY_;
  mouseX_=mouseY_=-1000;
  switch(optionsReturn_){
   case Scene::Menu:menu();break;
   case Scene::Town:town();break;
   case Scene::Battle:battle();break;
   default:adventure();break;
  }
  mouseX_=oldX;
  mouseY_=oldY;
  box({0,0,800,600},{14,10,7,95});
 }
 buttons_.clear();
 constexpr auto outer=OptionsPanelBounds;
 box({outer.x+4,outer.y+5,outer.w,outer.h},{11,8,6,160});
 box(outer,Inset);
 const SDL_Rect leather{outer.x+8,outer.y+8,outer.w-16,outer.h-16};
 constexpr int tileSize=256;
 for(int y=0;y<leather.h;y+=tileSize)for(int x=0;x<leather.w;x+=tileSize){
  const int width=std::min(tileSize,leather.w-x),height=std::min(tileSize,leather.h-y);
  originalImage("diboxbck.pcx",{leather.x+x,leather.y+y,width,height},SDL_Rect{0,0,width,height});
 }
 box(leather,{31,18,12,36});
 outline(outer,{218,181,108,255});
 outline({outer.x+2,outer.y+2,outer.w-4,outer.h-4},{113,77,45,255});
 outline({outer.x+4,outer.y+4,outer.w-8,outer.h-8},{122,42,30,255});
 outline({outer.x+5,outer.y+5,outer.w-10,outer.h-10},{84,32,24,255});
 outline(leather,{137,95,54,255});
 for(int edgeX:{outer.x+8,outer.x+outer.w-9})for(int edgeY:{outer.y+8,outer.y+outer.h-9}){
  box({edgeX-2,edgeY-2,5,5},{71,43,25,255});
  box({edgeX-1,edgeY-1,3,3},{204,159,89,255});
 }

 auto pressed=[this](SDL_Rect r){
  const SDL_Point pointer{mouseX_,mouseY_};
  return mouseLeftDown_&&pressedScene_==scene&&pressedButton_==int(buttons_.size())&&
         SDL_PointInRect(&pointer,&r);
 };
 auto actionButton=[&](SDL_Rect r,const char* label,std::function<void()> action,bool enabled,const char* hint){
  const bool down=enabled&&pressed(r);
  options_style::drawBrassPlate(renderer_,r,down,enabled);
  button(r,label,std::move(action),enabled,true,hint);
  const SDL_Color ink=enabled?SDL_Color{43,28,18,255}:SDL_Color{82,65,49,255};
  centerText(label,{r.x,r.y+int(down),r.w,r.h},16,ink);
 };
 constexpr int actionWidth=114,actionHeight=44,actionStep=53;
 // Return is the default action when the keyboard has no explicit focus.
 actionButton({RightX,ActionY+actionStep*2,RightWidth,actionHeight},optionsReturn_==Scene::Menu?"返回":"返回游戏",[this]{
  scene=optionsReturn_;focus_=-1;optionsDragging_=-1;
 },true,"确认选项并返回上一界面（Enter / Esc）");
 auto choice=[&](SDL_Rect r,const char* label,bool chosen,std::function<void()> action,const std::string& hint){
  const bool down=pressed(r);
  options_style::drawDarkPlate(renderer_,r,chosen,down);
  button(r,label,std::move(action),true,true,hint);
  centerText(label,{r.x,r.y+int(down),r.w,r.h},15,chosen?GoldColor:LightInk);
 };

 constexpr const char* tabNames[]={"常规","冒险地图","战斗"};
 for(int i=0;i<3;++i){
  const auto tab=static_cast<OptionsTab>(i);
  const SDL_Rect bounds{TabX+TabStep*i,TabY,TabWidth,42};
  choice(bounds,tabNames[i],tab==optionsTab_,[this,tab]{
   optionsTab_=tab;optionsDragging_=-1;
  },std::string("显示")+tabNames[i]+"设置");
 }
 box({TabX,Y+70,TabStep*2+TabWidth,1},Rail);
 box({RightX-13,ContentY-8,1,outer.y+outer.h-14-ContentY},Rail);

 const bool general=optionsTab_==OptionsTab::General;
 const int progressX=general?ContentX:RightX;
 const int progressY=general?ProgressY+16:ContentY;
 const int progressWidth=general?ContentWidth:RightWidth;
 if(general)box({ContentX,ProgressY,ContentWidth,1},Rail);
 if(sessionActive_){
  text("本局进度",progressX,progressY,16,GoldColor);
  const SDL_Rect details{progressX,progressY+29,progressWidth,45};
  SDL_RenderSetClipRect(renderer_,&details);
  text(game.scenarioName.empty()?"边境练习图":game.scenarioName,details.x,details.y,15,LightInk,details.w);
  SDL_RenderSetClipRect(renderer_,nullptr);
  text("第 "+std::to_string(game.day)+" 天",progressX,progressY+78,13,Muted);
 }else text("尚未开始一局游戏",progressX,progressY,13,Muted);

 auto toggle=[&](int x,int y,int width,const char* label,bool ClientSettings::*setting,const char* hint){
  const SDL_Rect bounds{x,y,width,35};
  const bool active=settings_.*setting;
  const auto mark=SDL_Rect{x,y+3,29,29};
  options_style::drawDarkPlate(renderer_,mark,active,pressed(bounds));
  options_style::drawToggleMark(renderer_,mark,active);
  text(label,x+38,y+8,15,LightInk);
  button(bounds,label,[this,setting]{settings_.*setting=!(settings_.*setting);applyOptions();},true,true,hint);
 };
 auto heading=[&](int y,const char* label){text(label,ContentX,y,17,GoldColor);};
 if(general){
  heading(ContentY,"画面质量");
  choice({ContentX,SettingY,145,36},"高清重绘",settings_.hdArtwork,[this]{
   settings_.hdArtwork=true;applyOptions();
  },"高清重绘（F7 切换）");
  choice({ContentX+154,SettingY,145,36},"经典像素",!settings_.hdArtwork,[this]{
   settings_.hdArtwork=false;applyOptions();
  },"经典像素（F7 切换）");
  text("音频设置",RightX,ContentY,17,GoldColor);
  for(int kind=0;kind<2;++kind){
   const auto track=volumeTrack(kind);
   const int selected=kind?settings_.effects:settings_.music;
   const char* label=kind?"音效音量":"音乐音量";
   const SDL_Rect headingBand{RightX,track.y-28,RightWidth,26};
   box(headingBand,{62,34,24,158});outline(headingBand,Rail);
   centerText(label,{RightX,headingBand.y,RightWidth-66,headingBand.h},14,LightInk);
   box({RightX+RightWidth-66,headingBand.y+1,65,headingBand.h-2},{40,26,19,203});
   centerText(std::to_string((selected*100+4)/9)+"%",{RightX+RightWidth-66,headingBand.y,66,headingBand.h},14,settings_.muted?Muted:GoldColor);
   const int step=track.w/VolumeLevels;
   box(track,{32,21,16,255});outline(track,Rail);
   const int center=track.x+selected*step+step/2;
   box({track.x+2,track.y+track.h/2-2,center-track.x-1,4},settings_.muted?Rail:SDL_Color{168,117,60,255});
   options_style::drawDarkPlate(renderer_,{center-8,track.y+2,16,track.h-4},!settings_.muted,optionsDragging_==kind);
   for(int level=0;level<VolumeLevels;++level){
    const SDL_Rect r{track.x+level*step,track.y,step,track.h};
    button(r,"",[this,kind,level]{
     (kind?settings_.effects:settings_.music)=level;applyOptions();
     if(kind&&audio_)audio_->effect("button.wav");
    },true,true,std::string(label)+" "+std::to_string((level*100+4)/9)+"%，支持拖动");
   }
   for(int direction:{-1,1}){
    const bool increase=direction>0;
    const SDL_Rect r{increase?RightX+RightWidth-22:RightX,track.y,22,track.h};
    const bool enabled=increase?selected<9:selected>0;
    options_style::drawDarkPlate(renderer_,r,false,enabled&&pressed(r),enabled);
    options_style::drawVolumeArrow(renderer_,r,direction,enabled);
    button(r,"",[this,kind,direction]{
     auto& level=kind?settings_.effects:settings_.music;
     level=std::clamp(level+direction,0,9);
     applyOptions();
     if(kind&&audio_)audio_->effect("button.wav");
    },enabled,true,std::string(increase?"提高":"降低")+label);
   }
  }
  toggle(RightX,MuteY,RightWidth,"静音",&ClientSettings::muted,"切换静音（F10）");
 }else if(optionsTab_==OptionsTab::Adventure){
  constexpr const char* speeds[]={"慢","中","快","疾速"};
  heading(ContentY,"英雄移动速度");
  for(int i=0;i<4;++i)choice({ContentX+i*77,SettingY,70,34},speeds[i],settings_.heroSpeed==i,[this,i]{
   settings_.heroSpeed=i;applyOptions();
  },"英雄移动动画速度 "+std::to_string(i+1)+" / 4");
  heading(SettingY+51,"地图滚动速度");
  for(int i=0;i<3;++i)choice({ContentX+i*103,SettingY+83,95,34},speeds[i],settings_.scrollSpeed==i,[this,i]{
   settings_.scrollSpeed=i;applyOptions();
  },"地图边缘滚动速度 "+std::to_string(i+1)+" / 3");
  toggle(ContentX,SettingY+130,ContentWidth,"显示移动路径",&ClientSettings::showPath,"显示英雄路线，需再次点击确认移动");
  toggle(ContentX,SettingY+130+SettingStep,ContentWidth,"城镇建筑描边",&ClientSettings::townOutlines,"鼠标指向城镇建筑时显示轮廓");
 }else{
  heading(ContentY,"战场显示");
  toggle(ContentX,SettingY,ContentWidth,"显示六角网格",&ClientSettings::battleGrid,"切换战场六边格显示（F6）");
  toggle(ContentX,SettingY+SettingStep,ContentWidth,"移动范围阴影",&ClientSettings::battleReachable,"标出当前部队可以移动到的格子");
  toggle(ContentX,SettingY+2*SettingStep,ContentWidth,"显示部队生命条",&ClientSettings::battleHealthBars,"在战场的数量牌下方显示部队生命条");
  if(tabletFrontEnd_)toggle(ContentX,SettingY+3*SettingStep,ContentWidth,"显示行动顺序",&ClientSettings::battleTurnOrderVisible,"显示战场上方的行动顺序与单位查看入口");
 }

 if(toastUntil_>SDL_GetTicks64()){
  const SDL_Rect message{ContentX,ProgressY+119,ContentWidth,42};
  SDL_RenderSetClipRect(renderer_,&message);
  text(toast_,message.x,message.y,11,GoldColor,message.w);
  SDL_RenderSetClipRect(renderer_,nullptr);
 }
 box({RightX,ActionY-15,RightWidth,1},Rail);
 actionButton({RightX,ActionY,actionWidth,actionHeight},"载入进度",[this]{openMenuLoad();},true,"打开本地存档列表");
 actionButton({RightX+RightWidth-actionWidth,ActionY,actionWidth,actionHeight},"保存进度",[this]{openMenuSave();},sessionActive_,
              sessionActive_?"为当前进度命名并保存":"开始或读入游戏后可保存");
 actionButton({RightX+RightWidth-actionWidth,ActionY+actionStep,actionWidth,actionHeight},"返回主菜单",[this]{
  scene=Scene::Menu;menuView_=MenuView::Main;focus_=-1;
 },true,"回到主菜单，可用 Esc 继续当前游戏");
 actionButton({RightX,ActionY+actionStep,actionWidth,actionHeight},"退出游戏",[this]{requestQuit();},true,"退出游戏");
}
void Desktop::optionsRenderTests(const std::filesystem::path&directory){
 auto check=[](bool ok,const char*message){if(!ok)throw std::runtime_error(message);};
 auto shot=[&](const char*name){toastUntil_=0;render();check(screenshot(directory/(std::string(name)+".png")),"Options screenshot failed");};
 auto mouse=[this](Uint32 type,int x,int y){SDL_Event e{};e.type=type;if(type==SDL_MOUSEMOTION){e.motion.x=x;e.motion.y=y;}else{e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;}handleEvent(e);};
 auto controlFor=[&](const std::string& hint)->const Button&{
  const auto at=std::find_if(buttons_.begin(),buttons_.end(),[&](const Button& b){return b.hint==hint;});
  if(at==buttons_.end())throw std::runtime_error("Missing options control: "+hint);
  return *at;
 };
 auto clickControl=[&](const std::string& hint){
  const auto& control=controlFor(hint);
  check(control.enabled,"Options control unexpectedly disabled");
  const auto r=control.rect;
  click({r.x+r.w/2,r.y+r.h/2},false);
 };
 auto selectTab=[&](OptionsTab tab){
  const char* hints[]={"显示常规设置","显示冒险地图设置","显示战斗设置"};
  clickControl(hints[int(tab)]);
  check(optionsTab_==tab,"Options tab did not open");
  render();
 };
 settings_=ClientSettings{};game=Game::create();scene=Scene::Adventure;marching_=false;route_.clear();camX_=4.5f;camY_=20.5f;auto before=game.toJson();std::string originalTheme=audioTheme();key(SDLK_o,KMOD_NONE);
 check(scene==Scene::Options&&optionsReturn_==Scene::Adventure&&audioTheme()==originalTheme,"Options did not preserve parent music context");shot("options-default");
 const bool previousSession=sessionActive_;
 sessionActive_=true;
 render();clickControl("为当前进度命名并保存");
 check(scene==Scene::Menu&&menuView_==MenuView::Save&&audioTheme()==originalTheme,"Name dialog lost the parent options context");
 shot("options-save-name");
 auto input=[this](const char* text){SDL_Event e{};e.type=SDL_TEXTINPUT;SDL_strlcpy(e.text.text,text,sizeof(e.text.text));handleEvent(e);};
 input("../reject");
 check(saveName_.empty(),"A save name escaped the named save directory");
 input("第一次纪录");key(SDLK_BACKSPACE,KMOD_NONE);input("录");
 render();click({520,234},false);
 std::string saveError;
 Game manual,named;
 auto namedPath=saveDir_/"named/第一次纪录.json";
 check(scene==Scene::Options&&named.load(namedPath,saveError)&&named.toJson()==before,"Options did not save the named session");
 const bool tablet=tabletFrontEnd_;tabletFrontEnd_=true;
 render();clickControl("为当前进度命名并保存");render();click({300,157},false);
 input("取消的存档");key(SDLK_RETURN,KMOD_NONE);
 check(menuView_==MenuView::Save&&!std::filesystem::exists(saveDir_/"named/取消的存档.json"),
       "Tablet keyboard Return committed a save instead of finishing text entry");
 key(SDLK_ESCAPE,KMOD_NONE);tabletFrontEnd_=tablet;
 check(scene==Scene::Options&&game.toJson()==before,"Cancel named save did not restore Options");
 game.resources[Gold]+=17;
 const auto changed=game.toJson();
 render();clickControl("打开本地存档列表");
 check(scene==Scene::Menu&&menuView_==MenuView::Load&&game.toJson()==changed,"Options load did not present a choice before reading");
 render();click({486,529},false);
 check(scene==Scene::Options&&game.toJson()==changed,"Cancel from the load selector did not return to Options");
 render();clickControl("为当前进度命名并保存");input("第一次纪录");render();click({520,234},false);
 check(menuView_==MenuView::Save&&saveOverwrite_&&named.load(namedPath,saveError)&&named.toJson()==before,
       "Existing named save was replaced without confirmation");
 key(SDLK_ESCAPE,KMOD_NONE);
 check(scene==Scene::Options,"Cancel overwrite did not return to Options");
 key(SDLK_ESCAPE,KMOD_NONE);
 const auto mapViewport=adventureMapRect();
 const int centerY=canvasLogicalSize().y-35;
 render();click({mapViewport.x+mapViewport.w-112,centerY},false);
 check(manual.load(saveDir_/"manual.json",saveError)&&manual.toJson()==changed,"Adventure save control did not write the live state");
 game.resources[Gold]+=1;
 render();click({mapViewport.x+mapViewport.w-37,centerY},false);
 check(scene==Scene::Menu&&menuView_==MenuView::Load,"Adventure load control did not open the selector");
 key(SDLK_ESCAPE,KMOD_NONE);
 check(scene==Scene::Adventure&&game.resources[Gold]==manual.resources[Gold]+1,"Escape from the load selector changed Adventure state");
 render();click({mapViewport.x+mapViewport.w-37,centerY},false);render();key(SDLK_RETURN,KMOD_NONE);
 check(scene==Scene::Adventure&&game.toJson()==changed,"Adventure Load did not restore the selected manual save");
 render();click({mapViewport.x+mapViewport.w-37,centerY},false);render();
 auto namedEntry=std::find_if(saveEntries_.begin(),saveEntries_.end(),[&](const auto& entry){return entry.path==namedPath;});
 check(namedEntry!=saveEntries_.end(),"Named save was missing from the load selector");
 click({465,147+int(namedEntry-saveEntries_.begin())*53},false);
 key(SDLK_RETURN,KMOD_NONE);
 check(scene==Scene::Adventure&&game.toJson()==before,"Load selector did not restore the named save");
 game=Game::create();sessionActive_=false;scene=Scene::Menu;key(SDLK_s,KMOD_NONE);
 check(manual.load(saveDir_/"manual.json",saveError)&&manual.toJson()==changed,"A cold menu overwrote the existing manual save");
 sessionActive_=previousSession;scene=Scene::Adventure;openOptions();toastUntil_=0;render();
 const auto music=volumeTrack(0);
 click({music.x+1,music.y+15},false);check(settings_.music==0&&game.toJson()==before,"Music volume changed game state");
 render();check(!controlFor("降低音乐音量").enabled,"Decrease remained enabled at zero volume");
 clickControl("提高音乐音量");check(settings_.music==1,"Volume increase did not advance one step");
 render();clickControl("降低音乐音量");check(settings_.music==0,"Volume decrease did not move back one step");
 render();auto track=volumeTrack(1);
 mouse(SDL_MOUSEBUTTONDOWN,track.x+5,track.y+10);check(optionsDragging_==1,"Effects volume did not capture mouse");mouse(SDL_MOUSEMOTION,track.x+1000,track.y+10);mouse(SDL_MOUSEBUTTONUP,track.x+1000,track.y+10);
 check(settings_.effects==9&&optionsDragging_<0&&scene==Scene::Options&&game.toJson()==before,"Effects volume drag triggered another control");
 mouse(SDL_MOUSEBUTTONDOWN,track.x+10,track.y+10);SDL_Event lost{};lost.type=SDL_WINDOWEVENT;lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;handleEvent(lost);check(optionsDragging_<0&&!mouseLeftDown_&&pressedButton_<0,"Focus loss retained volume capture");
 key(SDLK_END,KMOD_SHIFT);clickControl("切换静音（F10）");
 check(settings_.muted&&settings_.effects==9,"Volume keyboard or mute control failed");shot("options-muted");key(SDLK_F10,KMOD_NONE);
 selectTab(OptionsTab::Adventure);
 check(volumeTrack(0).w==0&&volumeTrack(1).w==0,"Adventure remains clickable as an unseen volume slider");
 clickControl("英雄移动动画速度 1 / 4");clickControl("地图边缘滚动速度 3 / 3");
 clickControl("显示英雄路线，需再次点击确认移动");clickControl("鼠标指向城镇建筑时显示轮廓");
 check(settings_.heroSpeed==0&&settings_.scrollSpeed==2&&!settings_.showPath&&!settings_.townOutlines,"Client options did not change");shot("options-changed");
 ClientSettings saved;std::string error;check(saved.load(saveDir_/"client-options.json",error)&&saved==settings_,"Client options did not persist");key(SDLK_ESCAPE,KMOD_NONE);check(scene==Scene::Adventure&&game.toJson()==before,"Closing options changed game state");
 render();Point goal=mapScreen({4,21});click(goal,false);check(marching_&&!route_.empty(),"Disabling move paths did not start movement on the first click");shot("adventure-no-move-path");
 auto mapFile=directory/"adventure-no-move-path.png";SDL_Surface*source=IMG_Load(mapFile.string().c_str());check(source,"Map pixel capture could not load");SDL_Surface*map=SDL_ConvertSurfaceFormat(source,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(source);check(map,"Map pixel format conversion failed");
 int colored=0;double scale=map->w/800.;for(int y=int(100*scale);y<int(500*scale);y++)for(int x=int(100*scale);x<int(500*scale);x++){auto*p=static_cast<Uint8*>(map->pixels)+y*map->pitch+x*4;if(int(p[0])+p[1]+p[2]>50)colored++;}SDL_FreeSurface(map);check(colored>20000*scale*scale,"Map content disappeared after closing system options");
 auto bytes=[](const std::filesystem::path&p){std::ifstream input(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(input),{});};
 auto repeated=saveDir_/"repeated-map.png";check(screenshot(repeated)&&bytes(repeated)==bytes(mapFile),"Reading the retained frame changed its pixels");render();check(screenshot(repeated)&&bytes(repeated)==bytes(mapFile),"Consecutive map frames changed without a state change");
 marching_=false;route_.clear();destination_.reset();
 scene=Scene::Town;key(SDLK_o,KMOD_NONE);shot("options-town");key(SDLK_RETURN,KMOD_NONE);check(scene==Scene::Town,"Default Return did not close town options");
 armyReturn_=Scene::Town;splitReturn_=Scene::Army;scene=Scene::Split;check(audioTheme()=="town.castle","Auxiliary split lost its town music context");
 game.startBattle(15);scene=Scene::Battle;check(audioTheme()=="combat.1","Battle did not select combat music");openOptions();
 check(audioTheme()=="combat.1","Battle options interrupted combat music");
 const auto battleState=game.toJson();
 tabletFrontEnd_=true;
 render();check(optionsTab_==OptionsTab::Battle,"Opening options in combat did not select the Battle tab");
 selectTab(OptionsTab::General);
 selectTab(OptionsTab::Battle);
 clickControl("切换战场六边格显示（F6）");
 check(!settings_.battleGrid&&game.toJson()==battleState,"Battle grid option changed the combat state");
 shot("options-battle");
 clickControl("标出当前部队可以移动到的格子");
 clickControl("在战场的数量牌下方显示部队生命条");
 clickControl("显示战场上方的行动顺序与单位查看入口");
 check(!settings_.battleReachable&&!settings_.battleHealthBars&&!settings_.battleTurnOrderVisible&&game.toJson()==battleState,
       "Battle display settings affected combat state or did not toggle");
 check(saved.load(saveDir_/"client-options.json",error)&&saved==settings_,"Battle display options were not persisted");
 const auto olderOptions=saveDir_/"client-options-before-battle-tabs.json";
 std::ofstream(olderOptions)<<R"({"version":1,"music":3,"effects":4,"muted":false})";
 check(saved.load(olderOptions,error)&&saved.music==3&&saved.effects==4&&saved.battleReachable&&
       saved.battleHealthBars&&saved.battleTurnOrderVisible,"Earlier options were not loaded with safe defaults");
 key(SDLK_ESCAPE,KMOD_NONE);render();
 const auto queueButton=[](const auto& b){return b.hint.starts_with("查看")&&b.hint.find(" · 数量 ")!=std::string::npos;};
 check(std::none_of(buttons_.begin(),buttons_.end(),queueButton)&&game.toJson()==battleState,
       "Hiding the action queue retained clickable queue controls or changed combat");
 tabletFrontEnd_=tablet;
 scene=Scene::Menu;check(audioTheme()=="menu.main","Main menu retained the suspended battle theme");
 game.battle.reset();game.report.emplace();scene=Scene::Report;game.result=1;game.report->won=true;check(audioTheme()=="report.scenario-win","Scenario victory used ordinary battle music");
 game.result=-1;game.report->won=false;check(audioTheme()=="report.ultimate-loss","Scenario defeat used ordinary battle music");
 game.result=0;check(audioTheme()=="report.loss","Ordinary battle defeat used scenario music");game=Game::create();settings_=ClientSettings{};
 tabletFrontEnd_=true;scene=Scene::Adventure;render();openOptions();
 check(optionsTab_==OptionsTab::Battle,"Tablet options lost the last selected tab after returning to the map");
 key(SDLK_ESCAPE,KMOD_NONE);tabletFrontEnd_=tablet;
 // Exercise the native window-point boundary, including letterboxing and a
 // stale release position observed with SDL2-compat on the Retina desktop.
 auto raw=[this](Point logical){int w=0,h=0;SDL_GetWindowSize(window_,&w,&h);auto layout=displayLayout(w,h,w,h,scene==Scene::Adventure);return Point{int(std::lround(layout.pointX+(logical.x+.5)*layout.pointScale)),int(std::lround(layout.pointY+(logical.y+.5)*layout.pointScale))};};
 auto nativeMouse=[this](Uint32 type,Point p){SDL_Event e{};e.type=type;if(type==SDL_MOUSEMOTION){e.motion.x=p.x;e.motion.y=p.y;}else{e.button.button=SDL_BUTTON_LEFT;e.button.x=p.x;e.button.y=p.y;}handleNativeEvent(e);};
 auto nativeClick=[&](Point p){nativeMouse(SDL_MOUSEBUTTONDOWN,raw(p));nativeMouse(SDL_MOUSEBUTTONUP,{1,1});};
 for(auto size:{Point{1280,720},Point{640,480}}){
  scene=Scene::Town;SDL_SetWindowSize(window_,size.x,size.y);SDL_Event resized{};resized.type=SDL_WINDOWEVENT;resized.window.event=SDL_WINDOWEVENT_SIZE_CHANGED;handleNativeEvent(resized);
  auto center=windowPoint({size.x/2,size.y/2});check(center==Point{400,300},"Resized native pointer center changed");
  if(size.x==1280)check(windowPoint({0,360}).x<0,"Letterbox mapped into the game canvas");
  scene=Scene::Adventure;render();nativeMouse(SDL_MOUSEMOTION,raw({100,100}));nativeClick({727+canvasLogicalSize().x-800,308});
  check(scene==Scene::Options&&optionsReturn_==Scene::Adventure,"Native computer button used a stale hover or release position");
  shot(size.x==1280?"options-wide":"options-small");
  const auto musicTrack=volumeTrack(0);
  nativeMouse(SDL_MOUSEBUTTONDOWN,raw({musicTrack.x+2,musicTrack.y+15}));
  nativeMouse(SDL_MOUSEMOTION,raw({musicTrack.x+musicTrack.w*11/20,musicTrack.y+15}));nativeMouse(SDL_MOUSEBUTTONUP,{1,1});
  check(settings_.music==5&&optionsDragging_<0&&!mouseLeftDown_,"Native volume drag lost its motion or release position");
  key(SDLK_ESCAPE,KMOD_NONE);render();auto state=game.toJson();nativeMouse(SDL_MOUSEBUTTONDOWN,{0,0});nativeMouse(SDL_MOUSEBUTTONUP,{0,0});
  check(scene==Scene::Adventure&&game.toJson()==state,"Outside native click changed the game");
 }
 SDL_SetWindowSize(window_,1000,750);nativePointer_.reset();scene=Scene::Town;render();
 int armyCount=game.hero.army[0].count;nativeMouse(SDL_MOUSEBUTTONDOWN,raw({332,516}));nativeMouse(SDL_MOUSEMOTION,raw({332,418}));nativeMouse(SDL_MOUSEBUTTONUP,{1,1});
 check(game.hero.army[0].empty()&&game.town.garrison[0].count==armyCount&&!armyDrag_,"Native Retina army drag failed");
 render();nativeMouse(SDL_MOUSEBUTTONDOWN,raw({332,418}));nativeMouse(SDL_MOUSEMOTION,raw({332,516}));nativeMouse(SDL_MOUSEBUTTONUP,{1,1});
 check(game.hero.army[0].count==armyCount&&game.town.garrison[0].empty(),"Native army return drag changed unit counts");
 nativeMouse(SDL_MOUSEBUTTONDOWN,raw({332,516}));SDL_Event lostNative{};lostNative.type=SDL_WINDOWEVENT;lostNative.window.event=SDL_WINDOWEVENT_FOCUS_LOST;handleNativeEvent(lostNative);
 check(!nativePointer_&&!armyDrag_&&!mouseLeftDown_,"Native focus loss retained pointer capture");
 settings_=ClientSettings{};scene=Scene::Town;
}
}
