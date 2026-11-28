#include "h3/game.hpp"
#include "h3/localization.hpp"
#include <algorithm>
#include <cmath>

namespace h3 {
namespace {
#include "../generated/hero_defaults.inc"
bool merge(Army&a,int unit,int n){for(auto&s:a)if(!s.empty()&&s.unit==unit){if(s.count>MaxArmyStack-n)return false;s.count+=n;return true;}for(auto&s:a)if(s.empty()){s={unit,n};return true;}return false;}
Hero starter(int faction,int id){Hero h;h.name=Factions[faction].name+"英雄 "+std::to_string(id);h.originalId=faction*16;heroDefaults(h,h.originalId);h.army={Stack{faction*14,20},Stack{faction*14+2,6}};return h;}
}
void heroDefaults(Hero&h,int id){if(id<0||id>=156)return;h.originalId=id;auto stats=HeroPrimary[HeroClass[id]];h.attack=stats[0];h.defense=stats[1];h.power=stats[2];h.knowledge=stats[3];h.name=chineseMapText({},HeroNames[id]);h.skills=HeroStartingSkills[id];h.spells.fill(false);for(int spell:HeroStartingSpells[id])h.spells[spell]=true;h.spellbook=!HeroStartingSpells[id].empty()||HeroClass[id]%2==1;}
const HeroAppearance* heroAppearance(const Hero& hero){
 // Presentation only. Scenario conditions, save identities and specialties
 // continue to use the original hero ID and the map's stored name.
 struct Entry { int originalId; HeroAppearance appearance; std::string localizedName; };
 static const auto appearances=[]{
  std::array entries{
   Entry{9,{0,"姜子牙"},{}}, Entry{144,{1,"哪吒"},{}}, Entry{80,{2,"杨戬"},{}},
   Entry{6,{3,"闻仲"},{}}, Entry{136,{4,"云霄"},{}}, Entry{7,{5,"黄飞虎"},{}},
   Entry{146,{0,"姜子牙"},{}}, Entry{96,{3,"闻仲"},{}},
   Entry{23,{6,"雷震子"},{}}, Entry{102,{7,"崇黑虎"},{}}, Entry{148,{8,"黄天化"},{}},
   Entry{98,{9,"郑伦"},{}}, Entry{152,{10,"姬发"},{}}, Entry{0,{11,"武吉"},{}},
   Entry{16,{12,"龙吉公主"},{}}, Entry{32,{13,"太乙真人"},{}},
   Entry{48,{14,"妲己"},{}}, Entry{64,{15,"申公豹"},{}}, Entry{112,{16,"土行孙"},{}},
   Entry{128,{17,"金灵圣母"},{}}, Entry{131,{18,"鲁雄"},{}}
  };
  for(auto& entry:entries)entry.localizedName=chineseMapText({},HeroNames[entry.originalId]);
  return entries;
 }();
 if(hero.originalId<0&&hero.name=="凯瑟琳")return &appearances.front().appearance;
 for(const auto& entry:appearances){
  if(hero.originalId==entry.originalId&&
     (hero.name==HeroNames[entry.originalId]||hero.name==entry.localizedName))
   return &entry.appearance;
 }
 // Editor maps can use one hero template for a different named character.
 // Match both fields so Wayfarer's Yog does not also reskin Orrin as Wen Zhong.
 struct Alias { int sourceId, appearanceId; const char* map; const char* name; std::string localizedName; HeroAppearance appearance={}; };
 static const auto aliases=[&]{
  std::array entries{
   Alias{0,96,"wayfarer-1","Yog",{}},
   Alias{7,7,"lord-of-the-rings-1","King Theoden",{}},
   Alias{144,144,"empire-of-the-world-2-1","Maximus",{}},
   Alias{102,102,"to-tame-a-land-1","Ukko",{}},
   Alias{148,148,"war-of-seven-realms-1","Leon",{}},
   Alias{98,98,"jennifers-dream-journey-1","酱油哥",{}},
   Alias{152,152,"jedi-story-1","Liner Vister",{}},
   Alias{152,152,"jedi-story-2","Liner Vister",{}},
   Alias{152,152,"jedi-story-3","Liner Vister",{}}
  };
  for(auto& entry:entries){
   entry.localizedName=chineseMapText(entry.map,entry.name);
   const auto match=std::find_if(appearances.begin(),appearances.end(),[&](const auto& a){return a.originalId==entry.appearanceId;});
   if(match!=appearances.end())entry.appearance=match->appearance;
  }
  return entries;
 }();
 for(const auto& alias:aliases)
  if(hero.originalId==alias.sourceId&&alias.appearance.name&&
     (hero.name==alias.name||hero.name==alias.localizedName))return &alias.appearance;
 return nullptr;
}
std::string heroDisplayName(const Hero& hero){
 if(const auto* appearance=heroAppearance(hero))return appearance->name;
 return hero.name;
}
void Game::startingArmy(Hero&h){
 h.army={};if(h.originalId<0||h.originalId>=156)return;int chances[]={100,88,25},slot=0;
 for(int i=0;i<3;++i){const auto&def=HeroStartingArmies[h.originalId][i];if(i&&random()*100>=chances[i])continue;int count=def[1]+int(random()*(def[2]-def[1]+1));if(def[0]>=CreatureUnitCount){int artifact=def[0]==BallistaUnit?4:6;h.artifactIds.push_back(artifact);h.wornArtifacts.push_back(artifact);h.artifacts.push_back(artifactName(artifact));continue;}if(count>0)h.army[slot++]={def[0],count};}
}
int heroRetreatUnit(const Hero&h){if(h.originalId>=0&&h.originalId<156)for(auto def:HeroStartingArmies[h.originalId])if(def[0]>=0&&def[0]<CreatureUnitCount&&def[2]>0)return def[0];return Pikeman;}
int heroClassId(int id){return id>=0&&id<156?HeroClass[id]:0;}
std::string adventureHeroAsset(const Hero&hero){if(hero.onBoat)return "ab01_.def";int cls=heroClassId(hero.originalId);return "ah"+std::string(cls<10?"0":"")+std::to_string(cls)+"_.def";}
int secondarySpecialty(int hero){return hero>=0&&hero<156?HeroSecondarySpecialty[hero]:-1;}
double Game::armyPower(const Army&a){double n=0;for(auto&s:a)if(!s.empty()){const auto&u=Units[s.unit];n+=s.count*(u.hp+4.*(u.minDamage+u.maxDamage))*(1.+(u.attack+u.defense)/30.)*(u.shots?1.35:1.)*(u.flying?1.1:1.);}return n;}
void Game::recordStory(const std::string&title,const std::string&text){if(!imported()||actingOwner!=0||text.empty())return;auto&journal=scenarioRules["journal"];if(!journal.is_array())journal=nlohmann::json::array();journal.push_back({{"day",day},{"hero",hero.name},{"title",title},{"message",text},{"x",hero.pos.x},{"y",hero.pos.y},{"level",mapLevel}});if(journal.size()>2000)journal.erase(journal.begin());}
void Game::storeHero(){if(activeHeroId&&heroes.contains(activeHeroId)){if(activeHeroId&&heroes.contains(activeHeroId))heroes[activeHeroId].value=hero;heroes[activeHeroId].level=mapLevel;}if(activeTownId&&settlements.contains(activeTownId))settlements[activeTownId]=town;}
std::vector<int> Game::ownedHeroes()const{std::vector<int>out;for(auto&[id,h]:heroes)if(h.owner==actingOwner)out.push_back(id);return out;}
void Game::syncHeroObjects(){
 std::erase_if(objects,[&](const auto&o){return o.properties.is_object()&&o.properties.contains("mapHero")&&(!heroes.contains(o.id)||o.id==activeHeroId);});
 for(const auto&[id,h]:heroes){if(id==activeHeroId)continue;auto*o=objectById(id);if(!o){Object next;next.id=id;next.type=ObjectType::EnemyHero;next.sourceClass=34;next.sprite=h.sprite;next.properties=h.properties;next.properties["mapHero"]=true;objects.push_back(next);o=&objects.back();}o->type=ObjectType::EnemyHero;o->properties["mapHero"]=true;o->name=h.value.name;o->owner=h.owner;o->pos=h.value.pos;o->anchor={h.value.pos.x+1,h.value.pos.y};o->level=h.level;o->army=h.value.army;}
}
bool Game::selectHero(int id){if(pendingTreasure()||pendingPandora()||neutralOffer)return false;if(battle||report||!hero.levelChoices.empty())return false;auto at=heroes.find(id);if(at==heroes.end()||at->second.owner!=actingOwner)return false;storeHero();activeHeroId=id;hero=at->second.value;mapLevel=at->second.level;syncHeroObjects();for(const auto&o:objects)if(o.type==ObjectType::Town&&o.owner==actingOwner&&o.level==mapLevel&&o.pos==hero.pos){selectTown(o.id);break;}reveal();return true;}
void Game::resetMapHeroes(){
 if(!imported()||!heroes.empty())return;if(!scenarioRules.contains("everOwnedTown")){scenarioRules["everOwnedTown"]=std::array<bool,8>{};for(const auto&o:objects)if(o.type==ObjectType::Town&&o.owner>=0)scenarioRules["everOwnedTown"][o.owner]=true;}int next=0;for(auto&o:objects)next=std::max(next,o.id);activeHeroId=scenarioRules.value("initialHeroSourceId",-1)>0?scenarioRules["initialHeroSourceId"].get<int>():++next;next=std::max(next,activeHeroId);repairArtifactLocks(hero);heroes[activeHeroId]={hero,0,mapLevel};if(scenarioRules.contains("initialHeroProperties")&&scenarioRules["initialHeroProperties"].is_object())heroes[activeHeroId].properties=scenarioRules["initialHeroProperties"];
 for(auto&o:objects)if((o.sourceClass==34||o.sourceClass==70)&&o.owner>=0){Hero h;const auto&p=o.properties;h.pos=o.pos;h.name=o.name;h.originalId=p.value("type",0);heroDefaults(h,h.originalId);h.name=p.value("name",h.name);h.army=o.army;if(!armyCount(h.army))startingArmy(h);if(p.contains("primary_skills")){auto&s=p["primary_skills"];h.attack=s.value("attack",2);h.defense=s.value("defense",2);h.power=s.value("spell_power",1);h.knowledge=s.value("knowledge",2);}h.xp=std::clamp(p.value("experience",0),0,1000000000);while(h.level<70&&h.xp>=experienceForLevel(h.level+1))++h.level;
 if(p.contains("secondary_skills")){h.skills.fill(0);const int skills[]={Pathfinding,Archery,Logistics,Scouting,Diplomacy,Navigation,Leadership,Wisdom,Mysticism,LuckSkill,Ballistics,EagleEye,Necromancy,Estates,FireMagic,AirMagic,WaterMagic,EarthMagic,Scholar,Tactics,Artillery,Learning,Offense,Armorer,Intelligence,Sorcery,Resistance,FirstAid};for(const auto&s:p["secondary_skills"]){int skill=s.value("type",-1);if(skill>=0&&skill<28&&skills[skill]>=0)h.skills[skills[skill]]=std::clamp(s.value("level",0),0,3);}}
 if(p.contains("spells"))for(int spell=0;spell<SpellCount;++spell){int original=Spells[spell].originalId;if(original>=0&&original<int(scenarioRules["spellNames"].size()))h.spells[spell]=p["spells"].value(scenarioRules["spellNames"][original].get<std::string>(),false);}
 if(p.contains("artifacts")){const auto&a=p["artifacts"];h.equipmentSlots=a["equipped"].get<std::map<std::string,int>>();for(const auto&[slot,item]:a["equipped"].items()){int artifact=item;if(slot=="spellbook"){h.spellbook=artifact>=0;continue;}if(artifact>=0){h.artifactIds.push_back(artifact);h.wornArtifacts.push_back(artifact);h.artifacts.push_back(artifactName(artifact));}}for(int artifact:a["backpack"])if(artifact>=0){h.artifactIds.push_back(artifact);h.artifacts.push_back(artifactName(artifact));}}
 repairArtifactLocks(h);h.onBoat=tiles[(o.level*mapHeight+o.pos.y)*mapWidth+o.pos.x].terrain==Terrain::Water;heroes[o.id]={h,o.owner,o.level};heroes[o.id].patrolRadius=p.value("patrol_radius",-1);heroes[o.id].patrolOrigin=o.pos;heroes[o.id].sprite=o.sprite;heroes[o.id].properties=o.properties;}
 for(int owner=0;owner<8;++owner){playerResources[owner]=startingResources(scenarioRules.value("difficulty",1),owner!=0);playerFog[owner].assign(tiles.size(),false);if(owner==0)continue;bool exists=false;for(auto&[id,h]:heroes)exists|=h.owner==owner;if(exists)continue;for(auto&o:objects)if(o.type==ObjectType::Town&&o.owner==owner){auto h=starter(settlements[o.id].faction,next+1);startingArmy(h);h.pos=o.pos;heroes[++next]={h,owner,o.level};heroes[next].sprite=adventureHeroAsset(h);break;}}
 playerResources[0]=resources;auto saved=hero;int level=mapLevel;
 for(auto&[id,h]:heroes){hero=h.value;mapLevel=h.level;hero.mana=maxMana();hero.maxMovement=hero.movement=movementAllowance(h.owner);h.value=hero;for(int y=std::max(0,hero.pos.y-6);y<std::min(mapHeight,hero.pos.y+6);++y)for(int x=std::max(0,hero.pos.x-6);x<std::min(mapWidth,hero.pos.x+6);++x)if(std::hypot(x-hero.pos.x,y-hero.pos.y)<6)playerFog[h.owner][(mapLevel*mapHeight+y)*mapWidth+x]=true;}
 hero=heroes[activeHeroId].value;mapLevel=level;for(size_t i=0;i<tiles.size();++i){playerFog[0][i]=playerFog[0][i]||tiles[i].seen;tiles[i].seen=playerFog[0][i];}syncHeroObjects();
}
std::string Game::recruitHero(){
 if(!imported()||battle||report||neutralOffer||result||!hero.levelChoices.empty())return "当前不能招募英雄。";storeHero();if(!hasTown()||!town.built[Tavern])return "需要在已拥有的城镇建造酒馆。";if(ownedHeroes().size()>=8)return "冒险地图最多同时拥有八名英雄。";if(resources[Gold]<2500)return "需要 2500 金币。";
 for(const auto&[id,h]:heroes)if(h.owner==actingOwner&&h.level==town.level&&h.value.pos==town.pos)return "请先将城门口的英雄移开。";
 int next=activeHeroId;for(auto&o:objects)next=std::max(next,o.id);for(auto&[id,h]:heroes)next=std::max(next,id);Hero h=starter(town.faction,next+1);for(int candidate=town.faction*16;candidate<std::min(144,town.faction*16+16);++candidate)if(std::none_of(heroes.begin(),heroes.end(),[&](auto&p){return p.second.value.originalId==candidate;})&&std::none_of(retiredHeroes.begin(),retiredHeroes.end(),[&](auto&r){return r.value.originalId==candidate;})){heroDefaults(h,candidate);break;}startingArmy(h);auto retired=std::find_if(retiredHeroes.begin(),retiredHeroes.end(),[&](auto&r){return r.owner==currentOwner()&&r.week==(day-1)/7;});bool rehired=retired!=retiredHeroes.end();if(rehired){h=retired->value;retiredHeroes.erase(retired);}h.keys=hero.keys;h.pos=town.pos;auto previous=hero;hero=h;h.maxMovement=movementAllowance();if(rehired)h.movement=std::min(h.movement,h.maxMovement);else{h.mana=maxMana();h.movement=h.maxMovement;}hero=previous;heroes[++next]={h,actingOwner,town.level};heroes[next].sprite=adventureHeroAsset(h);resources[Gold]-=2500;syncHeroObjects();if(!activeHeroId)selectHero(next);message(heroDisplayName(h)+"已从酒馆加入，花费 2500 金币。");return log.back();
}
std::string Game::transferHeroArmy(int other,int from,int to,int amount){
 if(battle||report||neutralOffer||result||from<0||from>=7||to<0||to>=7||amount<=0)return "当前不能交换部队。";auto at=heroes.find(other);if(at==heroes.end()||at->second.owner!=actingOwner||at->second.level!=mapLevel||std::max(std::abs(at->second.value.pos.x-hero.pos.x),std::abs(at->second.value.pos.y-hero.pos.y))>1)return "两名英雄必须在相邻位置会面。";
 auto&s=hero.army[from];auto&t=at->second.value.army[to];if(s.empty()||amount>s.count||(!t.empty()&&t.unit!=s.unit&&amount!=s.count)||(t.unit==s.unit&&t.count>MaxArmyStack-amount))return "部队类型、数量或目标栏位无效。";bool swap=!t.empty()&&t.unit!=s.unit;if(armyCount(hero.army)==amount&&!swap)return "英雄不能交出最后一名士兵。";if(swap)std::swap(s,t);else{t={s.unit,t.count+amount};s.count-=amount;if(!s.count)s={};}storeHero();syncHeroObjects();return "部队交换完成。";
}
void Game::manageKingdom(bool recruitMore){
 if(!imported()||battle||report||neutralOffer||result)return;
 if(hero.spells[TownPortal]&&hero.spellbook&&hero.mana>=spellCost(TownPortal)&&hero.movement>=300&&!visiting())for(int id:portalTowns()){auto*city=objectById(id);const auto&t=settlements.at(id);if(city->level==mapLevel&&std::max(std::abs(city->pos.x-hero.pos.x),std::abs(city->pos.y-hero.pos.y))<15)continue;bool occupied=std::any_of(heroes.begin(),heroes.end(),[&](auto&h){return h.first!=activeHeroId&&h.second.value.pos==city->pos&&h.second.level==city->level;});if(occupied)continue;if(armyPower(t.garrison)>std::max(2000.,armyPower(hero.army)*.5)){if(castAdventure(TownPortal,{-1,-1},id).empty())break;}}
 optimizeEquipment();
 // A town-only kingdom must save the tavern fee before buying more garrison.
 if(ownedHeroes().empty()){
  for(const auto&o:objects)if(o.type==ObjectType::Town&&o.owner==actingOwner&&settlements.contains(o.id)&&settlements[o.id].built[Tavern]){selectTown(o.id);break;}
  if(resources[Gold]>=2500)recruitHero();
  if(ownedHeroes().empty())return;
 }
 for(int a=0;a<7;++a)for(int b=a+1;b<7;++b)if(!hero.army[a].empty()&&hero.army[a].unit==hero.army[b].unit&&hero.army[a].count<=MaxArmyStack-hero.army[b].count){hero.army[a].count+=hero.army[b].count;hero.army[b]={};}std::vector<int>towns;for(auto&o:objects)if(o.type==ObjectType::Town&&o.owner==actingOwner)towns.push_back(o.id);int previous=activeTownId;bool needsBoat=!hero.onBoat&&std::none_of(objects.begin(),objects.end(),[&](auto&o){return o.type==ObjectType::Boat&&o.level==mapLevel&&tile(o.pos)->seen&&!path(o.pos).empty();})&&std::any_of(objects.begin(),objects.end(),[&](auto&o){return o.sourceClass==87&&tiles[(o.level*mapHeight+o.pos.y)*mapWidth+o.pos.x].seen;});int reserveGold=needsBoat?1000:0,reserveWood=needsBoat?10:0;bool returningHero=std::any_of(retiredHeroes.begin(),retiredHeroes.end(),[&](auto&r){return r.owner==currentOwner()&&r.week==(day-1)/7;});if(returningHero)reserveGold=std::max(reserveGold,2500);
 for(int id:towns){selectTown(id);const int order[]={Marketplace,MageGuild,ArcherTower,UpArcherTower,UpGuardhouse,GriffinTower,UpGriffinTower,TownHall,Shipyard,Barracks,Blacksmith,CityHall,Monastery,Fort,Citadel,Castle,Capitol,TrainingGrounds,Portal,MageGuild2,MageGuild3,Guardhouse,UpGuardhouse,MageGuild4,MageGuild5};for(int b:order){if(constructionState(b)==BuildState::NoResources&&marketplaces()>0&&buildingRequirementsMet(b)){const auto&cost=townDef().buildings[b].cost;int total=cost[Gold];std::array<int,ResourceCount>lots{};bool fits=true;for(int r=1;r<ResourceCount;++r)if(resources[r]<cost[r]){auto rate=marketRate(Gold,r,marketplaces());if(!rate){fits=false;break;}lots[r]=(cost[r]-resources[r]+rate->receive-1)/rate->receive;total+=lots[r]*rate->give;}if(fits&&resources[Gold]>=total)for(int r=1;r<ResourceCount;++r)if(lots[r])trade(Gold,r,lots[r]);}if(constructionState(b)==BuildState::Ready&&(b==Shipyard||(resources[Gold]>=townDef().buildings[b].cost[Gold]+reserveGold&&(!townDef().buildings[b].cost[Wood]||resources[Wood]>=townDef().buildings[b].cost[Wood]+reserveWood)))){build(b);break;}}
  for(int slot=0;slot<ArmySlots;++slot)if(!town.garrison[slot].empty()&&!Units[town.garrison[slot].unit].upgraded)upgrade(true,slot);
  for(int a=0;a<ArmySlots;++a)for(int b=a+1;b<ArmySlots;++b)if(!town.garrison[a].empty()&&town.garrison[a].unit==town.garrison[b].unit&&town.garrison[a].count<=MaxArmyStack-town.garrison[b].count){town.garrison[a].count+=town.garrison[b].count;town.garrison[b]={};}
  if(town.built[Shipyard])buyBoat();bool here=visiting();const int marketCount=marketplaces();if(here&&town.built[MageGuild]){buySpellbook();learnTownSpells();}for(int tier=6;tier>=0;--tier){int u=recruitableUnits()[tier];if(u<0)continue;const auto price=unitCost(u);auto goldCost=[&](int count){int64_t total=int64_t(price[Gold])*count;for(int r=1;r<ResourceCount;++r){int64_t missing=int64_t(price[r])*count-resources[r];if(missing<=0)continue;auto rate=marketRate(Gold,r,marketCount);if(!rate)return int64_t(1000000000000LL);total+=(missing+rate->receive-1)/rate->receive*rate->give;}return total;};int lo=0,hi=town.pool[tier];while(lo<hi){int mid=lo+(hi-lo+1)/2;if(goldCost(mid)<=std::max(0,resources[Gold]-reserveGold))lo=mid;else hi=mid-1;}int count=lo;for(const auto&s:town.garrison)if(s.unit==u)count=std::min(count,MaxArmyStack-s.count);if(!count)continue;bool fits=std::any_of(town.garrison.begin(),town.garrison.end(),[u,count](auto&s){return s.empty()||(s.unit==u&&s.count<=MaxArmyStack-count);});if(!fits){int weakest=0;for(int slot=1;slot<ArmySlots;++slot){Army a{},b{};a[0]=town.garrison[slot];b[0]=town.garrison[weakest];if(armyPower(a)<armyPower(b))weakest=slot;}Army old{},newArmy{};old[0]=town.garrison[weakest];newArmy[0]={u,count};if(armyPower(newArmy)<=armyPower(old)*1.3)continue;dismiss(true,weakest);}for(int r=1;r<ResourceCount;++r)if(price[r]>0&&resources[r]<price[r]*count){auto rate=marketRate(Gold,r,marketCount);int lots=(price[r]*count-resources[r]+rate->receive-1)/rate->receive;trade(Gold,r,lots);}recruit(u,count,true);}
  if(here){for(int slot=0;slot<7;++slot)if(!hero.army[slot].empty()&&!Units[hero.army[slot].unit].upgraded)upgrade(false,slot);for(int a=0;a<ArmySlots;++a)for(int b=a+1;b<ArmySlots;++b)if(!hero.army[a].empty()&&hero.army[a].unit==hero.army[b].unit&&hero.army[a].count<=MaxArmyStack-hero.army[b].count){hero.army[a].count+=hero.army[b].count;hero.army[b]={};}for(int slot=0;slot<7;++slot)if(!town.garrison[slot].empty()){auto stack=town.garrison[slot];if(merge(hero.army,stack.unit,stack.count))town.garrison[slot]={};else{int weakest=0;int reserved=hero.skills[Necromancy]?baseUnit(raisedUnit(hero)):-1;for(int h=0;h<7;++h)if(baseUnit(hero.army[h].unit)!=reserved){weakest=h;break;}for(int h=1;h<7;++h){if(baseUnit(hero.army[h].unit)==reserved)continue;Army a{},b{};a[0]=hero.army[h];b[0]=hero.army[weakest];if(armyPower(a)<armyPower(b))weakest=h;}Army a{},b{};a[0]=stack;b[0]=hero.army[weakest];if(armyPower(a)>armyPower(b)*1.3)transfer(true,slot,false,weakest,stack.count);}}for(int slot=0;slot<7;++slot)if(!hero.army[slot].empty()&&!(hero.army[slot].unit%2))upgrade(false,slot);if(town.built[MageGuild]){buySpellbook();learnTownSpells();}}
  if(ownedHeroes().size()<8&&resources[Gold]>=(returningHero?2500:5000)&&(returningHero||(recruitMore&&ownedHeroes().size()<2))){recruitHero();returningHero=std::any_of(retiredHeroes.begin(),retiredHeroes.end(),[&](auto&r){return r.owner==currentOwner()&&r.week==(day-1)/7;});}settlements[id]=town;if(auto*o=objectById(id))o->army=town.garrison;
 }
 int leader=armyLeader();if(leader&&leader!=activeHeroId&&heroes.contains(leader)){const auto&recipient=heroes.at(leader);if(recipient.level==mapLevel&&recipient.value.onBoat==hero.onBoat&&std::max(std::abs(recipient.value.pos.x-hero.pos.x),std::abs(recipient.value.pos.y-hero.pos.y))<=1){meetHero(leader);int keeper=-1;for(int slot=0;slot<7;++slot)if(!hero.army[slot].empty()&&(keeper<0||Units[hero.army[slot].unit].speed>Units[hero.army[keeper].unit].speed))keeper=slot;for(int slot=0;slot<7;++slot)if(!hero.army[slot].empty()){int dest=-1;for(int i=0;i<7;++i)if(recipient.value.army[i].empty()||recipient.value.army[i].unit==hero.army[slot].unit){dest=i;break;}if(dest>=0){int n=std::min(hero.army[slot].count-(slot==keeper?1:0),armyCount(hero.army)-1);if(n>0)transferHeroArmy(leader,slot,dest,n);}else{int weakest=0;int reserved=recipient.value.skills[Necromancy]?baseUnit(raisedUnit(recipient.value)):-1;for(int i=0;i<7;++i)if(baseUnit(recipient.value.army[i].unit)!=reserved){weakest=i;break;}for(int i=1;i<7;++i){if(baseUnit(recipient.value.army[i].unit)==reserved)continue;Army a{},b{};a[0]=recipient.value.army[i];b[0]=recipient.value.army[weakest];if(armyPower(a)<armyPower(b))weakest=i;}Army a{},b{};a[0]=hero.army[slot];b[0]=recipient.value.army[weakest];if(armyPower(a)>armyPower(b)*1.3)transferHeroArmy(leader,slot,weakest,hero.army[slot].count);}}}}

 if(previous&&objectById(previous)&&objectById(previous)->owner==actingOwner)selectTown(previous);storeHero();syncHeroObjects();
}
}
namespace h3 {
void Game::mapNewDay(){
 if(!imported()||heroes.empty())return;storeHero();auto active=hero;int level=mapLevel;
 for(auto&[id,h]:heroes){hero=h.value;mapLevel=h.level;hero.maxMovement=hero.movement=movementAllowance(h.owner);if(hero.mana<maxMana())hero.mana=std::min(maxMana(),hero.mana+manaRecovery(hero));for(const auto&o:objects)if(o.type==ObjectType::Town&&o.owner==h.owner&&o.level==h.level&&o.pos==hero.pos&&settlements.contains(o.id)&&settlements[o.id].built[MageGuild])hero.mana=std::max(hero.mana,maxMana());h.value=hero;}
 hero=active;mapLevel=level;if(activeHeroId&&heroes.contains(activeHeroId))heroes[activeHeroId].value=hero;
 payComputerIncome();
 computerTurns();
}
}
namespace h3 {
bool Game::coastalTown()const{for(int dy=-4;dy<=4;++dy)for(int dx=-4;dx<=4;++dx)if(auto*t=tile({town.pos.x+dx,town.pos.y+dy});t&&t->terrain==Terrain::Water&&!t->blocked)return true;return false;}
std::string Game::buyBoat(int shipyard){
 if(!imported()||battle||report||neutralOffer||result)return "当前不能购买船只。";Point origin=town.pos;int level=town.level;if(shipyard){auto*o=objectById(shipyard);if(!o||o->sourceClass!=87||hero.pos!=o->pos||mapLevel!=o->level)return "英雄必须抵达船厂。";origin=o->pos;level=o->level;}else if(!hasTown()||!town.built[Shipyard])return "需要先建造船坞。";
 for(const auto&o:objects)if(o.type==ObjectType::Boat&&o.level==level&&std::max(std::abs(o.pos.x-origin.x),std::abs(o.pos.y-origin.y))<=5)return "船坞附近已有空船。";if(resources[Gold]<1000||resources[Wood]<10)return "购买船只需要 1000 金币和 10 木材。";
 int old=mapLevel;mapLevel=level;Point berth{-1,-1};int best=1000;for(int dy=-5;dy<=5;++dy)for(int dx=-5;dx<=5;++dx){Point p{origin.x+dx,origin.y+dy};auto*t=tile(p);if(!t||t->blocked||t->terrain!=Terrain::Water||objectAt(p))continue;bool coast=false;for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)if(auto*n=tile({p.x+x,p.y+y});n&&n->terrain!=Terrain::Water&&!n->blocked)coast=true;int distance=dx*dx+dy*dy;if(coast&&distance<best){berth=p;best=distance;}}
 mapLevel=old;if(berth.x<0)return "船坞附近没有空闲泊位。";resources[Gold]-=1000;resources[Wood]-=10;Object boat;for(const auto&o:objects)boat.id=std::max(boat.id,o.id);for(auto&[id,h]:heroes)boat.id=std::max(boat.id,id);++boat.id;boat.type=ObjectType::Boat;boat.pos=boat.anchor=berth;boat.level=level;boat.sourceClass=8;boat.sprite="avxboat1.def";boat.name="船只";objects.push_back(boat);message("购买船只，花费 1000 金币和 10 木材。");return log.back();
}
}
namespace h3 {
int Game::armyLeader()const{
 int leader=0;double best=-1,bestArmy=-1;for(const auto&[id,h]:heroes)if(h.owner==currentOwner()){const auto&who=id==activeHeroId?hero:h.value;if(!armyCount(who.army)||(h.owner>0&&h.patrolRadius>=0))continue;double score=who.level*200;for(int i=0;i<4;++i)score+=heroPrimary(who,i)*40;for(int skill:{Necromancy,Archery,Offense,Armorer})score+=who.skills[skill]*60;score+=who.skills[Tactics]*30;score+=who.skills[Diplomacy]*500;score+=std::count(who.spells.begin(),who.spells.end(),true)*4;double army=armyPower(who.army);score+=100*std::log2(std::max(1.,army));int specialty=secondarySpecialty(who.originalId);if(specialty==Necromancy||specialty==Archery||specialty==Offense||specialty==Armorer||specialty==Sorcery)score+=300;if(score>best||(score==best&&army>bestArmy)){leader=id;best=score;bestArmy=army;}}
 return leader;
}
}
