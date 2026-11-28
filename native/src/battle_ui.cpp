#include "h3/renderer.hpp"
#include "h3/battle_layout.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace h3 {
namespace {
constexpr SDL_Color GoldColor{243,222,177,255},Bronze{187,147,88,255};
constexpr SDL_Color BrassShadow{114,83,56,255},Well{35,26,22,255};
constexpr SDL_Color Teal{151,212,193,255};
constexpr Point FieldOffset{82,88};

void battleWash(SDL_Renderer* renderer,SDL_Rect rect,SDL_Color top,SDL_Color bottom){
 const float x=rect.x,y=rect.y,right=x+rect.w,bottomEdge=y+rect.h;
 const SDL_Vertex vertices[]={{{x,y},top,{}},{{right,y},top,{}},{{right,bottomEdge},bottom,{}},{{x,bottomEdge},bottom,{}}};
 constexpr int indices[]={0,1,2,0,2,3};
 SDL_RenderGeometry(renderer,nullptr,vertices,4,indices,6);
}

void battleHexWash(SDL_Renderer* renderer,Point top,SDL_Color fill,SDL_Color edge){
 constexpr SDL_Point corners[]={{22,1},{43,11},{43,40},{22,50},{1,40},{1,11}};
 SDL_Point rim[7]{};
 SDL_Vertex vertices[6]{};
 for(int i=0;i<6;++i){
  rim[i]={top.x+corners[i].x,top.y+corners[i].y};
  vertices[i]={{float(rim[i].x),float(rim[i].y)},fill,{}};
 }
 if(fill.a){
  constexpr int triangles[]={0,1,2,0,2,3,0,3,4,0,4,5};
  SDL_RenderGeometry(renderer,nullptr,vertices,6,triangles,12);
 }
 if(edge.a){
  rim[6]=rim[0];
  SDL_SetRenderDrawColor(renderer,edge.r,edge.g,edge.b,edge.a);
  SDL_RenderDrawLines(renderer,rim,7);
 }
}

enum class CommandGlyph { Settings, Surrender, Retreat, Auto, Spellbook, Wait, Defend, Grid };

void battleGlyph(SDL_Renderer* renderer,int x,int y,SDL_Color ink,CommandGlyph glyph){
 SDL_SetRenderDrawColor(renderer,ink.r,ink.g,ink.b,ink.a);
 auto line=[&](int x0,int y0,int x1,int y1){SDL_RenderDrawLine(renderer,x+x0,y+y0,x+x1,y+y1);};
 switch(glyph){
  case CommandGlyph::Settings:
   line(0,2,14,2);line(0,7,14,7);line(0,12,14,12);
   line(4,0,4,4);line(10,5,10,9);line(6,10,6,14);
   break;
  case CommandGlyph::Surrender:
   line(2,1,2,14);line(3,2,12,2);line(12,2,10,5);line(10,5,12,8);line(12,8,3,8);line(0,14,5,14);
   break;
  case CommandGlyph::Retreat:
   line(6,1,12,1);line(12,1,12,13);line(6,13,12,13);line(1,7,9,7);line(1,7,4,4);line(1,7,4,10);
   break;
  case CommandGlyph::Auto:
   line(1,2,1,12);line(1,2,8,7);line(8,7,1,12);line(8,2,14,7);line(14,7,8,12);
   break;
  case CommandGlyph::Spellbook:
   line(1,3,6,3);line(6,3,7,5);line(7,5,9,3);line(9,3,14,3);line(14,3,14,11);
   line(14,11,9,11);line(9,11,7,13);line(7,13,6,11);line(6,11,1,11);line(1,11,1,3);line(7,5,7,12);
   break;
  case CommandGlyph::Wait:
   line(1,1,13,1);line(1,13,13,13);line(3,2,11,12);line(11,2,3,12);line(5,10,9,10);
   break;
  case CommandGlyph::Defend:
   line(2,2,12,2);line(12,2,12,8);line(12,8,7,13);line(7,13,2,8);line(2,8,2,2);line(7,4,7,10);
   break;
  case CommandGlyph::Grid:
   line(7,0,13,4);line(13,4,13,10);line(13,10,7,14);line(7,14,1,10);line(1,10,1,4);line(1,4,7,0);
   break;
 }
}
}
bool Desktop::tabletBattleLayout()const{return tabletFrontEnd_&&scene==Scene::Battle;}
SDL_Rect Desktop::battleFieldRect()const{
 if(!tabletBattleLayout())return {0,0,800,556};
 const auto canvas=canvasLogicalSize();
 return {(canvas.x-TabletBattleWidth)/2+FieldOffset.x,(canvas.y-TabletBattleHeight)/2+FieldOffset.y,800,556};
}
Point Desktop::battleFieldPoint(Point point)const{
 const auto field=battleFieldRect();
 return {point.x-field.x,point.y-field.y};
}
void Desktop::resetBattleTextures(){
 if(battleCanvas_.texture)SDL_DestroyTexture(battleCanvas_.texture);
 if(battleBackdrop_.texture)SDL_DestroyTexture(battleBackdrop_.texture);
 battleCanvas_=battleBackdrop_={};
}
SDL_Rect Desktop::battleCountBounds(const CombatStack& stack,Point center){
 return {center.x+(stack.team?-52:22),center.y+2,30,17};
}
void Desktop::battleCount(const CombatStack&stack,Point center){
 auto bounds=battleCountBounds(stack,center);
 Point p{bounds.x,bounds.y};
 SDL_Rect rect{p.x,p.y,bounds.w,11};
 if(tabletBattleLayout()){
  const SDL_Color top=stack.team==0?SDL_Color{54,79,79,255}:SDL_Color{106,54,45,255};
  battleWash(renderer_,rect,top,Well);
  outline(rect,Bronze);
 }else art("assets/demo/pcx/cmnumwin.png",rect,{},false,false,false,ArtworkTint::BattleCount);
 centerText(std::to_string(stack.count),rect,9,tabletBattleLayout()?GoldColor:SDL_Color{255,255,255,255});
 // Keep health separate from quantity, with a fixed battle-start capacity:
 // casualties must not reset the surviving stack to a full health bar.
 const int64_t maximum=int64_t(stack.initialCount)*Units[stack.unit].hp;
 const int64_t remaining=std::clamp<int64_t>(stack.hp,0,maximum);
 box({p.x,p.y+12,bounds.w,bounds.h-12},{32,22,17,255});
 int width=maximum>0?int(28*remaining/maximum):0;
 if(remaining>0)width=std::max(1,width);
 SDL_Color health=remaining*4<=maximum?SDL_Color{210,55,44,255}:remaining*2<=maximum?SDL_Color{225,171,45,255}:SDL_Color{63,190,79,255};
 if(width)box({p.x+1,p.y+13,width,3},health);
}
void Desktop::battleAction(const std::function<std::string()>& action){
 if(battleMotion_.active()||!game.battle)return;
 Battle before=*game.battle;
 auto message=action();
 if(message.empty()){
  pendingCreature_=false;
  battleTouch_.reset();
  auto events=game.takeEvents();
  battleMotion_.start(before,events,[this](int unit,int group){
   return frameCount(Units[unit].animation,group);
  },fixedAnimationTime_.value_or(SDL_GetTicks64()));
  persist();
  settle();
 }
 say(message);
}
void Desktop::battle(){
 const Battle*view=scene==Scene::Report?battleMotion_.retainedView():battleMotion_.view();if(!view&&game.battle)view=&*game.battle;if(!view){settle();return;}
 if(!tabletBattleLayout()){drawBattleField(*view,false);return;}

 // Keep the existing battlefield coordinate space for sprites, animation and
 // hit masks. The larger canvas only determines where that field is placed.
 const auto field=battleFieldRect();
 const SDL_Rect panelBounds{field.x-FieldOffset.x,field.y-FieldOffset.y,TabletBattleWidth,TabletBattleHeight};
 const auto size=canvasLogicalSize();
 const SDL_Rect backdrop{0,0,size.x,size.y};
 if(battleBackdrop_.texture){
  SDL_RenderCopy(renderer_,battleBackdrop_.texture,nullptr,&backdrop);
  box(backdrop,{16,10,8,132});
 }else battleWash(renderer_,backdrop,{43,33,29,255},{24,19,17,255});
 uiFrame(panelBounds,UiMaterial::Leather);

 const int w=int(std::lround(800*pixelScale_)),h=int(std::lround(600*pixelScale_));
 if(!battleCanvas_.texture||battleCanvas_.w!=w||battleCanvas_.h!=h){
  if(battleCanvas_.texture)SDL_DestroyTexture(battleCanvas_.texture);
  battleCanvas_={SDL_CreateTexture(renderer_,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,w,h),w,h};
 }
 auto* target=SDL_GetRenderTarget(renderer_);
 if(!battleCanvas_.texture||SDL_SetRenderTarget(renderer_,battleCanvas_.texture)!=0)throw std::runtime_error(SDL_GetError());
 SDL_RenderSetViewport(renderer_,nullptr);
 SDL_RenderSetClipRect(renderer_,nullptr);
 SDL_RenderSetScale(renderer_,float(pixelScale_),float(pixelScale_));
 SDL_SetRenderDrawColor(renderer_,10,8,6,255);SDL_RenderClear(renderer_);
 const Point pointer{mouseX_,mouseY_};
 mouseX_-=field.x;mouseY_-=field.y;
 const size_t first=buttons_.size();
 drawBattleField(*view,true);
 mouseX_=pointer.x;mouseY_=pointer.y;
 SDL_SetRenderTarget(renderer_,target);
 SDL_RenderSetViewport(renderer_,nullptr);
 SDL_RenderSetClipRect(renderer_,nullptr);
 SDL_RenderSetScale(renderer_,float(pixelScale_),float(pixelScale_));
 const SDL_Rect area{field.x,field.y,800,600};
 SDL_RenderCopy(renderer_,battleCanvas_.texture,nullptr,&area);
 outline({area.x-1,area.y-1,area.w+2,area.h+2},BrassShadow);
 box({area.x,area.y-1,area.w,1},Bronze);
 const Point offset{field.x,field.y};
 for(size_t i=first;i<buttons_.size();++i){
  auto& control=buttons_[i];
  control.rect.x+=offset.x;control.rect.y+=offset.y;
  if(control.hit)control.hit=[offset,contains=std::move(control.hit)](Point p){
   return contains({p.x-offset.x,p.y-offset.y});
  };
 }

 battleTurnOrder(*view,{field.x,panelBounds.y+5,800,78});
 battleInspector(*view,battleTargetAt(battleFieldPoint(pointer),true),{panelBounds.x+4,panelBounds.y+5,73,620});
 const SDL_Rect rail{field.x+808,field.y,62,556};
 uiSurface(rail,UiMaterial::Leather);
 outline(rail,BrassShadow);
 const SDL_Rect grid{rail.x+6,rail.y+8,50,40};
 uiControlFace(grid,settings_.battleGrid?UiMaterial::Indigo:UiMaterial::Leather,true);
 if(settings_.battleGrid)box({grid.x+3,grid.y+2,grid.w-6,1},Teal);
 battleGlyph(renderer_,grid.x+(grid.w-15)/2,grid.y+5,settings_.battleGrid?Teal:GoldColor,CommandGlyph::Grid);
 centerText(settings_.battleGrid?"网格 开":"网格 关",{grid.x,grid.y+21,grid.w,15},10,GoldColor);
 button(grid,"",[this]{
  settings_.battleGrid=!settings_.battleGrid;applyOptions();
 },true,true,"切换战场六边格显示（F6）");
 if(const auto* active=game.current();active&&active->team==0&&!battleMotion_.active()&&!autoCombat_){
  const bool targeting=pendingSpell_>=0||pendingCreature_;
  const SDL_Color tint=targeting?GoldColor:Teal;
  battleHexWash(renderer_,{rail.x+9,rail.y+49},{tint.r,tint.g,tint.b,22},{tint.r,tint.g,tint.b,96});
  centerText(targeting?"法术":"可达",{rail.x,rail.y+57,rail.w,35},10,tint);
 }
}
void Desktop::drawBattleField(const Battle& b,bool tablet){
 const bool busy=battleMotion_.active();
 redrawnBattleDrawn_=false;
 if(!siegeArtwork(b)&&!redrawnBattle(b)){
  const char*backgrounds[]={"cmbkgrtr","cmbkdrtr","cmbkdes","cmbkdeck","cmbksntr","cmbkswmp","cmbkrgh","cmbksub","cmbklava","cmbksub"};
  std::string name=backgrounds[int(b.terrain)];
  if(!originalImage(name+".bmp",{0,0,800,556})&&!originalImage(name+".pcx",{0,0,800,556}))
   originalImage("cmbkgrtr.pcx",{0,0,800,556});
 }
 // Hero class sprites and flags follow the heroes participating in this battle.
 auto drawHero=[&](const Hero& hero,bool defender){
  if(heroRider(hero,{defender?694:2,20,104,103},defender))return;
  const int heroClass=heroClassId(hero.originalId);
  auto number=std::to_string(heroClass);
  if(number.size()<2||heroClass==10||(heroClass>=12&&heroClass<=15))number="0"+number;
  const SDL_Rect canvas{defender?675:-25,-20,150,175};
  if(!frame("ch"+number+".def",0,0,canvas,defender)&&!defender)frame("ch00.def",0,0,canvas);
 };
 drawHero(game.hero,false);
 if(auto defender=game.heroes.find(b.targetId);defender!=game.heroes.end()){
  drawHero(defender->second.value,true);
  frame("cmflagr.def",0,int(animationTime_/100),{735,15,17,15},false,false,false,defender->second.owner);
 }
 frame("cmflagl.def",0,int(animationTime_/100),{45,15,17,15},false,false,false,0);
 auto*active=busy?nullptr:game.current();const auto*hovered=busy?nullptr:battleTargetAt({mouseX_,mouseY_});auto aim=hovered?std::optional<Point>(Point{hovered->x,hovered->y}):battleHexAt({mouseX_,mouseY_});
 std::vector<Point> area;if(pendingSpell_>=0&&aim)area=game.spellArea(pendingSpell_,*aim);
 for(int y=0;y<BattleH;y++)for(int x=0;x<BattleW;x++){
  Point cell{x,y},top=battleHexTopLeft(cell);SDL_Rect rect{top.x,top.y,45,52};
  bool affected=std::find(area.begin(),area.end(),cell)!=area.end();
  bool reachable=false;if(!autoCombat_&&pendingSpell_<0&&active&&active->team==0&&!game.combatAt(cell)){auto distance=game.battlePath(*active,cell);if(b.tacticsTeam==0){auto cells=game.footprint(*active,cell);reachable=distance&&std::all_of(cells.begin(),cells.end(),[&](auto p){return p.x>=0&&p.x<b.tacticsRange;});}else reachable=distance&&*distance<=game.speed(*active);}
  if(tablet){
   const bool aimed=aim&&*aim==cell;
   const SDL_Color fill=affected?SDL_Color{244,204,132,92}:reachable?SDL_Color{19,42,36,97}:SDL_Color{};
   const SDL_Color edge=affected?SDL_Color{243,222,177,201}:
                        aimed&&reachable?Teal:
                        reachable?SDL_Color{151,212,193,110}:
                        settings_.battleGrid?SDL_Color{20,16,12,110}:SDL_Color{};
   if(fill.a||edge.a)battleHexWash(renderer_,top,fill,edge);
  }else{
   if(reachable||affected)art("assets/demo/battle-ui/cell-shadow.png",rect,{},false);
   if(settings_.battleGrid)art("assets/demo/battle-ui/cell-grid.png",rect,{},false);
  }
  buttons_.push_back({rect,[this,cell]{battleCellAction(cell);},active&&active->team==0&&!autoCombat_,[cell](Point p){return battleHexAt(p)==cell;},pendingSpell_>=0?"选择"+Spells[pendingSpell_].name+"的施法目标；右键取消":"战场格：点击高亮格移动，点击敌军攻击"});
 }
 for(const auto&o:b.obstacles)if((o.revealed&1)&&!o.cells.empty()){if(o.spell<0){auto at=battleHexCenter(o.anchor);if(demo_["def"].contains(o.asset)){const auto&f=demo_["def"][o.asset]["groups"]["0"][0];int w=f["canvas"][0],h=f["canvas"][1];frame(o.asset,0,0,{at.x-22,at.y-h+26,w,h});}continue;}std::string name=o.spell==Quicksand?"c17spe1.def":o.spell==LandMine?"c09spf1.def":o.spell==FireWall?"c07spf61.def":o.cells.size()==3?(o.team?"c15spe7.def":"c15spe10.def"):(o.team?"c15spe4.def":"c15spe1.def");auto draw=[&](Point p){auto at=battleHexCenter(p);int count=frameCount(name);int w=44,h=52;if(demo_["def"].contains(name)){const auto&f=demo_["def"][name]["groups"]["0"][0];w=f["canvas"][0];h=f["canvas"][1];}frame(name,0,count?int(animationTime_/100%count):0,{at.x-w/2,at.y-h+26,w,h});};if(o.spell==ForceField)draw(o.cells.front());else for(auto p:o.cells)draw(p);}
 std::vector<const CombatStack*> corpses,living;
 for(const auto&unit:b.units){auto pose=battleMotion_.pose(unit.id);bool dying=pose&&pose->dying;if(unit.corpse&&!dying)corpses.push_back(&unit);if(unit.hp>0||dying)living.push_back(&unit);}
 std::sort(corpses.begin(),corpses.end(),[](const auto*a,const auto*c){return a->deathOrder<c->deathOrder;});
 SDL_Rect field{0,0,800,556};SDL_RenderSetClipRect(renderer_,&field);
 for(const auto*body:corpses){if(combatImage(*body,5,true))continue;auto center=battleHexCenter({body->x,body->y});portrait(body->unit,{center.x-17,center.y-7,30,33});}
 std::stable_sort(living.begin(),living.end(),[this](const auto*a,const auto*c){auto pa=battleMotion_.pose(a->id),pc=battleMotion_.pose(c->id);auto ca=battleHexCenter({a->x,a->y}),cc=battleHexCenter({c->x,c->y});double ay=pa?pa->y:ca.y,cy=pc?pc->y:cc.y,ax=pa?pa->x:ca.x,cx=pc?pc->x:cc.x;return ay!=cy?ay<cy:ax<cx;});
 for(const auto*stack:living){
  const auto&unit=*stack;auto center=battleHexCenter({unit.x,unit.y});if(auto pose=battleMotion_.pose(unit.id))center={int(std::lround(pose->x)),int(std::lround(pose->y))};const auto&definition=Units[unit.unit];bool clone=unit.origin==StackOrigin::Clone;
  if(!combatImage(unit,2,false,active&&active->id==unit.id,hovered&&hovered->id==unit.id&&unit.team==1&&active&&active->team==0)){
   if(definition.portraitOnly)portrait(unit.unit,{center.x-25,center.y-48,50,55},clone);
   else{auto&sheet=image("original/"+definition.asset);SDL_Rect source{0,0,std::min(sheet.w,definition.size==2?150:80),std::min(sheet.h,130)};art("original/"+definition.asset,{center.x-37,center.y-74,74,85},source,true,unit.team==1,false,clone?ArtworkTint::Clone:ArtworkTint::None);}
  }
  if(clone)text("镜像",center.x-15,center.y-85,9,{135,195,255,255});
  battleCount(unit,center);
  if(unit.hp>0)if(auto visual=combatVisual(unit)){
   SDL_Rect bounds{};if(SDL_IntersectRect(&visual->canvas,&field,&bounds)){
    int id=unit.id;
    buttons_.push_back({bounds,[this,id]{if(!game.battle)return;for(const auto&u:game.battle->units)if(u.id==id&&u.hp>0){battleCellAction({u.x,u.y});return;}},active&&active->team==0&&!autoCombat_,[this,id](Point p){auto*target=battleTargetAt(p);return target&&target->id==id;},Units[unit.unit].name+" × "+std::to_string(unit.count)+(unit.team==0?"：我方部队":"：点击攻击敌军，或作为法术目标")});
   }
  }
 }
 for(const auto&p:battleMotion_.projectiles()){const auto&d=*p.definition;frame(d.animation,0,p.frame,{int(std::lround(p.x))-d.width/2,int(std::lround(p.y))-d.height/2,d.width,d.height},p.flip);}
 for(const auto&effect:battleMotion_.effects()){
  auto point=battleHexCenter(effect.pos);const auto&def=*effect.definition;auto target=std::find_if(b.units.begin(),b.units.end(),[&](const auto&unit){return unit.id==effect.stackId;});
  if(target!=b.units.end()&&Units[target->unit].size==2)point.x+=target->team?22:-22;
  frame(def.animation,0,effect.frame,{point.x-def.width/2,point.y-def.height,def.width,def.height});
 }
 SDL_RenderSetClipRect(renderer_,nullptr);
 if(tablet){
  uiSurface({0,556,800,44},UiMaterial::Leather);
  box({0,556,800,1},Bronze);
  box({0,558,800,1},Well);
 }
 else originalImage("cbar.pcx",{0,556,800,44});
 std::string message=battleMotion_.damageMessage().empty()?(b.log.empty()?"":b.log.back()):battleMotion_.damageMessage();
 if(pendingSpell_>=0)message=(pendingSpell_==Sacrifice?(sacrificeTarget_<0?"选择复生目标：":"选择牺牲部队："):"选择目标：")+Spells[pendingSpell_].name;
 else if(toastUntil_>SDL_GetTicks64()&&!toast_.empty())message=toast_;
 if(busy){if(battleMotion_.damageMessage().empty())message="正在播放战斗动作。";if(const auto*cue=battleMotion_.feedback())message=cue->type==GameEventType::SpellCast?shownHeroName(game.hero)+"施放"+Spells[cue->detail].name+"。":cue->type==GameEventType::CombatLuck?"幸运攻击！":cue->detail<0?"士气低落，失去行动。":"士气高涨，可以再次行动！";}else if(autoCombat_)message="自动战斗；再次点击交叉双剑或按 Esc 取消。";
 else if(b.tacticsTeam>=0)message="战术布阵：选择己方部队后在高亮区域调整位置，点击完成布阵开始战斗。";else if(active&&active->unit==CatapultUnit)message="弹道术：点击尚未摧毁的城墙、城门或箭塔。";else if(b.moralePhase)message="士气额外行动等待阶段。";
 if(!busy&&pendingSpell_<0&&hovered&&b.tacticsTeam<0&&(!active||active->unit!=CatapultUnit)){
  const auto&unit=*hovered;message=Units[unit.unit].name+" × "+std::to_string(unit.count)+"  攻击 "+std::to_string(game.attackSkill(unit,game.canShoot(unit)))+"  防御 "+std::to_string(game.defense(unit))+"  速度 "+std::to_string(game.speed(unit))+"  总生命 "+std::to_string(unit.hp)+"/"+std::to_string(int64_t(unit.initialCount)*game.stackHealth(unit));
 }
 bool own=active&&active->team==0&&!autoCombat_;
 bool showCreatureCast=own&&b.tacticsTeam<0&&!b.noMagic&&game.creatureCastingSpell(*active)>=0;
 if(tablet){
  const SDL_Rect status{209,561,showCreatureCast?304:431,36};
  battleWash(renderer_,status,Well,{48,34,27,255});
  outline(status,BrassShadow);
  box({status.x+2,status.y+5,2,status.h-10},pendingSpell_>=0?Teal:Bronze);
  SDL_RenderSetClipRect(renderer_,&status);
  text(message,status.x+10,status.y+7,11,GoldColor,status.w-20);
  SDL_RenderSetClipRect(renderer_,nullptr);
 }else text(message,216,569,10,GoldColor,showCreatureCast?295:394);
 auto tabletCommand=[&](SDL_Rect r,CommandGlyph glyph,const char* label,std::function<void()> action,
                        bool enabled,const std::string& hint,bool selected=false){
  const bool pressed=enabled&&mouseLeftDown_&&pressedScene_==scene&&pressedButton_==int(buttons_.size());
  const SDL_Color ink=enabled?GoldColor:SDL_Color{169,145,119,255};
  uiControlFace(r,selected?UiMaterial::Garnet:UiMaterial::Leather,enabled);
  if(enabled&&selected)box({r.x+3,r.y+2,r.w-6,1},Teal);
  if(r.w<70){
   battleGlyph(renderer_,r.x+(r.w-15)/2,r.y+4+(pressed?1:0),ink,glyph);
   centerText(label,{r.x,r.y+19+(pressed?1:0),r.w,16},10,ink);
  }else{
   battleGlyph(renderer_,r.x+11,r.y+(r.h-15)/2+(pressed?1:0),ink,glyph);
   centerText(label,{r.x+26,r.y+(pressed?1:0),r.w-36,r.h},12,ink);
  }
  button(r,"",std::move(action),enabled,true,hint);
 };
 if(b.tacticsTeam>=0){
  if(tablet){
   tabletCommand({3,561,198,36},CommandGlyph::Retreat,"下一支部队",[this]{
    battleAction([this]{return game.act("next-tactics");});
   },own,"选择下一支可以布阵的己方部队");
   tabletCommand({599,561,198,36},CommandGlyph::Auto,"开始战斗",[this]{
    battleAction([this]{return game.act("end-tactics");});
   },own,"完成战术布阵，开始第一轮战斗（Enter）",true);
   return;
  }
  originalButton({599,561,198,36},"icm012.def",0,[this]{battleAction([this]{return game.act("end-tactics");});},own,2,"完成战术布阵，开始第一轮战斗（Enter）");
  originalButton({3,561,198,36},"icm011.def",0,[this]{battleAction([this]{return game.act("next-tactics");});},own,2,"选择下一支可以布阵的己方部队");
  box({9,566,186,26},{70,48,24,255});centerText("下一支部队",{9,566,186,26},16,GoldColor);box({605,566,186,26},{70,48,24,255});centerText("开始战斗",{605,566,186,26},16,GoldColor);
  return;
 }
 auto command=[&](int x,const char* image,CommandGlyph glyph,const char* label,
                  std::function<void()> action,bool enabled=true,int disabled=-1,bool selected=false){
  const SDL_Rect r{x,561,48,36};
  if(tablet)tabletCommand(r,glyph,label,std::move(action),enabled,originalButtonHint(image,0),selected);
  else originalButton(r,image,0,std::move(action),enabled,disabled);
 };
 command(3,"icm003.def",CommandGlyph::Settings,"设置",[this]{openOptions();});
 command(54,"icm001.def",CommandGlyph::Surrender,"投降",[this]{battleExitSurrender_=true;scene=Scene::BattleExit;},own&&game.canLeaveBattle(true),2);
 command(105,"icm002.def",CommandGlyph::Retreat,"撤退",[this]{battleExitSurrender_=false;scene=Scene::BattleExit;},own&&game.canLeaveBattle(false),2);
 command(156,"icm004.def",CommandGlyph::Auto,autoCombat_?"停止":"自动",[this]{autoCombat_=!autoCombat_;pendingSpell_=sacrificeTarget_=-1;nextAI_=0;},true,-1,autoCombat_);
 if(!tablet&&autoCombat_)frame("icm004.def",0,1,{156,561,48,36});
 if(showCreatureCast){
  const SDL_Rect bounds{520,561,119,36};
  const char* label=pendingCreature_?"取消生物施法":"生物施法";
  const std::string hint="生物能力使用自身次数，消耗本支部队行动；不消耗英雄魔法值。";
  auto toggle=[this]{pendingCreature_=!pendingCreature_;pendingSpell_=-1;};
  if(tablet)tabletCommand(bounds,CommandGlyph::Spellbook,label,toggle,true,hint,pendingCreature_);
  else button(bounds,label,toggle,true,false,hint);
 }
 command(645,"icm005.def",CommandGlyph::Spellbook,"魔法",[this]{openSpellbook();},own&&b.tacticsTeam<0&&!b.noMagic&&game.hero.spellbook,2,pendingSpell_>=0);
 command(696,"icm006.def",CommandGlyph::Wait,"等待",[this]{battleAction([this]{return game.act("wait");});},own&&b.tacticsTeam<0&&!active->waited&&!b.waitPhase&&!b.moralePhase,2);
 command(747,"icm007.def",CommandGlyph::Defend,"防御",[this]{battleAction([this]{return game.act(game.battle->tacticsTeam>=0?"end-tactics":"defend");});},own,2);
}
void Desktop::battleRenderTests(const std::filesystem::path&directory){
 auto check=[](bool ok,const char*message){if(!ok)throw std::runtime_error(message);};
 auto shot=[&](const char*name){toastUntil_=0;fixedAnimationTime_=0;render();check(screenshot(directory/(std::string(name)+".png")),"Battle layout screenshot failed");};
 game=Game::create();scene=Scene::Hero;auto before=game.toJson();render();click({570,543},false);before["hero"]["tightFormation"]=true;
 check(game.hero.tightFormation&&game.toJson()==before,"Hero formation button changed unrelated state");shot("hero-formation-tight");
 std::string error;Game loaded;check(loaded.load(saveDir_/"autosave.json",error)&&loaded.hero.tightFormation,"Hero formation did not persist");
 game.startBattle(15);scene=Scene::Battle;autoCombat_=false;pendingSpell_=sacrificeTarget_=-1;shot("battle-formation-tight");
 game=Game::create();game.startBattle(15);scene=Scene::Battle;shot("battle-formation-loose");
 auto state=game.toJson();click({80,86},false);check(game.toJson()==state,"Transparent hex corner accepted an action");
 key(SDLK_F6,KMOD_NONE);check(!settings_.battleGrid&&game.toJson()==state,"Grid toggle changed combat state");shot("battle-grid-off");key(SDLK_F6,KMOD_NONE);
 render();click({27,578},false);check(scene==Scene::Options&&optionsReturn_==Scene::Battle,"Original combat computer button did not open settings");key(SDLK_ESCAPE,KMOD_NONE);
 render();click({180,578},false);check(autoCombat_&&game.toJson()==state,"Original automatic combat button changed a stack before ticking");shot("battle-auto-enabled");
 Point previous{game.battle->units[2].x,game.battle->units[2].y};nextAI_=0;tick();
 check(game.battle&&Point{game.battle->units[2].x,game.battle->units[2].y}!=previous,"Automatic combat did not advance the player through the desktop timer");state=game.toJson();
 key(SDLK_ESCAPE,KMOD_NONE);check(!autoCombat_&&scene==Scene::Battle&&game.toJson()==state,"Escape did not stop automatic combat safely");
 battleMotion_.clear();game=Game::create();game.startBattle(15);scene=Scene::Battle;render();Point destination{4,7};int moving=game.current()->id;click(battleHexCenter(destination),false);
 auto unit=std::find_if(game.battle->units.begin(),game.battle->units.end(),[moving](const auto&stack){return stack.id==moving;});
 check(unit!=game.battle->units.end()&&unit->x==destination.x&&unit->y==destination.y,"Original hex center selected the wrong destination");
 battleMotion_.clear();game=Game::create();scene=Scene::Town;autoCombat_=false;
 battleMotionRenderTests(directory);
 battleActionRenderTests(directory);
 battleHealthRenderTests(directory);
 battleTargetRenderTests(directory);
}
void Desktop::battleMotionRenderTests(const std::filesystem::path&directory){
 auto check=[](bool ok,const char*message){if(!ok)throw std::runtime_error(message);};
 auto shot=[&](const char*name){toastUntil_=0;render();check(screenshot(directory/(std::string(name)+".png")),"Movement screenshot failed");};
 auto reset=[&]{battleMotion_.clear();game=Game::create();autoCombat_=false;pendingSpell_=sacrificeTarget_=-1;fixedAnimationTime_=0;nextAI_=0;};
 auto advance=[&](uint64_t time){fixedAnimationTime_=time;tick();};
 reset();game.startBattle(15);scene=Scene::Battle;render();int id=game.current()->id;Point end{4,7};click(battleHexCenter(end),false);auto committed=game.toJson();
 check(battleMotion_.active()&&battleMotion_.pose(id)->group==20,"Flying stack did not start its original takeoff group");shot("battle-flight-start");
 key(SDLK_d,KMOD_NONE);render();click(battleHexCenter({5,6}),false);check(game.toJson()==committed,"A second input changed combat during movement");
 advance(900);check(battleMotion_.active()&&battleMotion_.pose(id)->group==0,"Flying stack did not enter its original movement group");shot("battle-flight-midpoint");
 auto pose=*battleMotion_.pose(id);openOptions();advance(9000);check(battleMotion_.pose(id)->x==pose.x&&game.toJson()==committed,"Options did not pause movement");key(SDLK_ESCAPE,KMOD_NONE);advance(9050);check(battleMotion_.active(),"Closing options skipped the rest of the flight");
 advance(100000);check(!battleMotion_.active()&&game.toJson()==committed&&scene==Scene::Battle,"Movement advanced the next actor or changed the committed result");shot("battle-flight-landed");
 // A ground route must avoid an allied occupied cell instead of drawing a
 // straight line through it. The count plate shares the interpolated anchor.
 reset();game.hero.army={Stack{Pikeman,20},Stack{Pikeman,5}};game.startBattle(15);game.battle->units[0].x=3;game.battle->units[0].y=5;game.battle->units[1].x=4;game.battle->units[1].y=5;scene=Scene::Battle;render();
 click(battleHexCenter({6,5}),false);check(battleMotion_.active(),"Walking input did not queue movement");committed=game.toJson();advance(500);shot("battle-walk-around-ally");advance(100000);check(!battleMotion_.active()&&game.toJson()==committed,"Walking playback changed the turn queue");
 // The rules can finish immediately, but the report waits for movement.
 reset();game.hero.army={Stack{Champion,40}};game.objectById(15)->army={Stack{Skeleton,1}};game.startBattle(15);game.battle->units[0].x=2;game.battle->units[0].y=5;game.battle->units[1].x=7;game.battle->units[1].y=5;scene=Scene::Battle;render();click(battleHexCenter({7,5}),false);
 check(!game.battle&&game.report&&game.report->won&&battleMotion_.active()&&scene==Scene::Battle&&audioTheme()=="combat.1","Victory interrupted the queued approach movement");committed=game.toJson();shot("battle-move-before-victory");advance(100000);
 check(!battleMotion_.active()&&scene==Scene::Report&&game.toJson()==committed,"Movement completion did not show the committed report");shot("battle-after-move-victory");
 reset();game=Game::create();scene=Scene::Town;
}
void Desktop::battleActionRenderTests(const std::filesystem::path&directory){
 auto check=[](bool ok,const char*message){if(!ok)throw std::runtime_error(message);};
 auto shot=[&](const char*name){toastUntil_=0;render();check(screenshot(directory/(std::string(name)+".png")),"Combat action screenshot failed");};
 auto reset=[&](int unit,int amount,int enemy,int enemies){battleMotion_.clear();game=Game::create();game.hero.army={Stack{unit,amount}};game.objectById(15)->army={Stack{enemy,enemies}};game.startBattle(15);game.battle->units[0].x=5;game.battle->units[0].y=5;game.battle->units[1].x=6;game.battle->units[1].y=5;game.battle->queue={0,100};game.takeEvents();scene=Scene::Battle;fixedAnimationTime_=0;nextAI_=0;autoCombat_=false;pendingSpell_=sacrificeTarget_=-1;};
 auto advance=[&](uint64_t time){fixedAnimationTime_=time;tick();};
 reset(Pikeman,20,Skeleton,50);auto hp=game.battle->units[1].hp;render();click(battleHexCenter({6,5}),false);auto committed=game.toJson();check(battleMotion_.active()&&battleMotion_.pose(0)->group==12&&battleMotion_.view()->units[1].hp==hp,"Melee impact was shown before its frame");shot("battle-melee-attack");
 key(SDLK_d,KMOD_NONE);render();click(battleHexCenter({7,5}),false);check(game.toJson()==committed,"A second input interrupted melee playback");advance(500);check(battleMotion_.view()->units[1].hp<hp&&battleMotion_.pose(100)->group==3,"Melee impact did not update the visible victim");shot("battle-melee-hit");
 auto pose=*battleMotion_.pose(100);openOptions();advance(10000);check(battleMotion_.pose(100)->frame==pose.frame,"Combat options did not pause a hit animation");key(SDLK_ESCAPE,KMOD_NONE);advance(10600);check(battleMotion_.pose(100)->group==12,"Retaliation was not queued after the first impact");shot("battle-melee-retaliation");advance(100000);check(!battleMotion_.active()&&game.toJson()==committed,"Combat playback changed the committed result");
 reset(Pikeman,20,Skeleton,50);game.battle->units[1].defending=true;render();click(battleHexCenter({6,5}),false);advance(700);check(battleMotion_.pose(100)->group==4,"Defending victim did not use its original defending group");shot("battle-defending-hit");
 reset(Pikeman,100,Skeleton,1);CombatStack reserve=game.battle->units[1];reserve.id=101;reserve.slot=1;reserve.x=13;reserve.y=9;reserve.count=reserve.initialCount=reserve.permanentCount=1000;reserve.hp=6000;game.objectById(15)->army[1]={Skeleton,1000};game.battle->units.push_back(reserve);game.battle->queue.push_back(101);render();click(battleHexCenter({6,5}),false);advance(700);check(battleMotion_.pose(100)->dying&&battleMotion_.view()->units[1].count==0,"Dying stack was replaced before its original death frames");shot("battle-melee-death");advance(100000);check(!battleMotion_.active()&&game.battle->units[1].corpse,"Melee corpse did not remain after playback");shot("battle-melee-corpse");
 reset(Archer,50,Pikeman,1);game.battle->units[1].x=10;render();click(battleHexCenter({10,5}),false);check(!game.battle&&game.report&&scene==Scene::Battle&&battleMotion_.pose(0)->group==15,"Ranged victory skipped the shoot animation");committed=game.toJson();shot("battle-ranged-attack");advance(900);check(scene==Scene::Battle&&battleMotion_.pose(100)->dying&&audioTheme()=="combat.1","Victory interrupted the dying target or combat music");shot("battle-ranged-death");advance(100000);check(scene==Scene::Report&&game.toJson()==committed,"Death completion did not show the committed report");shot("battle-after-action-victory");
 reset(Archer,50,75,1);game.battle->units[1].x=10;render();click(battleHexCenter({10,5}),false);advance(900);check(battleMotion_.pose(100)->group==6&&battleMotion_.pose(100)->dying,"Original Evil Eye alternate ranged death was not used");shot("battle-ranged-alternate-death");
 reset(Pikeman,20,Skeleton,50);game.battle->units[0].x=7;render();click(battleHexCenter({6,5}),false);check(battleMotion_.pose(0)->group==7&&!battleMotion_.pose(0)->flip,"Backward attack did not begin the turn");shot("battle-turn-first-half");advance(200);check(battleMotion_.pose(0)->group==8&&battleMotion_.pose(0)->flip,"Backward attack did not flip between turn halves");shot("battle-turn-second-half");
 reset(Pikeman,100,53,1);render();click(battleHexCenter({6,5}),false);advance(600);check(battleMotion_.pose(0)->group==3&&battleMotion_.pose(100)->dying,"Fire shield did not show reflected damage with the primary impact");shot("battle-fire-shield-impact");
 reset(Pikeman,20,Archer,1000);game.hero.spellbook=true;game.hero.spells[Clone]=true;game.hero.skills[WaterMagic]=3;auto original=game.battle->units[0];check(game.cast(Clone,{original.x,original.y}).empty(),"Mirror fixture could not cast Clone");int mirror=game.battle->units.back().id;game.battle->units[1].x=12;game.battle->queue={100,0,mirror};game.takeEvents();battleAction([&]{return game.act("attack",{original.x,original.y});});for(uint64_t time=10;time<=5000&&battleMotion_.view()&&battleMotion_.view()->units[0].hp>0;time+=10)advance(time);auto*presented=battleMotion_.view();check(presented&&presented->units[0].hp==0&&presented->units.back().hp==0&&!presented->units.back().corpse,"The dead original left a living mirror in the presentation");shot("battle-mirror-disappeared");
 battleMotion_.clear();game=Game::create();scene=Scene::Town;fixedAnimationTime_=0;autoCombat_=false;
}
void Desktop::moraleRenderTests(const std::filesystem::path&directory){
 auto check=[](bool ok,const char*message){if(!ok)throw std::runtime_error(message);};int width=0,height=0;SDL_GetWindowSize(window_,&width,&height);SDL_SetWindowSize(window_,2560,1920);settings_.hdArtwork=true;fixedAnimationTime_=0;mouseX_=mouseY_=-1000;autoCombat_=false;pendingSpell_=-1;toastUntil_=0;battleMotion_.clear();
 game=Game::create();game.hero.skills={};game.hero.army={Stack{0,1},Stack{14,1},Stack{28,1},Stack{42,1},Stack{70,1},Stack{84,1},Stack{98,1}};scene=Scene::Hero;check(game.armyMorale()==-3,"Mixed army morale fixture failed");render();check(screenshot(directory/"hero-morale-low.png"),"Low morale hero capture failed");
 game=Game::create();game.hero.skills[LuckSkill]=3;check(game.armyLuck()==3,"Expert Luck hero fixture failed");render();check(screenshot(directory/"hero-luck-high.png"),"Expert Luck hero capture failed");
 auto reset=[&](int unit=Pikeman,int stacks=1){battleMotion_.clear();game=Game::create();game.hero.skills={};game.hero.army={};for(int i=0;i<stacks;i++)game.hero.army[i]={unit,20};game.hero.spellbook=true;game.hero.spells[Haste]=true;game.objectById(15)->army={Stack{Skeleton,1000}};game.startBattle(15);game.takeEvents();scene=Scene::Battle;fixedAnimationTime_=0;toastUntil_=0;};
 auto capture=[&](GameEventType kind,int detail,const char*name){
  auto state=game.toJson();bool found=false;uint64_t begin=0;for(uint64_t time=0;time<=20000;time+=10){battleMotion_.tick(time);const auto*cue=battleMotion_.feedback();if(cue&&cue->type==kind&&cue->detail==detail){begin=time;found=true;break;}}
  check(found&&battleMotion_.effects().size()==1,"Original morale or luck effect was not presented");const auto*def=battleMotion_.effects().front().definition;check(frameCount(def->animation)==def->frames,"Original effect lost frames");std::string stem=std::filesystem::path(name).stem().string();
  fixedAnimationTime_=begin;render();check(screenshot(directory/(stem+"-start.png")),"Original effect first frame capture failed");
  auto middle=begin+uint64_t(def->frames/2)*def->frameMs;battleMotion_.tick(middle);fixedAnimationTime_=middle;check(battleMotion_.effects().front().frame==def->frames/2,"Original effect middle frame failed");render();check(screenshot(directory/name),"Morale or luck cue capture failed");battleAction([&]{return game.act("defend");});check(game.toJson()==state,"Input or presentation changed committed state during morale feedback");
  auto end=begin+uint64_t(def->frames-1)*def->frameMs;battleMotion_.tick(end);fixedAnimationTime_=end;check(battleMotion_.effects().front().frame==def->frames-1,"Original effect final frame failed");render();check(screenshot(directory/(stem+"-end.png")),"Original effect final frame capture failed");
 };
 reset();auto p=*game.current();game.randomState=634785765u;battleAction([&]{return game.act("move",{p.x+1,p.y});});check(game.current()->moraleUsed,"Good morale fixture did not gain a bonus action");capture(GameEventType::CombatMorale,1,"battle-morale-high.png");
 reset();p=*game.current();auto&low=game.battle->units[0];low.effects[Sorrow]=10;low.effectMastery[Sorrow]=3;low.preparedRound=0;game.randomState=634785765u;battleAction([&]{return game.cast(Haste,{p.x,p.y});});capture(GameEventType::CombatMorale,-1,"battle-morale-low.png");
 reset(Archer);game.hero.skills[LuckSkill]=3;auto enemy=game.battle->units.back();game.battle->units[0].effects[Bless]=4;game.randomState=634785765u;battleAction([&]{return game.act("attack",{enemy.x,enemy.y});});capture(GameEventType::CombatLuck,1,"battle-lucky-attack.png");
 reset(Pikeman,3);game.act("wait");for(int id:{1,2}){check(game.current()->id==id,"Morale FIFO fixture order failed");p=*game.current();game.randomState=634785765u;game.act("move",{p.x+1,p.y});game.act("wait");}game.act("defend");game.takeEvents();check(game.battle->moralePhase&&!game.battle->waitPhase&&game.battle->queue==std::vector<int>({1,2})&&game.validate(),"Morale wait phase fixture failed");render();check(screenshot(directory/"battle-morale-wait.png"),"Morale wait phase capture failed");
 for(int spell:{int(Mirth),int(Sorrow),int(Fortune),int(Misfortune)}){
  battleMotion_.clear();game=Game::create();game.hero.skills={};for(int skill:{AirMagic,FireMagic,WaterMagic,EarthMagic})game.hero.skills[skill]=3;game.hero.spellbook=true;game.hero.spells[spell]=true;game.hero.army={Stack{Archangel,5},Stack{Pikeman,20},Stack{30,10},Stack{32,10}};game.objectById(15)->army={Stack{Pikeman,1000},Stack{30,1000},Stack{32,1000}};game.startBattle(15);game.takeEvents();scene=Scene::Battle;fixedAnimationTime_=0;toastUntil_=0;
  battleAction([&]{return game.cast(spell);});auto state=game.toJson();int expected=spell==Mirth?3:spell==Sorrow?2:spell==Fortune?4:3;check(int(battleMotion_.effects().size())==expected,"Mass spell effect target count failed");battleMotion_.tick(700);fixedAnimationTime_=700;for(const auto&e:battleMotion_.effects())check(e.frame==7,"Mass spell effect clocks diverged");render();
  const char*name=spell==Mirth?"mirth":spell==Sorrow?"sorrow":spell==Fortune?"fortune":"misfortune";check(screenshot(directory/(std::string("battle-spell-")+name+".png")),"Mass morale spell capture failed");battleAction([&]{return game.act("defend");});check(game.toJson()==state,"Mass spell presentation accepted a combat action");
 }
 battleMotion_.clear();SDL_SetWindowSize(window_,width,height);game=Game::create();scene=Scene::Town;fixedAnimationTime_=0;toastUntil_=0;
}
}
