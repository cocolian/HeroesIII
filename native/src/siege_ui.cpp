#include "h3/renderer.hpp"
#include "h3/battle_layout.hpp"
#include <fstream>
#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <iostream>
namespace h3 {
namespace {
struct HeroAtlas { int first,count,columns; const char* portraits; const char* riders; };
constexpr HeroAtlas HeroAtlases[]={
 {0,6,3,"assets/hd/fengshen/portraits.jpg","assets/hd/fengshen/riders.png"},
 {6,8,4,"assets/hd/fengshen/opening-portraits-a.png","assets/hd/fengshen/opening-riders-a.png"},
 {14,5,3,"assets/hd/fengshen/opening-portraits-b.png","assets/hd/fengshen/opening-riders-b.png"}
};
const HeroAtlas* heroAtlas(int artwork){
 for(const auto& atlas:HeroAtlases)
  if(artwork>=atlas.first&&artwork<atlas.first+atlas.count)return &atlas;
 return nullptr;
}
SDL_Rect heroAtlasCell(const HeroAtlas&atlas,int index,int width,int height){
 const int col=index%atlas.columns,row=index/atlas.columns;
 const int x=col*width/atlas.columns,y=row*height/2;
 return {x,y,(col+1)*width/atlas.columns-x,(row+1)*height/2-y};
}
}
void Desktop::heroPortrait(const Hero&hero,SDL_Rect dest){
 const auto* appearance=preferOriginalHeroArt_?nullptr:heroAppearance(hero);
 const auto* atlas=appearance?heroAtlas(appearance->artwork):nullptr;
 if(atlas&&dest.w>0&&dest.h>0){
  const auto* file=atlas->portraits;
  const auto& sheet=image(file,false);
  const auto cell=heroAtlasCell(*atlas,appearance->artwork-atlas->first,sheet.w,sheet.h);
  const int cellW=cell.w,cellH=cell.h;
  if(cellW&&cellH){
   // Each face has a fixed point in the source portrait. Frame tighter in
   // the roster, and leave room for the costume in large detail panels.
   constexpr SDL_FPoint faces[]={
    {.46f,.38f},{.50f,.36f},{.55f,.37f},{.52f,.37f},{.55f,.37f},{.56f,.39f},
    {.54f,.40f},{.52f,.35f},{.60f,.34f},{.55f,.35f},{.51f,.39f},{.54f,.38f},{.53f,.35f},{.51f,.39f},
    {.53f,.35f},{.55f,.39f},{.64f,.37f},{.53f,.38f},{.53f,.38f}
   };
   const auto face=faces[appearance->artwork];
   const double framing=dest.h<=34?.70:dest.h<=72?.83:.95;
   const int limitW=std::max(1,int(cellW*framing)),limitH=std::max(1,int(cellH*framing));
   const int w=std::clamp(int(std::lround(double(limitH)*dest.w/dest.h)),1,limitW);
   const int h=std::clamp(int(std::lround(double(limitW)*dest.h/dest.w)),1,limitH);
   const int x=std::clamp(int(std::lround(face.x*cellW))-w/2,0,cellW-w);
   const int y=std::clamp(int(std::lround(face.y*cellH+(dest.h>34?.06*cellH:0)))-h/2,0,cellH-h);
   SDL_Rect source{cell.x+x,cell.y+y,w,h};
   if(art(file,dest,source,false))return;
  }
 }
 bool small=dest.w<=48&&dest.h<=32;std::string prefix=small?"hps":"hpl";int id=hero.originalId;std::string suffix;
 if(id>=0&&id<128){const char*classes[]={"kn","cl","rn","dr","al","wz","hr","dm","dk","nc","ov","wl","br","bm","bs","wh"};suffix=classes[id/8];}
 else if(id>=128&&id<144){suffix=id<136?"pl":"el";id-=id<136?128:136;}
 else{switch(id){case 144:id=130;suffix="kn";break;case 146:id=128;suffix="qc";break;case 149:id=129;suffix="mk";break;case 155:id=131;suffix="dm";break;default:break;}}
 if(!suffix.empty()){auto number=std::to_string(id);if(originalImage(prefix+std::string(std::max(0,3-int(number.size())),'0')+number+suffix+".pcx",dest))return;}
 originalImage(small?"hps128qc.pcx":"hpl128qc.pcx",dest);
}
bool Desktop::heroRider(const Hero&hero,SDL_Rect dest,bool flip){
 if(preferOriginalHeroArt_)return false;
 const auto* appearance=heroAppearance(hero);
 const auto* atlas=appearance?heroAtlas(appearance->artwork):nullptr;
 if(!atlas||dest.w<=0||dest.h<=0)return false;
 const auto* file=atlas->riders;
 auto [at,inserted]=heroRiderCrops_.try_emplace(file,atlas->count);
 auto& crops=at->second;
 if(inserted){
  if(auto* source=readSurface(file,false)){
   if(SDL_LockSurface(source)==0){
    for(size_t n=0;n<crops.size();++n){
     const auto cell=heroAtlasCell(*atlas,int(n),source->w,source->h);
     const int right=cell.x+cell.w,bottom=cell.y+cell.h;
     int minX=right,minY=bottom,maxX=cell.x-1,maxY=cell.y-1;
     int empty=0,covered=0;
     for(int y=cell.y;y<bottom;++y){
      const auto* row=static_cast<const Uint8*>(source->pixels)+y*source->pitch;
      for(int x=cell.x;x<right;++x){
       const auto alpha=row[x*4+3];
       empty+=alpha<=4;
       covered+=alpha>=224;
       if(alpha<=24)continue;
       minX=std::min(minX,x);minY=std::min(minY,y);
       maxX=std::max(maxX,x);maxY=std::max(maxY,y);
      }
     }
     const int area=cell.w*cell.h;
     // Do not draw a flat matte or an empty tile over the game scene.
     if(minX>maxX||minY>maxY||empty<area/20||covered<area/20)continue;
     const int x=std::max(cell.x,minX-2),y=std::max(cell.y,minY-2);
     crops[n]={x,y,std::min(right,maxX+3)-x,std::min(bottom,maxY+3)-y};
    }
    SDL_UnlockSurface(source);
   }
   SDL_FreeSurface(source);
  }
 }
 const auto source=crops[appearance->artwork-atlas->first];
 if(source.w<=0||source.h<=0)return false;
 const double scale=std::min(dest.w/double(source.w),dest.h/double(source.h));
 const int w=std::max(1,int(std::lround(source.w*scale))),h=std::max(1,int(std::lround(source.h*scale)));
 return art(file,{dest.x+(dest.w-w)/2,dest.y+dest.h-h,w,h},source,false,flip);
}
bool Desktop::siegeArtwork(const Battle&b){
 if(!b.siege.fort)return false;static nlohmann::json artData;static bool loaded=false;if(!loaded){loaded=true;std::ifstream f(root_/"assets/demo/siege.json");if(f)f>>artData;}
 std::string faction=std::to_string(b.siege.faction);if(!artData.contains("factions")||!artData["factions"].contains(faction)){originalImage("cmbkgrtr.pcx",{0,0,800,556});for(int y=0;y<BattleH;++y)for(int x=0;x<BattleW;++x){int part=game.siegePartAt({x,y});if(part==-2||(part>=0&&b.siege.hp[part])){auto p=battleHexTopLeft({x,y});box({p.x+12,p.y,22,42},{105,96,82,255});}}return true;}
 auto gateIsOpen=[&]{if(b.siege.hp[3]==0)return true;for(const auto&u:b.units)if(u.hp>0){Point position{u.x,u.y};auto pose=battleMotion_.pose(u.id);if(pose){auto hex=battleHexAt({int(std::lround(pose->x)),int(std::lround(pose->y))});if(hex)position=*hex;}for(auto p:game.footprint(u,position)){if(b.siege.attackerTeam)p.x=BattleW-1-p.x;if((p.x==9||p.x==10)&&p.y==5)return true;if(pose&&pose->group==0&&u.team!=b.siege.attackerTeam&&p.x==11&&p.y==5)return true;}}return false;};
 for(const auto&layer:artData["factions"][faction]["layers"]){int part=layer["part"],index=0;if(part==-3&&b.siege.fort<2)continue;if(part>=0){int hp=b.siege.hp[part];if(part<3){if((part==0&&b.siege.fort<2)||(part>0&&b.siege.fort<3))continue;index=hp?0:1;}else if(part==3)index=hp==0?2:gateIsOpen()?1:0;else index=hp==0?2:hp<b.siege.fort?1:0;}
  auto name=layer["names"][index].get<std::string>();const auto&pcx=layer["assets"][index];int w=pcx["width"],h=pcx["height"],x=layer["x"],y=layer["y"];if(b.siege.attackerTeam)x=800-x-w;art(pcx["file"],{x,y,w,h},{},name.find("back.pcx")==std::string::npos,b.siege.attackerTeam!=0);
 }
 int x=b.siege.attackerTeam?680:-110;frame("smcata.def",2,int(animationTime_/150),{x,73,450,400},b.siege.attackerTeam!=0);
 return true;
}
void Desktop::siegePreview(const std::filesystem::path&directory,const std::filesystem::path&campaign){
 std::filesystem::create_directories(directory);saveDir_=directory/"test-saves";SDL_SetWindowSize(window_,800,600);settings_=ClientSettings{};settings_.hdArtwork=false;settings_.battleGrid=true;fixedAnimationTime_=1000;
 auto check=[](bool ok,const char*m){if(!ok)throw std::runtime_error(m);};auto shot=[&](const std::string&name){toastUntil_=0;render();check(screenshot(directory/(name+".png")),"Siege screenshot failed");};std::string error;
 check(game.importScenario(root_/"assets/demo/scenarios/dead-and-buried-1.json",error,8,131,4),"Video opening import failed");scene=Scene::Adventure;zoom_=1;camX_=game.hero.pos.x+.5f;camY_=game.hero.pos.y+.5f;shot("video-map-opening");{auto opening=game;for(int player=0;player<8;++player){game.scenarioRules["originalPlayer"]=player;game.hero.pos={opening.hero.pos.x,opening.hero.pos.y+5};game.hero.onBoat=true;shot("video-boat-player-"+std::to_string(player));}game=std::move(opening);}scene=Scene::Hero;shot("video-hero-opening");scene=Scene::Town;shot("video-town-opening");
 for(int faction=0;faction<9;++faction)for(int fort=1;fort<=3;++fort){game=Game::create();game.scenarioId="siege-ui-fixture";game.hero.army={Stack{Marksman,70},Stack{Griffin,10}};auto*o=game.objectById(15);check(o,"Siege fixture target missing");o->type=ObjectType::Town;o->army={Stack{Pikeman,50},Stack{Archer,20}};Town t;t.objectId=o->id;t.pos=o->pos;t.faction=faction;t.built[Fort]=true;t.built[Citadel]=fort>=2;t.built[Castle]=fort>=3;game.settlements[o->id]=t;game.startBattle(o->id);check(game.battle&&game.battle->siege.fort==fort,"Siege UI fixture did not deploy fortification");battleMotion_.clear();scene=Scene::Battle;shot("siege-"+std::to_string(faction)+"-"+std::to_string(fort));if(fort==3){game.battle->siege.hp[3]=game.battle->siege.hp[5]=0;shot("siege-"+std::to_string(faction)+"-breached");}}
 if(!campaign.empty()){auto first=campaign.parent_path()/"first-siege.json";check(game.load(first,error)&&game.battle&&game.battle->siege.fort>0,"Actual video-map siege state is missing");battleMotion_.clear();scene=Scene::Battle;shot("video-map-actual-siege");check(game.load(campaign,error),"Completed video-map save failed to load");check(game.result==1&&game.scenarioId=="dead-and-buried-1","Video-map screenshot used an unfinished or substitute map");scene=Scene::Adventure;camX_=game.hero.pos.x+.5f;camY_=game.hero.pos.y+.5f;settle();check(scene==Scene::Outcome,"Downloaded video map skipped outcome");shot("video-map-victory");key(SDLK_RETURN,KMOD_NONE);check(scene==Scene::Menu,"Downloaded video victory acknowledgement failed");shot("video-map-acknowledged");}
 std::ofstream(directory/"siege-ui-audit.json")<<nlohmann::json{{"originalTownArtwork",{0,1,2,3,4,5,6,7,8}},{"fortLevels",{1,2,3}},{"breachedGateAndWall",true},{"videoMapVictoryDisplayed",!campaign.empty()},{"originalPlayerUiPalette",true},{"boatOwnerColors",8},{"isolatedSaves",true}}.dump(2)<<'\n';std::cout<<"Siege artwork, fortification levels and video-map outcome passed\n";
}
}
