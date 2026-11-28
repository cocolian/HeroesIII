#include "h3/renderer.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace h3 {
namespace {
constexpr int X=160,Y=56;
constexpr SDL_Color GoldColor{236,213,130,255},Accent{183,143,78,255},Muted{182,160,128,255};
constexpr SDL_Color Rail{112,83,56,255},Inset{40,29,23,255},PanelColor{61,43,32,255};
}
void Desktop::applyOptions(){if(audio_)audio_->settings(settings_);std::string error;if(!settings_.save(saveDir_/"client-options.json",error))say(error);}
void Desktop::openOptions(){
 if(scene==Scene::Options)return;
 clearOptionsBackdrop();
 if(tabletFrontEnd_&&presentedScene_==scene)optionsBackdrop_=copyCanvas();
 optionsReturn_=scene;
 scene=Scene::Options;
 focus_=-1;
 marching_=false;
 optionsDragging_=-1;
 armyDrag_.reset();
 mouseLeftDown_=false;
 pressedButton_=-1;
}
SDL_Rect Desktop::volumeTrack(int kind)const{return {X+28,Y+(kind?425:359),190,36};}
void Desktop::optionVolume(int kind,int x){int level=std::clamp((x-volumeTrack(kind).x)/19,0,9);int&volume=kind?settings_.effects:settings_.music;if(volume==level)return;volume=level;applyOptions();}
std::string Desktop::audioTheme()const{
 Scene context=scene;
 if(context==Scene::Menu&&menuContext_.texture){
  context=menuView_==MenuView::ConfirmQuit?quitReturn_:menuLoadReturn_;
  if(context==Scene::Menu&&menuView_==MenuView::ConfirmQuit)context=menuLoadReturn_;
 }
 if(context==Scene::Options)context=optionsReturn_;
 for(int depth=0;depth<4;depth++){if(context==Scene::Market)context=marketReturn_;else if(context==Scene::Army)context=armyReturn_;else if(context==Scene::Split)context=splitReturn_;else break;}
 if(context==Scene::Menu||context==Scene::Scenario||context==Scene::Help||context==Scene::Codex)return "menu.main";
 if(game.battle||battleMotion_.active())return audio_?audio_->battleTheme():"combat.1";
 if(context==Scene::Outcome)return game.result>0?"report.scenario-win":"report.ultimate-loss";
 if(game.report)return game.result>0?"report.scenario-win":game.result<0?"report.ultimate-loss":game.report->won?"report.win":"report.loss";
 if(context==Scene::Town||context==Scene::Build||context==Scene::BuildConfirm||context==Scene::Fort||context==Scene::Recruit||context==Scene::MageGuild||context==Scene::University)return "town."+Factions[game.town.faction].key;
 const auto*tile=game.tile(game.hero.pos);return std::string("terrain.")+(tile&&tile->terrain==Terrain::Dirt?"dirt":tile&&tile->terrain==Terrain::Sand?"sand":tile&&tile->terrain==Terrain::Water?"water":"grass");
}
void Desktop::updateAudio(){
 auto events=game.takeEvents();auto motionEvents=battleMotion_.takeEvents();if(!audio_)return;audio_->consume(events);audio_->consume(motionEvents);auto theme=audioTheme();audio_->music(theme,!theme.starts_with("report."));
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
 }
 buttons_.clear();
 box({0,0,800,600},{14,10,7,65});
 const SDL_Rect outer{X-16,Y+3,512,476};
 box({outer.x+4,outer.y+5,outer.w,outer.h},{11,8,6,178});
 box(outer,PanelColor);outline(outer,Accent);
 outline({outer.x+3,outer.y+3,outer.w-6,outer.h-6},Rail);
 box({X+18,Y+43,449,1},Accent);
 text("系统选项",X+18,Y+14,22,GoldColor);
 const char* context=optionsReturn_==Scene::Battle?"战斗":optionsReturn_==Scene::Town?"城镇":optionsReturn_==Scene::Menu?"主菜单":"冒险地图";
 rightText(context,{X+355,Y+12,111,30},14,Muted);

 auto section=[this](SDL_Rect r,const char* label){
  box(r,Inset);outline(r,Rail);text(label,r.x+10,r.y+7,15,GoldColor);
 };
 section({X+18,Y+50,208,211},"地图与画面");
 section({X+18,Y+271,208,198},"音频");
 section({X+236,Y+50,231,187},"画面元素");
 section({X+236,Y+259,231,210},"游戏进度");

 // Keep the return control first so Enter closes Options when no control has focus.
 saveControl({X+357,Y+415,99,47},optionsReturn_==Scene::Menu?"返回":"返回游戏",SaveIcon::Back,[this]{
  scene=optionsReturn_;focus_=-1;optionsDragging_=-1;
 },true,"确认选项并返回上一界面（Enter / Esc）");

 auto choice=[this](SDL_Rect r,const char* label,bool chosen,std::function<void()> action,const std::string& hint){
  box(r,chosen?SDL_Color{94,63,40,255}:PanelColor);
  outline(r,chosen?GoldColor:Rail);
  button(r,label,std::move(action),true,true,hint);
  centerText(label,r,13,chosen?GoldColor:Muted);
 };
 text("英雄移动速度",X+28,Y+78,13,Muted);
 const char* speeds[]={"慢","中","快","疾速"};
 for(int i=0;i<4;++i){
  choice({X+28+i*48,Y+97,45,32},speeds[i],settings_.heroSpeed==i,[this,i]{
   settings_.heroSpeed=i;applyOptions();
  },"英雄移动动画速度 "+std::to_string(i+1)+" / 4");
 }
 text("地图滚动速度",X+28,Y+140,13,Muted);
 for(int i=0;i<3;++i){
  choice({X+28+i*64,Y+159,61,32},speeds[i],settings_.scrollSpeed==i,[this,i]{
   settings_.scrollSpeed=i;applyOptions();
  },"地图边缘滚动速度 "+std::to_string(i+1)+" / 3");
 }
 text("画面质量",X+28,Y+202,13,Muted);
 choice({X+28,Y+221,93,32},"高清重绘",settings_.hdArtwork,[this]{settings_.hdArtwork=true;applyOptions();},"高清重绘（F7 切换）");
 choice({X+125,Y+221,93,32},"经典像素",!settings_.hdArtwork,[this]{settings_.hdArtwork=false;applyOptions();},"经典像素（F7 切换）");

 auto toggle=[this](SDL_Rect r,const char* label,bool ClientSettings::*setting){
  const bool active=settings_.*setting;
  box(r,PanelColor);outline(r,Rail);
  button(r,label,[this,setting]{settings_.*setting=!(settings_.*setting);applyOptions();},true,true,label);
  text(label,r.x+9,r.y+8,14,GoldColor);
  const SDL_Rect mark{r.x+r.w-39,r.y+5,31,r.h-10};
  box(mark,active?SDL_Color{95,65,42,255}:Inset);outline(mark,active?Accent:Rail);
  centerText(active?"开":"关",mark,12,active?GoldColor:Muted);
 };
 toggle({X+246,Y+81,210,37},"显示移动路径",&ClientSettings::showPath);
 toggle({X+246,Y+132,210,37},"显示战斗网格",&ClientSettings::battleGrid);
 toggle({X+246,Y+183,210,37},"城镇建筑描边",&ClientSettings::townOutlines);

 choice({X+140,Y+281,78,30},settings_.muted?"取消静音":"静音",settings_.muted,[this]{
  settings_.muted=!settings_.muted;applyOptions();
 },"切换静音（F10）");
 for(int kind=0;kind<2;++kind){
  const auto track=volumeTrack(kind);
  const int selected=kind?settings_.effects:settings_.music;
  const char* label=kind?"音效音量":"音乐音量";
  text(label,track.x,track.y-20,13,Muted);
  rightText(std::to_string(selected)+" / 9",{track.x+115,track.y-23,75,23},12,settings_.muted?Muted:GoldColor);
  box({track.x,track.y+15,track.w,7},Rail);
  for(int level=0;level<10;++level){
   const SDL_Rect r{track.x+level*19,track.y,19,track.h};
   box({r.x+2,r.y+15,r.w-3,7},!settings_.muted&&level<=selected?Accent:PanelColor);
   if(level==selected){
    box({r.x+6,r.y+7,8,23},PanelColor);
    outline({r.x+6,r.y+7,8,23},settings_.muted?Muted:GoldColor);
   }
   button(r,"",[this,kind,level]{
    (kind?settings_.effects:settings_.music)=level;applyOptions();
    if(kind&&audio_)audio_->effect("button.wav");
   },true,true,std::string(label)+" "+std::to_string(level)+" / 9，支持拖动");
  }
 }

 if(toastUntil_>SDL_GetTicks64())text(toast_,X+248,Y+241,11,GoldColor,213);
 saveControl({X+246,Y+298,99,48},"载入进度",SaveIcon::Folder,[this]{openMenuLoad();},true,"打开本地存档列表");
 saveControl({X+357,Y+298,99,48},"保存进度",SaveIcon::Disk,[this]{openMenuSave();},sessionActive_,
             sessionActive_?"为当前进度命名并保存":"开始或读入游戏后可保存");
 choice({X+246,Y+357,210,47},"返回主菜单",true,[this]{scene=Scene::Menu;menuView_=MenuView::Main;focus_=-1;},"回到主菜单，可用 Esc 继续当前游戏");
 const SDL_Rect quit{X+246,Y+415,99,47};
 box(quit,{82,43,37,255});outline(quit,{175,112,79,255});
 button(quit,"退出游戏",[this]{requestQuit();},true,true,"退出游戏（Q）");
 const int x=quit.x+12,y=quit.y+17;
 outline({x,y,9,13},Muted);
 SDL_SetRenderDrawColor(renderer_,GoldColor.r,GoldColor.g,GoldColor.b,GoldColor.a);
 SDL_RenderDrawLine(renderer_,x+4,y+6,x+15,y+6);
 SDL_RenderDrawLine(renderer_,x+12,y+3,x+15,y+6);
 SDL_RenderDrawLine(renderer_,x+12,y+9,x+15,y+6);
 centerText("退出游戏",{quit.x+30,quit.y,quit.w-33,quit.h},12,GoldColor);
}
void Desktop::optionsRenderTests(const std::filesystem::path&directory){
 auto check=[](bool ok,const char*message){if(!ok)throw std::runtime_error(message);};
 auto shot=[&](const char*name){toastUntil_=0;render();check(screenshot(directory/(std::string(name)+".png")),"Options screenshot failed");};
 auto mouse=[this](Uint32 type,int x,int y){SDL_Event e{};e.type=type;if(type==SDL_MOUSEMOTION){e.motion.x=x;e.motion.y=y;}else{e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;}handleEvent(e);};
 settings_=ClientSettings{};game=Game::create();scene=Scene::Adventure;marching_=false;route_.clear();camX_=4.5f;camY_=20.5f;auto before=game.toJson();std::string originalTheme=audioTheme();key(SDLK_o,KMOD_NONE);
 check(scene==Scene::Options&&optionsReturn_==Scene::Adventure&&audioTheme()==originalTheme,"Options did not preserve parent music context");shot("options-default");
 const bool previousSession=sessionActive_;
 sessionActive_=true;
 render();click({X+400,Y+322},false);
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
 render();click({X+400,Y+322},false);render();click({300,157},false);
 input("取消的存档");key(SDLK_RETURN,KMOD_NONE);
 check(menuView_==MenuView::Save&&!std::filesystem::exists(saveDir_/"named/取消的存档.json"),
       "Tablet keyboard Return committed a save instead of finishing text entry");
 key(SDLK_ESCAPE,KMOD_NONE);tabletFrontEnd_=tablet;
 check(scene==Scene::Options&&game.toJson()==before,"Cancel named save did not restore Options");
 game.resources[Gold]+=17;
 const auto changed=game.toJson();
 render();click({X+290,Y+322},false);
 check(scene==Scene::Menu&&menuView_==MenuView::Load&&game.toJson()==changed,"Options load did not present a choice before reading");
 render();click({486,529},false);
 check(scene==Scene::Options&&game.toJson()==changed,"Cancel from the load selector did not return to Options");
 render();click({X+400,Y+322},false);input("第一次纪录");render();click({520,234},false);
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
 click({X+29,Y+370},false);check(settings_.music==0&&game.toJson()==before,"Music volume changed game state");render();auto track=volumeTrack(1);
 mouse(SDL_MOUSEBUTTONDOWN,track.x+5,track.y+10);check(optionsDragging_==1,"Effects volume did not capture mouse");mouse(SDL_MOUSEMOTION,track.x+1000,track.y+10);mouse(SDL_MOUSEBUTTONUP,track.x+1000,track.y+10);
 check(settings_.effects==9&&optionsDragging_<0&&scene==Scene::Options&&game.toJson()==before,"Effects volume drag triggered another control");
 mouse(SDL_MOUSEBUTTONDOWN,track.x+10,track.y+10);SDL_Event lost{};lost.type=SDL_WINDOWEVENT;lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;handleEvent(lost);check(optionsDragging_<0&&!mouseLeftDown_&&pressedButton_<0,"Focus loss retained volume capture");
 key(SDLK_END,KMOD_SHIFT);click({X+175,Y+296},false);
 check(settings_.muted&&settings_.effects==9,"Volume keyboard or mute control failed");shot("options-muted");key(SDLK_F10,KMOD_NONE);
 click({X+35,Y+111},false);click({X+185,Y+175},false);click({X+250,Y+99},false);click({X+250,Y+193},false);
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
 auto battleState=game.toJson();render();click({X+250,Y+148},false);
 check(!settings_.battleGrid&&game.toJson()==battleState,"Battle grid option changed the combat state");
 shot("options-battle");
 scene=Scene::Menu;check(audioTheme()=="menu.main","Main menu retained the suspended battle theme");
 game.battle.reset();game.report.emplace();scene=Scene::Report;game.result=1;game.report->won=true;check(audioTheme()=="report.scenario-win","Scenario victory used ordinary battle music");
 game.result=-1;game.report->won=false;check(audioTheme()=="report.ultimate-loss","Scenario defeat used ordinary battle music");
 game.result=0;check(audioTheme()=="report.loss","Ordinary battle defeat used scenario music");game=Game::create();settings_=ClientSettings{};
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
  nativeMouse(SDL_MOUSEBUTTONDOWN,raw({190,430}));nativeMouse(SDL_MOUSEMOTION,raw({292,430}));nativeMouse(SDL_MOUSEBUTTONUP,{1,1});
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
