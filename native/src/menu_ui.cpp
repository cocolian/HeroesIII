#include "h3/renderer.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace h3 {
namespace {
struct MenuItem {const char*asset;SDL_Rect rect;int labelY;};
// Original DEF canvases have different widths; their text shares one center.
constexpr MenuItem Items[]={
 {"mmenung.def",{540,18,207,121},50},
 {"mmenulg.def",{531,129,226,120},49},
 {"mmenuhs.def",{524,242,239,106},39},
 {"mmenucr.def",{557,346,173,110},42},
 {"mmenuqt.def",{587,459,114,102},29},
};
}
std::string Desktop::frontEndPath(const std::string& filename)const{
 // A personal device build may bundle a few licensed images locally. The
 // public source and ordinary builds keep the previous stand-alone fallback.
 for(const auto* directory:{"LicensedUI/","gog/.reference-ui/complete/"}){
  const auto local=directory+filename+".png";
  if(std::filesystem::is_regular_file(root_/local))return local;
 }
 if(filename=="gamselbk")return "assets/demo/ui/sod-mainmenu.png";
 if(!demo_.contains("pcx"))return {};
 const auto& catalog=demo_["pcx"];
 auto at=catalog.find(filename+".pcx");
 return at==catalog.end()?std::string{}:(*at)["file"].get<std::string>();
}
bool Desktop::frontEndImage(const std::string& filename,SDL_Rect rectangle){
 auto path=frontEndPath(filename);
 return !path.empty()&&art(path,rectangle,{},false);
}
bool Desktop::frontEndBackdrop(const std::string& filename){
 if(scene!=Scene::Menu&&scene!=Scene::Loading&&scene!=Scene::Scenario&&scene!=Scene::Maps)
  return frontEndImage(filename,{0,0,800,600});
 auto path=frontEndPath(filename);if(path.empty())return false;
 auto& plate=image(path,false);if(!plate.texture||plate.w<=0||plate.h<=0||frontLayout_.pixelScale<=0)return false;
 const float scale=std::max(float(frontOutputWidth_)/plate.w,float(frontOutputHeight_)/plate.h);
 const float w=scale*plate.w,h=scale*plate.h;
 frontCover_={(frontOutputWidth_-w)*.5f,0,w,h};
 const auto scaleCanvas=float(frontLayout_.pixelScale);
 SDL_FRect inner{(frontCover_.x-frontLayout_.pixelX)/scaleCanvas,
                 (frontCover_.y-frontLayout_.pixelY)/scaleCanvas,w/scaleCanvas,h/scaleCanvas};
 if(SDL_RenderCopyF(renderer_,plate.texture,nullptr,&inner)!=0)return false;
 frontBackground_=plate.texture;return true;
}
void Desktop::loading(){
 if(!frontEndBackdrop("loadbar")){
  panel({0,0,800,600});centerText("正在加载…",{230,263,340,55},22);
 }
 for(int i=0;i<std::clamp(loadingSteps_,0,20);++i)
  if(!frame("loadprog.def",0,i,{395+i*18,548,16,16}))
   box({395+i*18,548,16,16},{217,178,78,255});
}
void Desktop::showLoading(int completed){
 if(!asynchronousSave_||background_||!(SDL_GetWindowFlags(window_)&SDL_WINDOW_SHOWN))return;
 auto previous=scene;scene=Scene::Loading;loadingSteps_=completed;
 render();scene=previous;
}
bool Desktop::menuButtonContains(const std::string&name,SDL_Rect bounds,Point point){
 if(point.x<bounds.x||point.y<bounds.y||point.x>=bounds.x+bounds.w||point.y>=bounds.y+bounds.h)return false;
 int x=point.x-bounds.x,y=point.y-bounds.y;
 // Text is a continuous click target, including spaces and letter counters.
 for(const auto&item:Items)if(name==item.asset&&y>=item.labelY&&y<item.labelY+36)return true;
 auto key="#menu-hit#"+name;auto found=masks_.find(key);
 if(found==masks_.end()){
  const auto&animation=demo_["def"][name];const auto&frames=animation["groups"]["0"];
  PixelMask mask{bounds.w,bounds.h,std::vector<uint8_t>(size_t(bounds.w)*bounds.h)};
  for(int index=0;index<3;index++){
   const auto&f=frames[index];auto*page=readSurface(animation["pages"][f["page"].get<int>()]["file"],false);if(!page)continue;
   int left=f["offset"][0],top=f["offset"][1],sx=f["rect"][0],sy=f["rect"][1],w=f["rect"][2],h=f["rect"][3];
   for(int row=0;row<h;row++)for(int col=0;col<w;col++)if(left+col<mask.width&&top+row<mask.height&&static_cast<Uint8*>(page->pixels)[(sy+row)*page->pitch+(sx+col)*4+3]>128)mask.pixels[size_t(top+row)*mask.width+left+col]=1;
   SDL_FreeSurface(page);
  }
  found=masks_.emplace(key,std::move(mask)).first;
 }
 return found->second.contains(x,y);
}
void Desktop::menuButton(SDL_Rect bounds,const std::string&name,std::function<void()>action){
 int id=int(buttons_.size());bool hover=menuButtonContains(name,bounds,{mouseX_,mouseY_})||focus_==id;
 bool pressed=mouseLeftDown_&&pressedScene_==scene&&pressedButton_==id&&hover;
 frame(name,0,pressed?1:hover?2:0,bounds);
 const std::map<std::string,std::string> hints={{"mmenung.def","新游戏：选择阵营并开始新的练习地图（N）"},{"mmenulg.def","读取已保存的游戏（L）"},{"mmenuhs.def","查看本局练习图通关成绩（H）"},{"mmenucr.def","查看制作与素材来源说明（C）"},{"mmenuqt.def","退出游戏（Q）"}};
 buttons_.push_back({bounds,std::move(action),true,[this,name,bounds](Point p){return menuButtonContains(name,bounds,p);},hints.at(name)});
}
bool Desktop::menuSaveExists(int slot)const{
 std::error_code error;
 return std::filesystem::is_regular_file(saveDir_/(slot==0?"manual.json":"autosave.json"),error);
}
void Desktop::openMenuLoad(){
 if(scene==Scene::Menu&&menuView_==MenuView::Load)return;
 menuLoadReturn_=scene;
 marching_=false;
 cancelPointer();
 flushAutosave();
 scene=Scene::Menu;
 menuView_=MenuView::Load;
 menuSaveChoice_=menuSaveExists(0)?0:1;
 focus_=-1;
 toastUntil_=0;
}
void Desktop::closeMenuLoad(){
 scene=menuLoadReturn_;
 menuView_=MenuView::Main;
 focus_=-1;
 toastUntil_=0;
}
void Desktop::menuLoad(){
 constexpr SDL_Color Gold{236,213,130,255},Muted{175,166,150,255};
 if(!frontEndImage("loadgame",{114,312,300,48}))centerText("读取游戏",{114,312,300,48},26,Gold);
 if(!frontEndImage("gselpop1",{405,7,370,585}))panel({405,7,370,585});
 centerText("读取游戏 · 本地存档",{427,27,326,30},19,Gold);
 for(int slot=0;slot<2;++slot){
  const SDL_Rect row{427,127+slot*58,326,48};
  bool available=menuSaveExists(slot);
  button(row,slot==0?"手动存档":"自动存档",[this,slot]{menuSaveChoice_=slot;},available,
         false,available?"选择存档后点击读取；不覆盖另一个存档":"该栏位还没有存档");
  if(menuSaveChoice_==slot&&available)outline(row,Gold);
 }
 centerText("先选存档，再点击读取。",{427,295,326,27},13,Muted);
 originalButton({453,514,64,32},"icancel.def",0,[this]{closeMenuLoad();},true,-1,"取消读档，返回上一界面（Esc）");
 originalButton({653,514,64,32},"iokay.def",0,[this]{load(menuSaveChoice_==1,false);},
                menuSaveExists(menuSaveChoice_),-1,"读取选中的存档（Enter）");
}
void Desktop::menu(){
 frontEndBackdrop("gamselbk");
 if(menuView_==MenuView::NewGame){
  panel({188,176,424,248});
  centerText("新游戏",{214,193,372,42},24);
  button({234,258,332,54},"单人场景",[this]{
   mapsFromMenu_=true;mapsAdvanced_=false;scene=Scene::Maps;
   mapPage_=selectedMap_/6;focus_=-1;
  });
  button({294,350,212,39},"返回主菜单",[this]{menuView_=MenuView::Main;focus_=-1;});
  return;
 }
 if(menuView_==MenuView::ConfirmQuit){
  panel({172,210,456,188});
  centerText("结束游戏？",{194,223,412,40},24);
  centerText(sessionActive_?"当前进度将写入自动存档。":"确认结束游戏。",{194,274,412,30},15);
  button({218,329,152,40},"取消",[this]{cancelQuit();});
  button({430,329,152,40},sessionActive_?"保存并退出":"确认退出",[this]{finishQuit();});
  return;
 }
 if(menuView_==MenuView::Quit){
  panel({156,228,488,191});
  centerText(quitSaved_?"进度已保存，本局已结束":"游戏已结束",{178,242,444,46},23);
  centerText("从屏幕底边上滑可回到 iPad 主屏幕。",{176,302,448,34},15);
  button({313,357,174,39},"返回主菜单",[this]{cancelQuit();});
  return;
 }
 if(menuView_==MenuView::Load){menuLoad();return;}
 if(menuView_!=MenuView::Main){
  constexpr SDL_Color Gold{236,213,130,255},Muted{189,171,135,255};
  panel({100,92,600,416});text(menuView_==MenuView::Scores?"最高得分":"制作组",132,113,24,Gold);
  if(menuView_==MenuView::Scores){
   text("边境练习图 · 本局通关成绩",132,166,16,Gold);
   if(game.result==1){text("英雄："+shownHeroName(game.hero),132,219,18);text("完成天数："+std::to_string(game.day),132,268,18);text("获得经验："+std::to_string(game.hero.xp),132,317,18);}
   else text("尚未完成本局练习地图",132,230,18,Muted);
  }else{
   text("原作",132,166,17,Gold);text("New World Computing",132,201,19);text("The 3DO Company",132,239,19);
   text("当前实现",132,301,17,Gold);text("C++20 / SDL2 原生开发项目",132,336,18);text("原版图像与音频来自公开试玩资料",132,377,14,Muted);
  }
  originalButton({610,452,64,32},"iokay.def",0,[this]{menuView_=MenuView::Main;focus_=-1;});return;
 }
 menuButton(Items[0].rect,Items[0].asset,[this]{openNewGame();});
 menuButton(Items[1].rect,Items[1].asset,[this]{openMenuLoad();});
 menuButton(Items[2].rect,Items[2].asset,[this]{menuView_=MenuView::Scores;focus_=-1;});
 menuButton(Items[3].rect,Items[3].asset,[this]{menuView_=MenuView::Credits;focus_=-1;});
 menuButton(Items[4].rect,Items[4].asset,[this]{requestQuit();});
}
void Desktop::requestQuit(){
 if(!tabletFrontEnd_){finishQuit();return;}
 if(scene==Scene::Menu&&(menuView_==MenuView::ConfirmQuit||menuView_==MenuView::Quit))return;
 marching_=false;cancelPointer();
 quitReturn_=scene;quitReturnMenu_=menuView_;
 scene=Scene::Menu;menuView_=MenuView::ConfirmQuit;focus_=-1;
}
void Desktop::finishQuit(){
 marching_=false;cancelPointer();
 // Finish prior snapshots before writing the most recent state to the same file.
 if(autosave_)autosave_->flush();
 if(sessionActive_){
  std::string error;
  if(!game.save(saveDir_/"autosave.json",error)){
   say("退出前存档失败："+error);
   return;
  }
 }
 if(autosave_)autosave_->takeError();
 autosaveDirty_=false;
 quitSaved_=sessionActive_;sessionActive_=false;
 route_.clear();destination_.reset();autoCombat_=false;battleMotion_.clear();
 if(!tabletFrontEnd_){running_=false;return;}
#ifdef __IPHONEOS__
 SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR,"0");
#endif
 scene=Scene::Menu;menuView_=MenuView::Quit;focus_=-1;
}
void Desktop::cancelQuit(){
 if(menuView_==MenuView::ConfirmQuit){
  scene=quitReturn_;menuView_=quitReturnMenu_;focus_=-1;toastUntil_=0;
  return;
 }
#ifdef __IPHONEOS__
 SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR,"2");
#endif
 menuView_=MenuView::Main;focus_=-1;toastUntil_=0;
}
void Desktop::openNewGame(){
 mapsFromMenu_=mapsAdvanced_=false;
 if(tabletFrontEnd_){scene=Scene::Menu;menuView_=MenuView::NewGame;}
 else scene=Scene::Scenario;
 mapPage_=selectedMap_/6;focus_=-1;
}
void Desktop::menuRenderTests(const std::filesystem::path&directory){
 auto check=[](bool ok,const char*message){if(!ok)throw std::runtime_error(message);};
 int oldW=0,oldH=0;SDL_GetWindowSize(window_,&oldW,&oldH);SDL_SetWindowSize(window_,800,600);auto previous=settings_;
 game=Game::create();scene=Scene::Menu;menuView_=MenuView::Main;fixedAnimationTime_=0;mouseX_=mouseY_=-1000;focus_=-1;toastUntil_=0;cancelPointer();auto before=game.toJson();
 auto shot=[&](const char*name){toastUntil_=0;render();check(screenshot(directory/(std::string(name)+".png")),"Original menu screenshot failed");};
 settings_.hdArtwork=false;
 scene=Scene::Loading;loadingSteps_=1;shot("original-loading-start");
 check(buttons_.empty()&&game.toJson()==before,"Loading screen changed gameplay or exposed actions");
 loadingSteps_=20;shot("original-loading-complete");scene=Scene::Menu;
 shot("menu-original-classic");check(buttons_.size()==5,"Main menu must have its original five entries");
 for(int i=0;i<5;i++)check(buttons_[i].rect.w==Items[i].rect.w&&buttons_[i].rect.h==Items[i].rect.h,"Menu distorted an original DEF canvas");
 check(!menuButtonContains(Items[0].asset,Items[0].rect,{540,18}),"Transparent corner is clickable");
 mouseX_=600;mouseY_=80;shot("menu-original-hover");SDL_Event e{};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=600;e.button.y=80;handleNativeEvent(e,true);check(pressedButton_==0,"Original New Game press was not captured");shot("menu-original-pressed");
 e.type=SDL_MOUSEBUTTONUP;handleNativeEvent(e,true);check(scene==Scene::Scenario,"Original New Game did not open scenario selection");
 scene=Scene::Menu;mouseX_=mouseY_=-1000;render();click({600,295},false);check(scene==Scene::Menu&&menuView_==MenuView::Scores,"High Score was wired to another feature");shot("menu-scores");key(SDLK_ESCAPE,KMOD_NONE);check(menuView_==MenuView::Main,"High Score Escape did not return to the main menu");
 render();click({640,405},false);check(menuView_==MenuView::Credits,"Credits was wired to Continue Game");shot("menu-credits");render();click({642,468},false);check(menuView_==MenuView::Main,"Credits acknowledgement failed");
 std::string error;check(game.save(saveDir_/"manual.json",error),"Menu load fixture could not save");
 game.resources[Gold]-=3;auto autoSave=game.toJson();
 check(game.save(saveDir_/"autosave.json",error),"Menu automatic load fixture could not save");
 game.resources[Gold]-=1;auto live=game.toJson();render();
 click({640,191},false);check(menuView_==MenuView::Load&&game.toJson()==live,"Load Game skipped the save selector");
 shot("original-load-selector");
 click({595,206},false);render();click({685,530},false);
 check(scene==Scene::Adventure&&game.toJson()==autoSave,"Load selector did not read the selected automatic save");
 scene=Scene::Menu;render();click({640,191},false);render();
 key(SDLK_RETURN,KMOD_NONE);check(scene==Scene::Adventure&&game.toJson()==before,"Load selector did not restore the manual save");
 scene=Scene::Menu;mouseX_=mouseY_=-1000;toastUntil_=0;render();e.type=SDL_MOUSEBUTTONDOWN;e.button.x=600;e.button.y=80;handleNativeEvent(e,true);e.type=SDL_MOUSEBUTTONUP;e.button.x=450;e.button.y=80;handleNativeEvent(e,true);check(scene==Scene::Menu,"Dragging off New Game still activated it");
 mouseX_=mouseY_=-1000;settings_.hdArtwork=true;SDL_SetWindowSize(window_,2560,1920);shot("menu-original-retina");
 SDL_SetWindowSize(window_,1512,982);shot("menu-original-wide");auto layout=displayLayout(1512,982,1512,982,false);check(layout.width==800&&layout.height==600,"Wide menu lost its original aspect ratio");
 SDL_SetWindowSize(window_,800,600);render();key(SDLK_i,KMOD_NONE);check(scene==Scene::Codex,"Codex lost its menu keyboard access");scene=Scene::Menu;render();key(SDLK_h,KMOD_NONE);check(menuView_==MenuView::Scores,"Original H hotkey did not open High Score");key(SDLK_ESCAPE,KMOD_NONE);key(SDLK_c,KMOD_NONE);check(menuView_==MenuView::Credits,"Original C hotkey did not open Credits");key(SDLK_ESCAPE,KMOD_NONE);
 const bool tablet=tabletFrontEnd_;tabletFrontEnd_=false;
 render();click({640,510},false);
 check(!running_&&!sessionActive_,"Desktop Quit did not end the session");running_=true;
 check(game.toJson()==before,"Menu navigation changed game state or RNG");
 tabletFrontEnd_=true;SDL_SetWindowSize(window_,1133,744);
 scene=Scene::Menu;menuView_=MenuView::Main;shot("menu-ipad-fullbleed");
 int outputW=0,outputH=0;SDL_GetRendererOutputSize(renderer_,&outputW,&outputH);
 check(frontComposited_&&frontFrame_.w==outputW&&frontFrame_.h==outputH,
       "iPad menu retained a letterboxed output");
 auto* full=IMG_Load((directory/"menu-ipad-fullbleed.png").string().c_str());
 check(full&&full->w==outputW&&full->h==outputH,"Menu capture is not the full iPad frame");
 auto* pixels=SDL_ConvertSurfaceFormat(full,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(full);
 check(pixels!=nullptr,"Cannot verify menu pixels");
 auto colorfulEdge=[&](int x){
  for(int y=outputH/10;y<outputH;y+=std::max(1,outputH/10)){
   const auto* p=static_cast<const Uint8*>(pixels->pixels)+y*pixels->pitch+4*x;
   if(int(p[0])+p[1]+p[2]>18)return true;
  }
  return false;
 };
 bool edges=colorfulEdge(2)&&colorfulEdge(outputW-3);SDL_FreeSurface(pixels);
 check(edges,"iPad menu has black bands at screen edges");
 click({600,80},false);check(scene==Scene::Menu&&menuView_==MenuView::NewGame,"iPad New Game did not open the mode chooser");
 shot("menu-ipad-new-game");
 click({400,280},false);check(scene==Scene::Maps&&mapsFromMenu_,"iPad single-player entry did not open the scenario list");
 selectMap(0);render();click({475,560},false);
 check(scene==Scene::Maps&&mapsAdvanced_,"iPad advanced options did not stay in the scenario list");
 key(SDLK_ESCAPE,KMOD_NONE);check(scene==Scene::Maps&&!mapsAdvanced_,"Opening settings did not return to the map list");
 key(SDLK_ESCAPE,KMOD_NONE);
 check(scene==Scene::Menu&&menuView_==MenuView::NewGame&&!mapsFromMenu_,"iPad map list could not return to the mode chooser");
 key(SDLK_ESCAPE,KMOD_NONE);check(menuView_==MenuView::Main,"iPad mode chooser could not return to the main menu");
 {
  Game previousSave;
  check(previousSave.load(saveDir_/"autosave.json",error),"Quit fixture could not load the existing autosave");
  game.resources[Gold]+=40;
  const auto latest=game.toJson();
  SDL_Event lifecycle{};lifecycle.type=SDL_APP_WILLENTERBACKGROUND;handleEvent(lifecycle);
  lifecycle.type=SDL_APP_DIDENTERFOREGROUND;handleEvent(lifecycle);
  Game preserved;
  check(preserved.load(saveDir_/"autosave.json",error)&&preserved.toJson()==previousSave.toJson(),
        "Backgrounding the cold menu overwrote an existing autosave");
  sessionActive_=true;scene=Scene::Adventure;openOptions();render();
  click({455,490},false);
  check(running_&&menuView_==MenuView::ConfirmQuit&&game.toJson()==latest,
        "iPad Quit skipped confirmation or changed progress");
  shot("menu-ipad-quit-confirmation");
  click({290,350},false);
  check(scene==Scene::Options&&sessionActive_,"Cancel Quit did not restore System Options");
  render();click({455,490},false);render();
  const auto validSaveDir=saveDir_;saveDir_/="manual.json";
  click({500,350},false);saveDir_=validSaveDir;
  check(running_&&sessionActive_&&menuView_==MenuView::ConfirmQuit&&!toast_.empty(),
        "A failed autosave ended the iPad session");
  render();click({500,350},false);
  check(running_&&!sessionActive_&&quitSaved_&&menuView_==MenuView::Quit&&game.toJson()==latest,
        "Confirmed iPad Quit failed to finish the saved session");
  check(preserved.load(saveDir_/"autosave.json",error)&&preserved.toJson()==latest,
        "Confirmed iPad Quit did not save the current state");
  shot("menu-ipad-quit");key(SDLK_ESCAPE,KMOD_NONE);
  check(menuView_==MenuView::Main,"iPad exit screen could not return to the menu");
  key(SDLK_ESCAPE,KMOD_NONE);
  check(scene==Scene::Menu,"A closed session resumed from the menu");
 }
 tabletFrontEnd_=tablet;mapsAdvanced_=false;
 std::ofstream(directory/"menu-audit.json")<<nlohmann::json{{"entries",{"New Game","Load Game","High Score","Credits","Quit"}},{"originalDEFAssets",true},{"localization","original English demo sprites"},{"normalHoverPressedStates",true},{"nativePressRelease",true},{"transparentCornersExcluded",true},{"dragOffCancels",true},{"loadRestoresProgress",true},{"highScoreAndCreditsCorrectDestinations",true},{"scoresScope","Current practice-run result only; original persistent rankings/scoring remain incomplete"},{"originalCanvasSizes",true},{"retinaScreenshot",{2560,1920}},{"wideWindowPoints",{1512,982}},{"gameStateAndRngUnchanged",true}}.dump(2)<<'\n';
 cancelPointer();menuView_=MenuView::Main;settings_=previous;SDL_SetWindowSize(window_,oldW,oldH);game=Game::create();scene=Scene::Town;fixedAnimationTime_=0;mouseX_=mouseY_=-1;focus_=-1;toastUntil_=0;
}
}
