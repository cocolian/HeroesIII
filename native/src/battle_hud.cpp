#include "h3/renderer.hpp"

#include <algorithm>
#include <tuple>

namespace h3 {
namespace {
constexpr SDL_Color Panel{42,33,28,255};
constexpr SDL_Color Inset{30,24,23,255};
constexpr SDL_Color Edge{117,86,60,255};
constexpr SDL_Color GoldColor{236,209,146,255};
constexpr SDL_Color Muted{190,171,145,255};
constexpr SDL_Color Acting{125,218,200,255};
constexpr SDL_Color Friendly{52,78,106,255};
constexpr SDL_Color Hostile{112,60,51,255};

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
 box(area,Panel);
 outline(area,Edge);
 const bool busy=battleMotion_.active();
 const int activeId=actingStack(battle);
 if(inspectedBattleStack_>=0&&!livingStack(battle,inspectedBattleStack_))inspectedBattleStack_=-1;
 const auto order=turnOrder(game,battle);

 constexpr int headerWidth=94,padding=7,cardGap=5,cardSlot=61;
 const SDL_Rect header{area.x+padding,area.y+padding,headerWidth-padding-3,area.h-2*padding};
 box(header,Inset);
 outline(header,Edge);
 centerText(battle.tacticsTeam>=0?"战术准备":"第 "+std::to_string(battle.round)+" 轮",
            {header.x,header.y+3,header.w,28},15,GoldColor);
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
  box(card,Inset);
  const SDL_Color tint=stack.team==0?Friendly:Hostile;
  const int portraitHeight=card.h-18;
  const int portraitWidth=portraitHeight*58/64;
  portrait(stack.unit,{card.x+(card.w-portraitWidth)/2,card.y+1,portraitWidth,portraitHeight},stack.origin==StackOrigin::Clone);
  const SDL_Rect quantity{card.x+1,card.y+card.h-16,card.w-2,15};
  box(quantity,tint);
  outline(card,current?Acting:inspected?GoldColor:Edge);
  if(current)box({card.x+1,card.y+1,card.w-2,2},Acting);
  if(current||entry.kind==TurnKind::Wait||entry.kind==TurnKind::Morale){
   const SDL_Rect state{card.x+2,card.y+4,22,13};
   box(state,Panel);
   centerText(current?"当前":turnLabel(entry.kind),state,9,current?Acting:GoldColor);
  }
  centerText(std::to_string(stack.count),quantity,10);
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
 box(area,Panel);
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
 auto stat=[&](const char* label,const std::string& value){
  text(label,x,y+1,10,Muted);
  rightText(value,{x,y,width,16},10,GoldColor);
  y+=16;
 };
 auto divider=[&]{
  y+=6;
  box({x,y,width,1},Edge);
  y+=5;
 };

 centerRow("指挥英雄",22,12,GoldColor);
 constexpr int HeroWidth=54;
 const SDL_Rect heroArea{x+(width-HeroWidth)/2,y,HeroWidth,60};
 heroPortrait(game.hero,heroArea);
 y+=heroArea.h+2;
 nameRow(shownHeroName(game.hero),23,12,GoldColor);
 stat("攻击",std::to_string(game.primarySkill(0)));
 stat("防御",std::to_string(game.primarySkill(1)));
 stat("力量",std::to_string(game.primarySkill(2)));
 stat("知识",std::to_string(game.primarySkill(3)));
 stat("士气",std::to_string(game.armyMorale()));
 stat("幸运",std::to_string(game.armyLuck()));
 centerRow("魔法值",19,10,Muted);
 centerRow(std::to_string(game.hero.mana)+" / "+std::to_string(game.maxMana()),19,11,GoldColor);
 divider();

 const auto* stack=hovered?livingStack(battle,hovered->id):nullptr;
 if(!stack)stack=livingStack(battle,inspectedBattleStack_);
 if(!stack)stack=livingStack(battle,actingStack(battle));
 if(stack){
  const auto& unit=Units[stack->unit];
  const SDL_Color team=stack->team==0?Friendly:Hostile;
  box({x,y,width,20},team);
  centerRow(stack->team==0?"己方部队":"敌方部队",20,11,GoldColor);
  constexpr int PortraitWidth=45;
  portrait(stack->unit,{x+(width-PortraitWidth)/2,y+3,PortraitWidth,50},stack->origin==StackOrigin::Clone);
  y+=54;
  nameRow(unit.name,21,12,GoldColor);
  stat("数量",std::to_string(stack->count));
  stat("攻击",std::to_string(game.battle?game.attackSkill(*stack,game.canShoot(*stack)):unit.attack));
  stat("防御",std::to_string(game.battle?game.defense(*stack):unit.defense));
  stat("伤害",std::to_string(unit.minDamage)+"–"+std::to_string(unit.maxDamage));
  stat("速度",std::to_string(game.battle?game.speed(*stack):unit.speed));
  stat("士气",std::to_string(game.morale(*stack)));
  stat("幸运",std::to_string(game.luck(*stack)));
  if(unit.shots>0)stat("弹药",std::to_string(stack->shots));

  divider();
  centerRow("部队生命",18,10,Muted);
  centerRow(std::to_string(stack->hp),18,11,GoldColor);
  const auto maximum=int64_t(stack->initialCount)*game.stackHealth(*stack);
  const int fill=maximum>0?int(std::clamp<int64_t>(stack->hp,0,maximum)*width/maximum):0;
  box({x,y,width,4},Inset);
  if(fill>0)box({x,y,fill,4},{95,159,108,255});
  y+=8;
  for(int i=0;i<SpellCount&&y+17<=area.y+area.h-padding;++i)
   if(stack->effects[i]>0)nameRow(Spells[i].name,17,10,Muted);
 }else centerRow("无行动部队",25,11,Muted);
 SDL_RenderSetClipRect(renderer_,clipped?&previousClip:nullptr);
}
}
