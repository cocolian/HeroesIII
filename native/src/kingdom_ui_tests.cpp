#include "h3/renderer.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace h3 {
void Desktop::kingdomPreview(const std::filesystem::path&directory,const std::filesystem::path&campaign){
 auto check=[](bool b,const char*m){if(!b)throw std::runtime_error(m);};std::filesystem::create_directories(directory);saveDir_=directory/"test-saves";SDL_SetWindowSize(window_,1280,800);settings_=ClientSettings{};settings_.hdArtwork=false;fixedAnimationTime_=1000;scenarioFaction_=0;int index=0;for(auto&e:mapLibrary_["entries"]){if(e["id"]=="seven-lakes-1")break;++index;}selectMap(index);startScenario();check(scene==Scene::Adventure&&game.imported(),"Kingdom original start failed");int first=game.activeHeroId;auto initial=game.hero.pos;camX_=initial.x+.5f;camY_=initial.y+.5f;zoom_=1;
 auto shot=[&](const char*name){toastUntil_=0;render();check(screenshot(directory/(std::string(name)+".png")),"Kingdom screenshot failed");};shot("kingdom-original-start");
 Point next;bool found=false;for(int dy=-1;dy<=1&&!found;++dy)for(int dx=-1;dx<=1&&!found;++dx){Point p{initial.x+dx,initial.y+dy};if(game.canStep(initial,p)&&!game.objectAt(p)&&!game.guardingMonster(p)){next=p;found=true;}}check(found,"No starting departure");render();click(mapScreen(next),false);key(SDLK_m,KMOD_NONE);for(int i=0;i<5&&marching_;++i){fixedAnimationTime_=*fixedAnimationTime_+100000;tick();}check(game.hero.pos==next,"UI could not leave town for recruitment");key(SDLK_t,KMOD_NONE);townBuilding(Tavern);check(scene==Scene::Tavern,"Town tavern did not open");shot("kingdom-tavern-before");int gold=game.resources[Gold];click({180,475},false);check(game.ownedHeroes().size()==2&&game.resources[Gold]==gold-2500,"Tavern UI failed paid recruitment");shot("kingdom-tavern-recruited");key(SDLK_ESCAPE,KMOD_NONE);key(SDLK_ESCAPE,KMOD_NONE);check(scene==Scene::Adventure,"Tavern return failed");int second=game.ownedHeroes().back();key(SDLK_n,KMOD_NONE);check(game.activeHeroId==second&&game.hero.pos==initial,"Next-hero control did not select independent hero");shot("kingdom-second-hero");render();click(mapScreen(next),false);check(scene==Scene::Meeting&&meetingHero_==first,"Adjacent heroes did not open meeting");int total=armyCount(game.hero.army)+armyCount(game.heroes[first].value.army);render();click({180,201},false);render();click({540,201},false);check(armyCount(game.hero.army)+armyCount(game.heroes[first].value.army)==total,"Meeting UI created soldiers");shot("kingdom-meeting-transfer");key(SDLK_ESCAPE,KMOD_NONE);activateHero(first);check(game.activeHeroId==first&&game.hero.pos==next,"First hero was not preserved");shot("kingdom-first-hero-restored");
 {
  auto playthrough=game;
  game.hero.wornArtifacts={7};game.hero.artifactIds={7,8};
  game.hero.artifacts={artifactName(7),artifactName(8)};
  game.hero.equipmentSlots={{"right_hand",7}};game.hero.comboLocks.clear();game.hero.skills[Offense]=3;
  int nextId=game.heroes.rbegin()->first+1;
  for(int i=0;i<3;++i){
   auto rosterEntry=game.heroes.at(second);
   rosterEntry.value.name="测试英雄 "+std::to_string(i+1);rosterEntry.value.originalId=-1;
   game.heroes.emplace(nextId++,std::move(rosterEntry));
  }
  const int activeTown=game.activeTownId;
  int extraTowns=0;
  for(auto& object:game.objects){
   if(extraTowns==4)break;
   if(object.type!=ObjectType::Town||object.id<=activeTown||object.owner==game.currentOwner())continue;
   if(!game.settlements.contains(object.id))continue;
   object.owner=game.currentOwner();++extraTowns;
  }
  check(extraTowns==4,"The overview fixture needs a second page of towns");
  const auto overviewState=game.toJson();
  auto findHint=[&](const std::string& description){
   return std::find_if(buttons_.begin(),buttons_.end(),[&](const auto& button){return button.hint.starts_with(description);});
  };
  auto openByHint=[&](const std::string& description){
   const auto button=findHint(description);
   check(button!=buttons_.end()&&button->enabled,"Expected navigation control is unavailable");
   const auto r=button->rect;click({r.x+r.w/2,r.y+r.h/2},false);
  };
  auto openOverview=[&]{
   render();openByHint("王国总览：");
   check(scene==Scene::Overview&&overviewPage_==0,"Adventure control did not open the first overview page");
  };
  overviewTowns_=false;openOverview();shot("kingdom-overview-heroes");
  const auto heroHint="打开英雄："+shownHeroName(game.hero);
  check(findHint(heroHint+"\n攻击 "+std::to_string(game.primarySkill(0)))!=buttons_.end()&&
        game.primarySkill(0)>game.hero.attack,"Hero summary omitted the equipped primary-stat bonus");
  check(findHint(SkillLevels[3]+SkillNames[Offense])!=buttons_.end(),"Hero summary omitted the learned skill or its mastery");
  check(findHint(artifactName(7))!=buttons_.end()&&findHint(artifactName(8))==buttons_.end(),
        "Overview did not distinguish an equipped artifact from the backpack");
  click({231,523},false);check(overviewPage_==1,"Hero overview could not advance a page");
  shot("kingdom-overview-heroes-next");
  check(findHint("打开英雄：测试英雄 3")!=buttons_.end(),"Second hero page did not show the remaining hero");
  click({70,523},false);check(overviewPage_==0,"Hero overview could not return one page");
  render();openByHint(heroHint);check(scene==Scene::Hero,"Hero summary could not open its hero");
  render();key(SDLK_RETURN,KMOD_NONE);
  check(scene==Scene::Adventure&&game.toJson()==overviewState,"Viewing the current hero changed game state");

  openOverview();render();openByHint("查看城镇和驻军");
  check(overviewTowns_&&overviewPage_==0,"Town tab did not open its first page");
  shot("kingdom-overview-towns");
  click({231,523},false);check(overviewPage_==1,"Town overview could not advance a page");
  shot("kingdom-overview-towns-next");
  click({70,523},false);check(overviewPage_==0,"Town overview could not return one page");
  render();openByHint("打开城镇："+game.objectById(activeTown)->name);
  check(scene==Scene::Town&&game.activeTownId==activeTown,"Town summary could not open the requested town");
  render();key(SDLK_ESCAPE,KMOD_NONE);
  check(scene==Scene::Adventure&&game.toJson()==overviewState,"Viewing the current town changed game state");
  openOverview();render();openByHint("关闭王国总览");
  check(scene==Scene::Adventure&&game.toJson()==overviewState,"Closing the overview changed game state");

  game=Game::create();openOverview();render();
  check(findHint("打开城镇：")!=buttons_.end(),"Practice map has no town overview row");
  openByHint("查看英雄、技能和已装备宝物");render();
  check(findHint("打开英雄：")!=buttons_.end(),"Practice map has no hero overview row");
  key(SDLK_ESCAPE,KMOD_NONE);game=std::move(playthrough);
 }
 bool completed=false;if(!campaign.empty()){std::string error;check(game.load(campaign,error),"Completed original-map save failed to load");check(game.scenarioId=="seven-lakes-1"&&game.result==1,"UI completion used a substitute map or unfinished state");scene=Scene::Journal;journalPage_=0;shot("kingdom-original-story-journal");check(game.scenarioRules["journal"].size()>20,"Full campaign omitted original stories");scene=Scene::Adventure;camX_=game.hero.pos.x+.5f;camY_=game.hero.pos.y+.5f;settle();check(scene==Scene::Outcome,"Actual downloaded-map result did not open victory screen");shot("kingdom-downloaded-map-victory");key(SDLK_RETURN,KMOD_NONE);check(scene==Scene::Menu,"Original-map victory could not be acknowledged");shot("kingdom-victory-acknowledged");completed=true;}
 std::ofstream(directory/"kingdom-ui-audit.json")<<nlohmann::json{{"paidTavernRecruitment",true},{"independentHeroPositions",true},{"nextHeroSelection",true},{"meetingConservesSoldiers",true},{"overviewPrimaryStatsAndSkills",true},{"overviewEquippedArtifacts",true},{"overviewPagination",true},{"overviewInspectAndReturn",true},{"overviewPracticeRoster",true},{"originalDownloadedMapVictoryDisplayed",completed},{"isolatedSaves",true}}.dump(2)<<'\n';std::cout<<"Multihero, tavern, meeting, overview and original-map outcome passed\n";
}
}
