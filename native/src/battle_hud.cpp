#include "h3/renderer.hpp"

#include <algorithm>
#include <tuple>

namespace h3 {
namespace {
constexpr SDL_Color Panel{67,46,35,255};
constexpr SDL_Color Inset{36,27,23,255};
constexpr SDL_Color Row{46,33,27,255};
constexpr SDL_Color Edge{114,83,56,255};
constexpr SDL_Color Brass{187,147,88,255};
constexpr SDL_Color GoldColor{243,222,177,255};
constexpr SDL_Color Muted{204,181,150,255};
constexpr SDL_Color Acting{151,212,193,255};
constexpr SDL_Color Friendly{53,73,75,255};
constexpr SDL_Color Hostile{101,53,44,255};

enum class TurnKind { Main, Morale, Wait, Deployment };

struct TurnEntry {
 const CombatStack* stack;
 TurnKind kind;
};

const CombatStack* livingStack(const Battle& battle,int id){
 const auto at=std::find_if(battle.units.begin(),battle.units.end(),[id](const auto& stack){return stack.id==id;});
 return at!=battle.units.end()&&at->hp>0&&at->count>0?&*at:nullptr;
}

int actingStack(const Battle& battle){
 if(battle.tacticsTeam>=0)return battle.tacticsStack;
 return battle.queue.empty()?-1:battle.queue.front();
}

std::vector<TurnEntry> turnOrder(const Game& game,const Battle& battle){
 std::vector<TurnEntry> order;
 order.reserve(battle.units.size());
 if(battle.tacticsTeam>=0){
  for(const auto& stack:battle.units)
   if(stack.team==battle.tacticsTeam&&stack.origin==StackOrigin::Army&&stack.hp>0&&stack.count>0)
    order.push_back({&stack,TurnKind::Deployment});
  const auto selection=std::find_if(order.begin(),order.end(),[&](auto entry){return entry.stack->id==battle.tacticsStack;});
  std::rotate(order.begin(),selection,order.end());
  return order;
 }

 auto append=[&](const std::vector<int>& ids,TurnKind kind){
  for(int id:ids){
   auto* stack=livingStack(battle,id);
   if(!stack||stack->effects[Blind]>0||stack->petrified||stack->paralyzed)continue;
   if(std::none_of(order.begin(),order.end(),[id](auto entry){return entry.stack->id==id;}))order.push_back({stack,kind});
  }
 };
 const auto phase=battle.waitPhase?TurnKind::Wait:battle.moralePhase?TurnKind::Morale:TurnKind::Main;
 append(battle.queue,phase);
 append(battle.moraleWaiting,TurnKind::Morale);

 const auto queued=order.size();
 append(battle.waiting,TurnKind::Wait);
 // The engine sorts deferred stacks from slow to fast when the wait phase
 // starts. Preview that order with their current effective speed.
 std::stable_sort(order.begin()+queued,order.end(),[&](const auto& a,const auto& b){
  return std::make_tuple(game.speed(*a.stack),a.stack->team,a.stack->slot)<
         std::make_tuple(game.speed(*b.stack),b.stack->team,b.stack->slot);
 });
 return order;
}

const char* turnLabel(TurnKind kind){
 switch(kind){
  case TurnKind::Morale:return "士气";
  case TurnKind::Wait:return "等待";
  case TurnKind::Deployment:return "布阵";
  case TurnKind::Main:return "行动";
 }
 return "";
}
}

void Desktop::battleTurnOrder(const Battle& battle,SDL_Rect area){
 uiSurface(area,UiMaterial::Leather);
 outline(area,Edge);
 const SDL_Rect track{area.x+4,area.y+4,area.w-8,area.h-8};
 box(track,Inset);
 outline(track,{82,58,42,255});
 box({track.x,track.y+track.h-2,track.w,1},Edge);
 const bool busy=battleMotion_.active();
 const int activeId=actingStack(battle);
 if(inspectedBattleStack_>=0&&!livingStack(battle,inspectedBattleStack_))inspectedBattleStack_=-1;
 const auto order=turnOrder(game,battle);

 constexpr int headerWidth=94,padding=7,cardGap=5,cardSlot=61;
 const SDL_Rect header{area.x+padding,area.y+padding,headerWidth-padding-3,area.h-2*padding};
 box(header,Row);
 outline(header,Edge);
 box({header.x+10,header.y+31,header.w-20,1},Edge);
 centerText(battle.tacticsTeam>=0?"战术准备":"第 "+std::to_string(battle.round)+" 轮",
            {header.x,header.y+3,header.w,27},16,GoldColor);
 centerText(busy?"动作播放中":battle.tacticsTeam>=0?"调整阵形":battle.moralePhase?"士气行动":battle.waitPhase?"等待阶段":"行动顺序",
            {header.x,header.y+33,header.w,22},10,Muted);

 const int first=area.x+headerWidth;
 const int width=area.w-headerWidth-padding;
 const int slots=std::clamp(width/cardSlot,0,10);
 const int visible=std::min(int(order.size()),slots);
 for(int i=0;i<visible;++i){
  const auto& entry=order[i];
  const auto& stack=*entry.stack;
  const bool current=stack.id==activeId;
  const bool inspected=stack.id==inspectedBattleStack_;
  const SDL_Rect card{first+i*cardSlot,area.y+padding,cardSlot-cardGap,area.h-2*padding};
  const SDL_Color tint=stack.team==0?Friendly:Hostile;
  box(card,Row);
  const int portraitHeight=card.h-11;
  const int portraitWidth=portraitHeight*58/64;
  portrait(stack.unit,{card.x+(card.w-portraitWidth)/2,card.y+1,portraitWidth,portraitHeight},stack.origin==StackOrigin::Clone);
  const SDL_Rect quantity{card.x+1,card.y+card.h-16,card.w-2,15};
  box(quantity,tint);
  box({quantity.x,quantity.y,quantity.w,1},current?Acting:Edge);
  outline(card,current?Acting:inspected?GoldColor:Brass);
  if(current||inspected)box({card.x+1,card.y+1,card.w-2,2},current?Acting:GoldColor);
  if(current||entry.kind==TurnKind::Wait||entry.kind==TurnKind::Morale){
   const SDL_Rect state{card.x+2,card.y+4,22,13};
   box(state,Panel);
   centerText(current?"当前":turnLabel(entry.kind),state,9,current?Acting:GoldColor);
  }
  centerText(std::to_string(stack.count),quantity,11,GoldColor);
  button(card,"",[this,id=stack.id]{inspectedBattleStack_=id;},!busy,true,
         "查看"+Units[stack.unit].name+" · 数量 "+std::to_string(stack.count)+(stack.team==0?" · 己方":" · 敌方")+
         " · "+turnLabel(entry.kind)+(current?" · 当前部队":""));
 }
 if(int(order.size())>visible){
  const int left=first+visible*cardSlot;
  centerText("+"+std::to_string(order.size()-visible),{left,area.y,area.x+area.w-padding-left,area.h},12,Muted);
 }
}

void Desktop::battleInspector(const Battle& battle,const CombatStack* hovered,SDL_Rect area){
 uiSurface(area,UiMaterial::Leather);
 outline(area,Edge);
 constexpr int padding=5;
 const int x=area.x+padding,width=area.w-2*padding;
 int y=area.y+padding;
 SDL_Rect previousClip{};
 const bool clipped=SDL_RenderIsClipEnabled(renderer_);
 SDL_RenderGetClipRect(renderer_,&previousClip);
 SDL_RenderSetClipRect(renderer_,&area);

 auto centerRow=[&](const std::string& value,int height,int font,SDL_Color color){
  centerText(value,{x,y,width,height},font,color);
  y+=height;
 };
 auto nameRow=[&](const std::string& name,int height,int size,SDL_Color color){
  int pixels=0;
  while(size>9&&TTF_SizeUTF8(font(size),name.c_str(),&pixels,nullptr)==0&&pixels>width*pixelScale_)--size;
  centerRow(name,height,size,color);
 };
 bool shaded=false;
 auto stat=[&](const char* label,const std::string& value){
  if(shaded)box({x,y,width,16},Row);
  shaded=!shaded;
  text(label,x+3,y+1,10,Muted);
  rightText(value,{x+3,y,width-6,16},11,GoldColor);
  y+=16;
 };
 auto block=[&](SDL_Rect bounds){
  box(bounds,Inset);
  outline(bounds,Edge);
  box({bounds.x+1,bounds.y+1,bounds.w-2,1},Brass);
 };

 constexpr int heroHeight=245;
 block({x-2,y,width+4,heroHeight});
 const int unitTop=y+heroHeight+7;
 box({x,y+2,width,17},Row);
 centerRow("指挥英雄",21,11,GoldColor);
 constexpr int HeroWidth=57;
 const SDL_Rect heroArea{x+(width-HeroWidth)/2,y,HeroWidth,63};
 heroPortrait(game.hero,heroArea);
 outline(heroArea,Brass);
 y+=heroArea.h+2;
 nameRow(shownHeroName(game.hero),22,13,GoldColor);
 stat("攻击",std::to_string(game.primarySkill(0)));
 stat("防御",std::to_string(game.primarySkill(1)));
 stat("力量",std::to_string(game.primarySkill(2)));
 stat("知识",std::to_string(game.primarySkill(3)));
 stat("士气",std::to_string(game.armyMorale()));
 stat("幸运",std::to_string(game.armyLuck()));
 box({x+5,y+1,width-10,1},Edge);
 centerRow("魔法值",18,10,Muted);
 centerRow(std::to_string(game.hero.mana)+" / "+std::to_string(game.maxMana()),16,12,GoldColor);

 y=unitTop;
 block({x-2,y,width+4,area.y+area.h-y-padding});
 y+=2;
 const auto* stack=hovered?livingStack(battle,hovered->id):nullptr;
 if(!stack)stack=livingStack(battle,inspectedBattleStack_);
 if(!stack)stack=livingStack(battle,actingStack(battle));
 if(stack){
  const auto& unit=Units[stack->unit];
  const SDL_Color team=stack->team==0?Friendly:Hostile;
  box({x,y,width,19},team);
  centerRow(stack->team==0?"己方部队":"敌方部队",19,11,GoldColor);
  const SDL_Rect unitArea{x+(width-49)/2,y+4,49,54};
  portrait(stack->unit,unitArea,stack->origin==StackOrigin::Clone);
  outline(unitArea,Brass);
  y+=unitArea.h+5;
  nameRow(unit.name,21,13,GoldColor);
  stat("数量",std::to_string(stack->count));
  stat("攻击",std::to_string(game.battle?game.attackSkill(*stack,game.canShoot(*stack)):unit.attack));
  stat("防御",std::to_string(game.battle?game.defense(*stack):unit.defense));
  stat("伤害",std::to_string(unit.minDamage)+"–"+std::to_string(unit.maxDamage));
  stat("速度",std::to_string(game.battle?game.speed(*stack):unit.speed));
  stat("士气",std::to_string(game.morale(*stack)));
  stat("幸运",std::to_string(game.luck(*stack)));
  if(unit.shots>0)stat("弹药",std::to_string(stack->shots));

  y+=5;
  box({x+5,y,width-10,1},Edge);
  centerRow("部队生命",16,10,Muted);
  centerRow(std::to_string(stack->hp),17,12,GoldColor);
  const auto maximum=int64_t(stack->initialCount)*game.stackHealth(*stack);
  const int innerWidth=width-8;
  const int fill=maximum>0?int(std::clamp<int64_t>(stack->hp,0,maximum)*innerWidth/maximum):0;
  const SDL_Color health=stack->hp*4LL<=maximum?SDL_Color{199,105,76,255}:
                         stack->hp*2LL<=maximum?SDL_Color{207,156,88,255}:Acting;
  box({x+3,y,width-6,6},Row);
  outline({x+3,y,width-6,6},Edge);
  if(fill>0)box({x+4,y+1,fill,4},health);
  y+=11;
  for(int i=0;i<SpellCount&&y+17<=area.y+area.h-padding;++i)
   if(stack->effects[i]>0){
    box({x,y,width,16},Row);
    nameRow(Spells[i].name,17,10,Muted);
   }
 }else centerRow("无行动部队",25,11,Muted);
 SDL_RenderSetClipRect(renderer_,clipped?&previousClip:nullptr);
}
}
