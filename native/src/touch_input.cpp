#include "h3/renderer.hpp"
#include "h3/battle_layout.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <tuple>

namespace h3 {
namespace {
constexpr Uint32 HoldDelay=550;
constexpr int HoldSlop=9;
bool contains(SDL_Rect rect,Point point){
 SDL_Point p{point.x,point.y};return SDL_PointInRect(&p,&rect);
}
}
void Desktop::cancelPointer(bool clearTouch){
 restoreSystemCursor();rightHelp_=false;hintText_.clear();
 mouseLeftDown_=minimapDragging_=marketDragging_=recruitDragging_=drag_=false;
 pressedButton_=-1;armyDrag_.reset();optionsDragging_=-1;nativePointer_.reset();
 battleTouch_.reset();
 if(clearTouch){
  touchPoints_.clear();touchPrimary_.reset();touchMoved_=touchHeld_=touchPinching_=false;
  touchDistance_=0;touchMidpoint_.reset();
 }
}
bool Desktop::touchSplitTarget(Point p)const{
 if(sourceSlot_<0)return false;
 std::optional<std::pair<bool,int>> target;
 if(scene==Scene::Town)target=townArmyAt(p);
 if(scene==Scene::Army){
  for(bool garrison:{false,true}){
   if(garrison&&!garrisonObject_&&!game.visiting()&&armyReturn_!=Scene::Town)continue;
   for(int slot=0;slot<ArmySlots;++slot)
    if(contains({70+slot*76,garrison?287:170,72,65},p))target=std::pair{garrison,slot};
  }
 }
 return target&&*target!=std::pair{sourceGarrison_,sourceSlot_};
}
void Desktop::updateTouchHold(Uint32 now){
 if(!touchPrimary_||touchPinching_||touchMoved_||touchHeld_||scene!=touchScene_||
    background_||Uint32(now-touchStarted_)<HoldDelay)return;
 if(minimapDragging_||marketDragging_||recruitDragging_||optionsDragging_>=0)return;
 auto p=touchOrigin_;
 if(p.x<0||p.y<0||touchSplitTarget(p))return;
 // A long press replaces the primary click: it must never confirm a route,
 // activate a building or attack the unit being inspected on release.
 cancelPointer(false);
 touchHeld_=true;
 SDL_Event right{};right.type=SDL_MOUSEBUTTONDOWN;right.button.button=SDL_BUTTON_RIGHT;
 right.button.x=p.x;right.button.y=p.y;handleEvent(right);
}
void Desktop::touchEvent(const SDL_TouchFingerEvent& e){
 int width=0,height=0;SDL_GetWindowSize(window_,&width,&height);
 if(width<=0||height<=0)return;
 Point raw{std::clamp(int(std::lround(e.x*width)),0,width-1),std::clamp(int(std::lround(e.y*height)),0,height-1)};
 Point p=windowPoint(raw);
 if(e.type==SDL_FINGERDOWN){
  touchPoints_[e.fingerId]=raw;
  if(touchPoints_.size()==1&&!touchPinching_){
   touchPrimary_=e.fingerId;touchOrigin_=p;touchStarted_=e.timestamp;touchScene_=scene;
   touchMoved_=touchHeld_=false;
  }else{
   cancelPointer(false);touchPrimary_.reset();touchPinching_=true;touchDistance_=0;
   touchMidpoint_.reset();
   if(touchPoints_.size()==2&&scene==Scene::Adventure&&touchScene_==scene&&
      std::all_of(touchPoints_.begin(),touchPoints_.end(),[&](const auto& finger){
       return contains(adventureMapRect(),windowPoint(finger.second));
      }))touchMidpoint_=std::array<float,2>{};
  }
 }else{
  auto found=touchPoints_.find(e.fingerId);if(found==touchPoints_.end())return;found->second=raw;
 }
 if(touchPinching_){
  if(touchPoints_.size()==2&&scene==Scene::Adventure&&touchMidpoint_&&e.type!=SDL_FINGERUP){
   auto first=touchPoints_.begin(),second=std::next(first);
   auto a=windowPoint(first->second),b=windowPoint(second->second);
   if(a.x>=0&&a.y>=0&&b.x>=0&&b.y>=0){
    double distance=std::hypot(a.x-b.x,a.y-b.y);
    auto map=adventureMapRect();
    std::array<float,2> midpoint{(a.x+b.x)*.5f-map.x-map.w/2,(a.y+b.y)*.5f-map.y-map.h/2};
    if(e.type==SDL_FINGERMOTION&&touchDistance_>1&&distance>1){
     const auto camera=mapCamera();const auto previousZoom=zoom_;
     zoom_=std::clamp(float(zoom_*(distance/touchDistance_)),.65f,1.8f);
     camX_=camera[0]+(*touchMidpoint_)[0]/(32*previousZoom)-midpoint[0]/(32*zoom_);
     camY_=camera[1]+(*touchMidpoint_)[1]/(32*previousZoom)-midpoint[1]/(32*zoom_);
     const auto clamped=mapCamera();camX_=clamped[0];camY_=clamped[1];
    }
    touchDistance_=distance;touchMidpoint_=midpoint;
   }
  }
  if(e.type==SDL_FINGERUP){
   touchPoints_.erase(e.fingerId);touchMidpoint_.reset();touchDistance_=0;
   if(touchPoints_.empty())touchPinching_=false;
  }
  return;
 }
 if(!touchPrimary_||*touchPrimary_!=e.fingerId)return;
 auto release=[&]{
  touchPoints_.erase(e.fingerId);touchPrimary_.reset();touchHeld_=touchMoved_=false;
  mouseX_=mouseY_=-1;
 };
 if(scene!=touchScene_&&!touchHeld_){
  cancelPointer(false);
  touchHeld_=true;
  if(e.type==SDL_FINGERUP)release();
  return;
 }
 touchMoved_|=std::hypot(p.x-touchOrigin_.x,p.y-touchOrigin_.y)>HoldSlop;
 if(e.type!=SDL_FINGERDOWN)updateTouchHold(e.timestamp);
 if(touchHeld_){
  if(touchMoved_||scene!=touchScene_||e.type==SDL_FINGERUP){rightHelp_=false;hintText_.clear();}
  if(e.type==SDL_FINGERUP)release();
  return;
 }
 // Match finger-scroll direction for paged content without turning a swipe
 // into a tap on the row that happened to be under the release position.
 const bool scrollable=(scene==Scene::Maps&&!mapsAdvanced_&&contains(MapListViewport,touchOrigin_))||
                       (scene==Scene::MapSearch&&contains(MapSearchList,touchOrigin_))||
                       (scene==Scene::Visit&&contains({194,212,412,148},touchOrigin_));
 if(scrollable&&touchMoved_&&e.type==SDL_FINGERUP){
  const int dx=p.x-touchOrigin_.x,dy=p.y-touchOrigin_.y;
  cancelPointer(false);
  if(std::abs(dy)>=42&&std::abs(dy)>std::abs(dx)){
   SDL_Event wheel{};wheel.type=SDL_MOUSEWHEEL;wheel.wheel.y=dy<0?-1:1;handleEvent(wheel);
  }
  release();return;
 }
 if(e.type==SDL_FINGERDOWN&&scene==Scene::Battle&&game.battle&&
    !battleMotion_.active()&&!autoCombat_&&game.battle->tacticsTeam<0&&
    pendingSpell_<0&&!pendingCreature_){
  const auto* actor=game.current();
  if(actor&&actor->team==0&&actor->unit!=CatapultUnit){
   const auto* target=battleTargetAt(battleFieldPoint(p),true);
   if(target&&target->team==1)
    battleTouch_=BattleTouch{actor->id,target->id,game.battle->round,p};
  }
 }
 if(battleTouch_){
  auto& press=*battleTouch_;
  constexpr int tapSlop=10;
  press.dragged|=std::hypot(p.x-press.origin.x,p.y-press.origin.y)>tapSlop;
  if(e.type==SDL_FINGERUP){
   auto captured=press;
   battleTouch_.reset();
   release();
   const auto* actor=game.current();
   if(!captured.dragged&&scene==Scene::Battle&&game.battle&&actor&&
      actor->id==captured.actor&&game.battle->round==captured.round&&
      pendingSpell_<0&&!pendingCreature_){
    const auto& units=game.battle->units;
    auto target=std::find_if(units.begin(),units.end(),[&](const CombatStack& unit){
     return unit.id==captured.target&&unit.team==1&&unit.hp>0;
    });
    if(target!=units.end())battleCellAction({target->x,target->y});
   }
  }
  return;
 }
 SDL_Event mouse{};
 bool split=e.type==SDL_FINGERUP&&!touchMoved_&&Uint32(e.timestamp-touchStarted_)>=HoldDelay&&touchSplitTarget(touchOrigin_);
 auto previous=pointerModifiers_;pointerModifiers_=split?KMOD_SHIFT:KMOD_NONE;
 if(e.type==SDL_FINGERMOTION){mouse.type=SDL_MOUSEMOTION;mouse.motion.x=p.x;mouse.motion.y=p.y;}
 else{mouse.type=e.type==SDL_FINGERDOWN?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP;mouse.button.button=SDL_BUTTON_LEFT;mouse.button.x=p.x;mouse.button.y=p.y;}
 handleEvent(mouse);pointerModifiers_=previous;
 if(e.type==SDL_FINGERUP)release();
}
void Desktop::touchRenderTests(const std::filesystem::path& directory){
 auto check=[](bool ok,const char*message){if(!ok)throw std::runtime_error(message);};
 int oldW=0,oldH=0;SDL_GetWindowSize(window_,&oldW,&oldH);SDL_SetWindowSize(window_,1133,744);
 auto raw=[&](Point p){auto layout=displayLayout(1133,744,1133,744,scene==Scene::Adventure,insetFrontEnd(),tabletBattleLayout());return Point{int(std::lround(layout.pointX+(p.x+.5)*layout.pointScale)),int(std::lround(layout.pointY+(p.y+.5)*layout.pointScale))};};
 Uint32 time=100;auto finger=[&](Uint32 type,SDL_FingerID id,Point p,int delay=50){SDL_Event e{};e.type=type;e.tfinger.type=type;e.tfinger.fingerId=id;e.tfinger.timestamp=time+=delay;e.tfinger.x=float(p.x)/1133;e.tfinger.y=float(p.y)/744;handleNativeEvent(e);};
 auto tap=[&](Point p,int duration=50){auto r=raw(p);finger(SDL_FINGERDOWN,1,r);finger(SDL_FINGERUP,1,r,duration);};
 const bool tablet=tabletFrontEnd_;tabletFrontEnd_=true;
 game=Game::create();battleMotion_.clear();scene=Scene::Menu;menuView_=MenuView::Main;selectMap(0);
 fixedAnimationTime_=1000;nextStep_=nextAI_=scrollTick_=0;cancelPointer();render();
 finger(SDL_FINGERDOWN,1,{1050,10});finger(SDL_FINGERUP,1,{1050,10});
 check(scene==Scene::Menu&&menuView_==MenuView::Main,"A tap in the iPad frame margin activated a menu action");
 tap({600,80});check(scene==Scene::Menu&&menuView_==MenuView::NewGame,"Touch New Game failed");
 render();tap({630,280});check(scene==Scene::Maps,"Touch single-player entry failed");
 render();tap({630,560});check(scene==Scene::Adventure,"Touch scenario start failed");
 camX_=4.5;camY_=20.5;zoom_=1;render();auto tile=mapScreen({7,21});tap(tile);tap(tile);check(marching_&&!route_.empty(),"Touch route selection/second tap did not march");
 for(int step=0;step<30&&marching_;step++){fixedAnimationTime_=*fixedAnimationTime_+10000;tick();}
 check(game.hero.pos==Point{7,21}&&game.resources[Gold]==11500,"Touch exploration/chest pickup failed");
 auto state=game.toJson();route_.clear();destination_.reset();render();auto map=adventureMapRect();Point start{map.x+map.w/2,map.y+map.h/2};auto camera=mapCamera();finger(SDL_FINGERDOWN,1,raw(start));finger(SDL_FINGERUP,1,raw({start.x-64,start.y}));render();check(!drag_&&!mouseLeftDown_&&std::abs(mapCamera()[0]-camera[0])>.5&&game.toJson()==state,"Touch final release did not pan map cleanly");
 camX_=10.5f;camY_=12.5f;
 Point mine{};const Object* visibleMine=nullptr;
 for(const auto& object:game.objects)if(object.type==ObjectType::Mine){
  camX_=object.pos.x+.5f;camY_=object.pos.y+.5f;
  const auto candidate=mapScreen(object.pos);
  if(adventureObjectAt(candidate)==&object){mine=candidate;visibleMine=&object;break;}
 }
 check(visibleMine!=nullptr,"Touch map inspection needs a visible mine");
 const auto mineName=visibleMine->name;
 finger(SDL_FINGERDOWN,1,raw(mine));updateTouchHold(time+HoldDelay-1);render();
 check(!rightHelp_&&!hintBounds_,"Map inspection opened before hold threshold");
 updateTouchHold(time+HoldDelay);render();
 check(rightHelp_&&hintBounds_&&hintText_.starts_with(mineName)&&hintText_.find("每日 +")!=std::string::npos,
       "Holding a mine did not show its name, owner and production while pressed");
 check(screenshot(directory/"touch-map-object-info.png"),"Touch map inspection screenshot failed");
 finger(SDL_FINGERUP,1,raw(mine),HoldDelay+50);render();
 check(!rightHelp_&&!hintBounds_&&route_.empty()&&!destination_&&game.toJson()==state,"Map inspection release changed gameplay");
 auto minePos=visibleMine->pos;
 game.tile(minePos)->seen=false;
 check(contextHintAt(mine)=="未探索","Context help revealed an unseen object");
 game.tile(minePos)->seen=true;
 auto mini=adventureMinimapRect();finger(SDL_FINGERDOWN,1,raw({mini.x+mini.w/4,mini.y+mini.h/4}));finger(SDL_FINGERUP,1,raw({mini.x+mini.w*3/4,mini.y+mini.h*3/4}));check(!minimapDragging_,"Touch minimap retained capture");
 camX_=18;camY_=14;
 const auto left=raw({start.x-35,start.y}),right=raw({start.x+105,start.y}),out=raw({start.x+175,start.y});
 auto worldX=[&](Point a,Point b){
  return mapCamera()[0]+((a.x+b.x)*.5f-map.x-map.w/2)/(32*zoom_);
 };
 auto anchor=worldX(windowPoint(left),windowPoint(right));
 finger(SDL_FINGERDOWN,1,left);finger(SDL_FINGERDOWN,2,right);float z=zoom_;finger(SDL_FINGERMOTION,2,out);
 check(std::abs(worldX(windowPoint(left),windowPoint(out))-anchor)<.02,"Pinch moved the map point under the fingers");
 finger(SDL_FINGERUP,1,left);finger(SDL_FINGERMOTION,2,right);finger(SDL_FINGERUP,2,right);
 check(zoom_>z&&touchPoints_.empty()&&!drag_&&!mouseLeftDown_&&game.toJson()==state,"Pinch triggered a map click or did not zoom");
 z=zoom_;auto mapFinger=raw(start),hudFinger=raw({mini.x+mini.w/2,mini.y+mini.h/2});
 finger(SDL_FINGERDOWN,1,mapFinger);finger(SDL_FINGERDOWN,2,hudFinger);
 finger(SDL_FINGERMOTION,2,{hudFinger.x,hudFinger.y+30});
 finger(SDL_FINGERUP,2,hudFinger);finger(SDL_FINGERUP,1,mapFinger);
 check(zoom_==z&&!destination_&&game.toJson()==state,"Pinch started on HUD altered map zoom or route");
 toastUntil_=0;render();check(screenshot(directory/"touch-ipad-mini-map.png"),"Touch map screenshot failed");
 auto controlCenter=[&](const char* hint){
  const auto found=std::find_if(buttons_.begin(),buttons_.end(),[&](const Button& control){
   return control.hint.starts_with(hint);
  });
  check(found!=buttons_.end()&&found->enabled,"Expected iPad touch control was missing or disabled");
  const auto& r=found->rect;
  if(scene==Scene::Adventure)check(r.x>=map.x+map.w,"An iPad action overlaps the adventure map viewport");
  return Point{r.x+r.w/2,r.y+r.h/2};
 };
 // Tap the two intended slots in each of the three tablet command rows.
 auto tapSidebar=[&](Point point,const char* hint,bool enabled=true){
  const auto button=std::find_if(buttons_.begin(),buttons_.end(),[&](const Button& control){
   return contains(control.rect,point)&&control.hint.starts_with(hint);
  });
  if(scene!=Scene::Adventure||point.x<map.x+map.w||button==buttons_.end()||button->enabled!=enabled)
   throw std::runtime_error(std::string("Unexpected iPad sidebar slot or availability: ")+hint);
  tap(point);
 };
 struct SidebarScreen {Point entry;const char* hint;Scene target;const char* closeHint;};
 constexpr SidebarScreen screens[]={
  {{1028,311},"藏宝图",Scene::Puzzle,"关闭藏宝图"},
  {{1060,311},"系统选项",Scene::Options,"确认选项并返回上一界面"},
  {{1028,344},"搜索此层",Scene::MapSearch,"取消"},
  {{1060,344},"查看英雄、生物",Scene::Codex,"关闭当前界面，返回上一界面"},
 };
 const auto searchFinger=raw(screens[2].entry);
 finger(SDL_FINGERDOWN,1,searchFinger);
 render();
 check(scene==Scene::Adventure&&pressedScene_==Scene::Adventure&&pressedButton_>=0&&
       buttons_[pressedButton_].hint.starts_with(screens[2].hint),"The iPad search control did not capture the press");
 check(screenshot(directory/"touch-adventure-tools-pressed.png"),"Pressed tablet toolbar capture failed");
 finger(SDL_FINGERUP,1,raw({980,344}));
 render();
 check(scene==Scene::Adventure&&game.toJson()==state,"Releasing outside the search control triggered an action");
 for(const auto& screen:screens){
  tapSidebar(screen.entry,screen.hint);
  check(scene==screen.target&&game.toJson()==state,"An iPad sidebar tap opened the wrong screen or changed the game");
  render();
  if(screen.target==Scene::Options){
   for(const auto& [hint,tab,file]:std::array{
        std::tuple{"显示冒险地图设置",OptionsTab::Adventure,"touch-options-adventure.png"},
        std::tuple{"显示战斗设置",OptionsTab::Battle,"touch-options-battle.png"},
        std::tuple{"显示常规设置",OptionsTab::General,"touch-options-general.png"}}){
    tap(controlCenter(hint));render();
    check(optionsTab_==tab&&game.toJson()==state,"Tapping an iPad options tab changed the game or opened the wrong page");
    check(screenshot(directory/file),"iPad options capture failed");
   }
   const int previousVolume=settings_.music;
   const auto track=volumeTrack(0);
   const int y=track.y+track.h/2;
   const auto low=raw({track.x+3,y}),high=raw({track.x+track.w-3,y});
   finger(SDL_FINGERDOWN,1,low);finger(SDL_FINGERMOTION,1,high);finger(SDL_FINGERUP,1,high);
   check(settings_.music==9&&optionsDragging_<0&&game.toJson()==state,"iPad volume drag failed or changed the game");
   tap({track.x+track.w*(2*previousVolume+1)/20,y});
   check(settings_.music==previousVolume,"iPad volume tap did not restore the selected level");
   render();
  }
  tap(controlCenter(screen.closeHint));
  check(scene==Scene::Adventure&&game.toJson()==state,"An iPad sidebar screen did not return to the unchanged map");
  render();
 }
 flushAutosave();
 const auto previousSaveDirectory=saveDir_;
 saveDir_=directory/"test-saves"/"ipad-adventure";
 constexpr Point quickSave{1028,377},loadList{1060,377};
 tapSidebar(quickSave,"将当前进度写入快速存档");
 Game saved;
 std::string saveError;
 check(saved.load(saveDir_/"manual.json",saveError)&&saved.toJson()==state,"The iPad sidebar quick-save did not write the current map state");
 check(toast_=="快速存档已保存。","The iPad sidebar quick-save did not report success");
 sessionActive_=false;toast_.clear();toastUntil_=0;render();
 check(screenshot(directory/"touch-adventure-tools-disabled.png"),"Disabled tablet toolbar capture failed");
 tapSidebar(quickSave,"将当前进度写入快速存档",false);
 check(scene==Scene::Adventure&&toast_.empty()&&game.toJson()==state,"Unavailable iPad sidebar quick-save handled a tap");
 render();tapSidebar(loadList,"打开本地存档列表");
 check(scene==Scene::Menu&&menuView_==MenuView::Load&&!sessionActive_&&!saveEntries_.empty(),"The inactive iPad sidebar did not allow browsing saves");
 render();tap(controlCenter("取消读档"));
 check(scene==Scene::Adventure&&!sessionActive_&&game.toJson()==state,"Browsing the save list started a session or changed the map");
 sessionActive_=true;render();tapSidebar(loadList,"打开本地存档列表");
 check(scene==Scene::Menu&&menuView_==MenuView::Load,"The iPad sidebar load tap did not open the save list");
 render();tap(controlCenter("读取选中的存档"));
 check(scene==Scene::Adventure&&game.toJson()==state,"The iPad sidebar save/load round trip changed the map state");
 saveDir_=previousSaveDirectory;
 tabletFrontEnd_=tablet;
 game=Game::create();scene=Scene::Town;render();
 Point building{-1,-1};
 for(int y=20;y<370&&building.x<0;y+=3)for(int x=20;x<780;x+=3)
  if(townLayerAt({x,y})>=0&&!contextHintAt({x,y}).empty()){building={x,y};break;}
 check(building.x>=0,"Touch town inspection needs a visible building");
 auto townBefore=game.toJson();
 finger(SDL_FINGERDOWN,1,raw(building));updateTouchHold(time+HoldDelay);render();
 check(rightHelp_&&hintBounds_&&scene==Scene::Town,"Holding a building opened its action instead of its information");
 check(screenshot(directory/"touch-town-building-info.png"),"Touch town inspection screenshot failed");
 finger(SDL_FINGERUP,1,raw(building),HoldDelay+50);render();
 check(scene==Scene::Town&&!rightHelp_&&!hintBounds_&&game.toJson()==townBefore,"Town inspection release activated a building");
 scene=Scene::Maps;mapSizeFilter_=0;selectMap(0);render();
 auto listStart=raw({150,330}),listEnd=raw({152,135});
 finger(SDL_FINGERDOWN,1,listStart);finger(SDL_FINGERMOTION,1,listEnd);finger(SDL_FINGERUP,1,listEnd);
 check(mapListOffset_==3&&selectedMap_==0&&!mouseLeftDown_,"Upward map-list swipe selected a row or failed to scroll");
 render();finger(SDL_FINGERDOWN,1,listEnd);finger(SDL_FINGERUP,1,listStart);
 check(mapListOffset_==0&&selectedMap_==0,"Downward map-list swipe selected a row or failed to scroll");
 visitPopup_=AdventureVisit{ObjectType::Site,"事件","第一行\n第二行\n第三行\n第四行\n第五行\n第六行"};
 scene=Scene::Visit;visitPage_=0;render();
 auto noteStart=raw({390,340}),noteEnd=raw({391,220});
 finger(SDL_FINGERDOWN,1,noteStart);finger(SDL_FINGERUP,1,noteEnd);render();
 check(visitPage_==1&&scene==Scene::Visit&&visitPopup_,"Swiping the visit text dismissed it or failed to page");
 visitPopup_.reset();
 game=Game::create();game.hero.artifactIds.push_back(7);game.equipPickedArtifact(7);
 scene=Scene::Hero;render();auto heroBefore=game.toJson();
 Point sword{399,159};
 finger(SDL_FINGERDOWN,1,raw(sword));updateTouchHold(time+HoldDelay);render();
 check(rightHelp_&&hintBounds_&&hintText_.find("攻击 +2")!=std::string::npos,"Equipped artifact did not expose its actual modifier");
 check(screenshot(directory/"touch-equipped-artifact-info.png"),"Touch equipment inspection screenshot failed");
 finger(SDL_FINGERUP,1,raw(sword),HoldDelay+50);render();
 check(scene==Scene::Hero&&game.toJson()==heroBefore,"Long press removed a hero's equipment");
 game=Game::create();scene=Scene::Army;armyReturn_=Scene::Adventure;sourceSlot_=-1;render();tap({80,195});render();tap({320,195},650);check(scene==Scene::Split&&splitAmount_==14,"Long press did not open touch army splitting");toastUntil_=0;render();check(screenshot(directory/"touch-split.png"),"Touch split screenshot failed");key(SDLK_ESCAPE,KMOD_NONE);
 game=Game::create();game.hero.spellbook=true;game.hero.spells[MagicArrow]=true;game.startBattle(15);scene=Scene::Battle;pendingSpell_=MagicArrow;battleMotion_.clear();render();int mana=game.hero.mana;tap({400,300},650);check(pendingSpell_<0&&game.hero.mana==mana,"Touch hold failed to cancel spell without payment");toastUntil_=0;render();check(screenshot(directory/"touch-cancel-spell.png"),"Touch spell cancel screenshot failed");

 auto prepareAttack = [&](int unit, Point enemy) {
  cancelPointer();
  battleMotion_.clear();
  game = Game::create();
  game.hero.army = {Stack{unit, 20}};
  game.objectById(15)->army = {Stack{Skeleton, 100}};
  game.startBattle(15);
  auto& battle = *game.battle;
  battle.obstacles.clear();
  battle.units[0].x = 5;
  battle.units[0].y = 5;
  battle.units[1].x = enemy.x;
  battle.units[1].y = enemy.y;
  battle.queue = {0, 100};
  game.takeEvents();
  scene = Scene::Battle;
  pendingSpell_ = -1;
  pendingCreature_ = false;
  autoCombat_ = false;
  render();
  return battle.units[1].hp;
 };
 auto enemyPlate = [](Point cell) {
  auto center = battleHexCenter(cell);
  return Point{center.x - 37, center.y + 7};
 };
 int hp = prepareAttack(Pikeman, {7,5});
 auto plate = enemyPlate({7,5});
 check(battleHexAt(plate) != Point{7,5}, "Touch attack fixture must hit a neighboring hex");
 auto battleBefore=game.toJson();
 finger(SDL_FINGERDOWN,1,raw(plate));updateTouchHold(time+HoldDelay);render();
 check(rightHelp_&&hintBounds_&&hintText_.find(Units[Skeleton].name)!=std::string::npos,
       "Holding an enemy stack did not show creature information");
 check(screenshot(directory/"touch-battle-creature-info.png"),"Touch battle inspection screenshot failed");
 finger(SDL_FINGERUP,1,raw(plate),HoldDelay+50);render();
 check(!rightHelp_&&!hintBounds_&&!battleMotion_.active()&&game.toJson()==battleBefore,
       "Battle inspection spent an action or attacked on release");
 tap(plate);
 check(game.battle->units[1].hp < hp && battleMotion_.active(),
       "Tapping the enemy count moved instead of attacking");

 hp = prepareAttack(Archer, {11,5});
 plate = enemyPlate({11,5});
 finger(SDL_FINGERDOWN, 1, raw({plate.x-12, plate.y}));
 finger(SDL_FINGERMOTION, 1, raw({plate.x-18, plate.y}));
 finger(SDL_FINGERUP, 1, raw({plate.x-18, plate.y}));
 check(game.battle->units[1].hp < hp && battleMotion_.active(),
       "Slight finger movement lost a ranged attack");

 hp = prepareAttack(Archer, {11,5});
 plate = enemyPlate({11,5});
 finger(SDL_FINGERDOWN, 1, raw(plate));
 finger(SDL_FINGERUP, 1, raw({plate.x-60, plate.y}));
 check(game.battle->units[1].hp == hp && !battleMotion_.active(),
       "Dragging away triggered a ranged attack");

 hp = prepareAttack(Pikeman, {14,5});
 tap(enemyPlate({14,5}));
 check(game.battle->units[1].hp == hp && !battleMotion_.active() &&
       toast_ == "敌军不在移动攻击范围内", "Unreachable tap should report its attack restriction");

 hp = prepareAttack(Archangel, {14,10});
 tap(battleHexCenter({14,10}));
 check(game.battle->units[1].hp < hp, "Creature spell button covered an enemy on the battlefield");

 prepareAttack(Archangel, {7,5});
 tap({580,579});
 check(pendingCreature_, "Touch creature casting button did not select cast mode");
 render();
 tap({771,579});
 check(!pendingCreature_, "A creature's cast mode carried over after its action ended");
 battleMotion_.clear();
 render();

 tabletFrontEnd_=true;
 inspectedBattleStack_=-1;
 hp=prepareAttack(Archer,{11,5});
 const auto field=battleFieldRect();
 check(tabletBattleLayout()&&field.x>0&&field.y>0&&field.w==800&&field.h==556,
       "Tablet combat field was not inset from its HUD");
 const auto onField=[&](Point point){return Point{field.x+point.x,field.y+point.y};};
 const auto targetPlate=onField(enemyPlate({11,5}));
 const auto mappedTarget=battleFieldPoint(windowPoint(raw(targetPlate)));
 const auto localTarget=enemyPlate({11,5});
 check(std::abs(mappedTarget.x-localTarget.x)<=1&&std::abs(mappedTarget.y-localTarget.y)<=1,
       "The field offset changed touch coordinate mapping");
 const auto tabletBattleBefore=game.toJson();
 const auto inspectHint="查看"+Units[Skeleton].name;
 const auto enemyOrderCard=controlCenter(inspectHint.c_str());
 check(enemyOrderCard.y<field.y,"The turn order card overlaps the battlefield");
 tap(enemyOrderCard);
 check(inspectedBattleStack_==100&&!battleMotion_.active()&&game.toJson()==tabletBattleBefore,
       "Inspecting the enemy from the turn order changed combat state");
 render();
 check(screenshot(directory/"touch-ipad-battle-hud.png"),"Tablet battle HUD screenshot failed");
 tap(targetPlate);
 check(game.battle->units[1].hp<hp&&battleMotion_.active(),
       "Tapping the enemy count inside the inset field did not attack");

 hp=prepareAttack(Archer,{11,5});
 game.hero.spellbook=true;
 game.hero.spells.fill(false);
 game.hero.spells[MagicArrow]=true;
 spellFilter_=spellPage_=0;
 const auto manaBefore=game.hero.mana;
 const auto arrowCost=game.spellCost(MagicArrow);
 render();
 const auto bookButton=controlCenter("打开战斗魔法书");
 check(bookButton.y>=field.y+field.h,"The spellbook button overlaps the battlefield");
 tap(bookButton);
 check(scene==Scene::Spells,"The new position of the spellbook button does not open the book");
 render();tap({200,135});
 check(scene==Scene::Battle&&pendingSpell_==MagicArrow,"Selecting a spell did not return to the tablet battle");
 render();tap(onField(battleHexCenter({11,5})));
 check(game.battle->units[1].hp<hp&&game.hero.mana==manaBefore-arrowCost&&pendingSpell_<0,
       "The tablet battlefield did not cast on the displayed enemy hex");
 battleMotion_.clear();inspectedBattleStack_=-1;
 tabletFrontEnd_=tablet;
 render();

 finger(SDL_FINGERDOWN,1,raw({400,300}));SDL_Event lost{};lost.type=SDL_WINDOWEVENT;lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;handleEvent(lost);finger(SDL_FINGERUP,1,raw({400,300}));check(!mouseLeftDown_&&touchPoints_.empty(),"Focus loss retained touch capture");
 marching_=true;SDL_Event background{};background.type=SDL_APP_WILLENTERBACKGROUND;handleEvent(background);check(background_&&!marching_&&touchPoints_.empty(),"Background did not pause interaction");background.type=SDL_APP_DIDENTERFOREGROUND;handleEvent(background);check(!background_,"Foreground did not resume frames");
 std::ofstream(directory/"touch-layout-audit.json")<<nlohmann::json{{"target","iPad mini 7"},{"windowPoints",{1133,744}},{"nativeDeviceTested",false},{"hostSyntheticTouch",true},{"newGameAndChest",true},{"finalReleaseMapPan",true},{"minimapRelease",true},{"pinchDoesNotClick",true},{"pinchKeepsMidpoint",true},{"pinchExcludesHUD",true},{"mapObjectLongPress",true},{"unseenObjectNotRevealed",true},{"townBuildingLongPress",true},{"battleStackLongPress",true},{"mapListSwipeDoesNotSelect",true},{"longPressSplit",true},{"longPressCancelSpell",true},{"countTapAttacks",true},{"rangedTapWithDriftAttacks",true},{"dragAwayDoesNotAttack",true},{"unreachableTapReportsRestriction",true},{"creatureCastDoesNotCoverEnemies",true},{"castModeResetsAfterAction",true},{"tabletOrderInspection",true},{"tabletBattleCountHit",true},{"tabletBookAndSpellTarget",true},{"focusLossRelease",true},{"backgroundForeground",true}}.dump(2)<<'\n';
 cancelPointer();game=Game::create();scene=Scene::Town;fixedAnimationTime_=0;zoom_=1;sourceSlot_=-1;pendingSpell_=-1;SDL_SetWindowSize(window_,oldW,oldH);
}
}
