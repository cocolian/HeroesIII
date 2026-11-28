#include "h3/renderer.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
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
constexpr int SavesPerPage=6;
constexpr SDL_Color SaveGold{243,222,177,255};
constexpr SDL_Color SaveMuted{188,185,178,255};
constexpr SDL_Color PanelEdge{133,106,76,255};
constexpr SDL_Color BrassInk{48,32,20,255};
constexpr const char* ShadowBackdrop="assets/demo/ui/sod-mainmenu.png";
bool safeSaveName(const std::string& name){
 return name.size()<=90&&name.find_first_not_of(' ')!=std::string::npos&&name!="."&&name!=".."&&
        std::none_of(name.begin(),name.end(),[](unsigned char c){return c<32||c==127||c=='/'||c=='\\'||c==':';});
}
std::string saveDate(std::filesystem::file_time_type modified){
 if(modified==std::filesystem::file_time_type::min())return {};
 using namespace std::chrono;
 const auto systemTime=time_point_cast<system_clock::duration>(modified-std::filesystem::file_time_type::clock::now()+system_clock::now());
 const auto seconds=system_clock::to_time_t(systemTime);
 std::tm local{};
 char date[32]{};
 if(localtime_r(&seconds,&local))std::strftime(date,sizeof(date),"%Y-%m-%d %H:%M",&local);
 return date;
}
}
bool Desktop::insetFrontEnd()const{
 return tabletFrontEnd_&&(scene==Scene::Menu||scene==Scene::Loading||scene==Scene::Scenario||scene==Scene::Maps);
}
void Desktop::uiSurface(SDL_Rect bounds,UiMaterial material){
 constexpr int Size=128;
 constexpr SDL_Color bases[]={{73,48,32,255},{29,42,76,255},{23,28,43,255},{86,43,36,255},{215,187,125,255}};
 constexpr const char* keys[]={"#chrome.leather","#chrome.indigo","#chrome.recess","#chrome.garnet","#chrome.brass"};
 const int index=int(material);
 const auto base=bases[index];
 auto found=images_.find(keys[index]);
 if(found==images_.end()){
  auto* texture=SDL_CreateTexture(renderer_,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,Size,Size);
  if(texture){
   std::array<Uint8,Size*Size*4> pixels;
   auto grain=[](uint32_t x,uint32_t y){
    uint32_t n=x*374761393u+y*668265263u;
    n=(n^(n>>13))*1274126177u;
    return int((n^(n>>16))&15u)-8;
   };
   for(int y=0;y<Size;++y)for(int x=0;x<Size;++x){
    const int gradient=material==UiMaterial::Brass?19-y*29/Size:12-y*20/Size;
    const int fleck=grain(x,y)/3+grain((x+2*y)/3,y/3)/3;
    const int light=gradient+fleck;
    const int offset=(y*Size+x)*4;
    pixels[offset]=Uint8(std::clamp(base.r+light,0,255));
    pixels[offset+1]=Uint8(std::clamp(base.g+light,0,255));
    pixels[offset+2]=Uint8(std::clamp(base.b+light,0,255));
    pixels[offset+3]=255;
   }
   if(SDL_UpdateTexture(texture,nullptr,pixels.data(),Size*4)==0){
    SDL_SetTextureScaleMode(texture,SDL_ScaleModeLinear);
    found=images_.emplace(keys[index],Image{texture,Size,Size}).first;
   }else SDL_DestroyTexture(texture);
  }
 }
 if(found!=images_.end())SDL_RenderCopy(renderer_,found->second.texture,nullptr,&bounds);
 else box(bounds,base);
}
void Desktop::uiFrame(SDL_Rect r,UiMaterial material){
 box({r.x+3,r.y+4,r.w,r.h},{8,6,5,155});
 uiSurface(r,material);
 outline(r,{19,14,12,255});
 outline({r.x+1,r.y+1,r.w-2,r.h-2},{178,139,82,255});
 outline({r.x+3,r.y+3,r.w-6,r.h-6},{110,85,61,255});
 for(const auto corner:{Point{r.x+5,r.y+5},Point{r.x+r.w-8,r.y+5},
                        Point{r.x+5,r.y+r.h-8},Point{r.x+r.w-8,r.y+r.h-8}})
  box({corner.x,corner.y,3,3},{214,174,105,255});
}
void Desktop::uiControlFace(SDL_Rect r,UiMaterial material,bool enabled){
 const int id=int(buttons_.size());
 const bool pressed=enabled&&mouseLeftDown_&&pressedScene_==scene&&pressedButton_==id;
 box(r,{18,14,12,255});
 const SDL_Rect inset{r.x+1,r.y+1,r.w-2,r.h-2};
 uiSurface(inset,enabled?material:UiMaterial::Recess);
 if(pressed)box(inset,{18,12,9,85});
 const SDL_Color top=material==UiMaterial::Brass?SDL_Color{255,226,158,255}:SDL_Color{187,144,88,255};
 outline(inset,!enabled?SDL_Color{93,84,75,255}:focus_==id?SaveGold:top);
 box({r.x+2,r.y+r.h-3,r.w-4,2},{20,14,10,95});
}
void Desktop::uiControl(SDL_Rect r,const std::string& label,std::function<void()> action,UiMaterial material,bool enabled,const std::string& hint){
 uiControlFace(r,material,enabled);
 button(r,label,std::move(action),enabled,true,hint);
 centerText(label,r,r.h>38?15:13,enabled?(material==UiMaterial::Brass?BrassInk:SaveGold):SaveMuted);
}
void Desktop::clearMenuContext(){
 if(menuContext_.texture)SDL_DestroyTexture(menuContext_.texture);
 menuContext_={};
}
void Desktop::rememberMenuContext(){
 clearMenuContext();
 if(scene!=Scene::Menu)menuContext_=copyCanvas();
}
Image Desktop::copyCanvas(){
 if(!canvas_.texture)return {};
 auto* previous=SDL_GetRenderTarget(renderer_);
 auto* snapshot=SDL_CreateTexture(renderer_,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,canvas_.w,canvas_.h);
 if(!snapshot)return {};
 if(SDL_SetRenderTarget(renderer_,snapshot)!=0){SDL_DestroyTexture(snapshot);return {};}
 SDL_RenderSetViewport(renderer_,nullptr);
 SDL_RenderSetClipRect(renderer_,nullptr);
 SDL_RenderSetScale(renderer_,1,1);
 const bool copied=SDL_RenderCopy(renderer_,canvas_.texture,nullptr,nullptr)==0;
 SDL_SetRenderTarget(renderer_,previous);
 if(copied)return {snapshot,canvas_.w,canvas_.h};
 SDL_DestroyTexture(snapshot);
 return {};
}
bool Desktop::drawMenuContext(){return drawSceneContext(menuContext_);}
bool Desktop::drawOptionsBackdrop(){return drawSceneContext(optionsBackdrop_);}
void Desktop::clearOptionsBackdrop(){
 if(optionsBackdrop_.texture)SDL_DestroyTexture(optionsBackdrop_.texture);
 optionsBackdrop_={};
}
bool Desktop::drawSceneContext(const Image& context){
 if(!context.texture)return false;
 const float scale=std::min(800.f/context.w,600.f/context.h);
 const float width=context.w*scale,height=context.h*scale;
 const SDL_FRect target{(800-width)*.5f,(600-height)*.5f,width,height};
 uiSurface({0,0,800,600},UiMaterial::Leather);
 if(SDL_RenderCopyF(renderer_,context.texture,nullptr,&target)!=0)return false;
 box({0,0,800,600},{8,7,6,126});
 frontBackdropDrawn_=true;
 return true;
}
std::string Desktop::frontEndPath(const std::string& filename)const{
 if(filename=="gamselbk"&&tabletFrontEnd_&&std::filesystem::is_regular_file(root_/ShadowBackdrop))return ShadowBackdrop;
 // A personal device build may bundle a few licensed images locally. The
 // public source and ordinary builds keep the previous stand-alone fallback.
 for(const auto* directory:{"LicensedUI/","gog/.reference-ui/complete/"}){
  const auto local=directory+filename+".png";
  if(std::filesystem::is_regular_file(root_/local))return local;
 }
 if(filename=="gamselbk")return ShadowBackdrop;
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
 auto& plate=image(path,false);if(!plate.texture||plate.w<=0||plate.h<=0)return false;
 const float scale=std::min(800.f/plate.w,600.f/plate.h);
 const float w=scale*plate.w,h=scale*plate.h;
 const SDL_FRect inner{(800-w)*.5f,(600-h)*.5f,w,h};
 if(SDL_RenderCopyF(renderer_,plate.texture,nullptr,&inner)!=0)return false;
 frontBackdropDrawn_=true;return true;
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
void Desktop::openMenuLoad(){
 if(scene==Scene::Menu&&(menuView_==MenuView::Load||menuView_==MenuView::LoadMode))return;
 const bool fromMain=scene==Scene::Menu&&menuView_==MenuView::Main;
 menuLoadReturn_=scene;
 marching_=false;
 cancelPointer();
 flushAutosave();
 rememberMenuContext();
 scene=Scene::Menu;
 if(fromMain&&tabletFrontEnd_){menuView_=MenuView::LoadMode;focus_=-1;toastUntil_=0;return;}
 openSaveList();
}
void Desktop::openSaveList(bool fromMode){
 saveEntries_.clear();
 auto addSave=[this](const std::filesystem::path& path,std::string title){
  std::error_code error;
  if(std::filesystem::symlink_status(path,error).type()!=std::filesystem::file_type::regular)return;
  auto modified=std::filesystem::last_write_time(path,error);
  saveEntries_.push_back({path,std::move(title),modified,{}});
 };
 addSave(saveDir_/"manual.json","快速存档");
 addSave(saveDir_/"autosave.json","自动存档");
 auto namedBegin=int(saveEntries_.size());
 std::error_code error;
 for(auto at=std::filesystem::directory_iterator(saveDir_/"named",error);!error&&at!=std::filesystem::directory_iterator{};at.increment(error)){
  auto title=at->path().stem().string();
  if(at->path().extension()==".json"&&safeSaveName(title))addSave(at->path(),std::move(title));
 }
 std::sort(saveEntries_.begin()+namedBegin,saveEntries_.end(),[](const SaveEntry& a,const SaveEntry& b){
  if(a.modified!=b.modified)return a.modified>b.modified;
  return a.title<b.title;
 });
 loadFromMode_=fromMode;
 menuView_=MenuView::Load;
 selectSaveEntry(saveEntries_.empty()?-1:0);
 menuSavePage_=0;
 focus_=-1;
 toastUntil_=0;
}
void Desktop::closeMenuLoad(){
 if(menuView_==MenuView::Save){SDL_StopTextInput();saveComposition_.clear();}
 scene=menuLoadReturn_;
 menuView_=menuView_==MenuView::Load&&loadFromMode_?MenuView::LoadMode:MenuView::Main;
 clearMenuContext();
 focus_=-1;
 toastUntil_=0;
}
void Desktop::selectSaveEntry(int index){
 menuSaveChoice_=index;
 if(index<0||index>=int(saveEntries_.size()))return;
 auto& entry=saveEntries_[index];
 if(entry.summaryRead)return;
 entry.summaryRead=true;
 std::ifstream file(entry.path,std::ios::binary);
 if(!file)return;
 const auto summary=nlohmann::json::parse(file,[](int depth,auto event,const auto& value){
  return depth!=1||event!=nlohmann::json::parse_event_t::key||value=="scenarioName"||value=="day"||value=="format";
 },false);
 if(!summary.is_object()||!summary.contains("format")||summary["format"]!="heroes3-native")return;
 const auto name=summary.find("scenarioName");
 if(name!=summary.end()&&name->is_string())entry.scenario=name->get<std::string>();
 if(entry.scenario.empty())entry.scenario="边境练习图";
 const auto day=summary.find("day");
 if(day!=summary.end()&&day->is_number_integer())entry.day=day->get<int>();
}
void Desktop::loadSelectedSave(){
 if(menuSaveChoice_<0||menuSaveChoice_>=int(saveEntries_.size()))return;
 const auto& entry=saveEntries_[menuSaveChoice_];
 loadSave(entry.path,entry.title);
}
void Desktop::saveControl(SDL_Rect bounds,const char* label,SaveIcon icon,std::function<void()> action,bool enabled,const std::string& hint,UiMaterial material){
 const bool pressed=enabled&&mouseLeftDown_&&pressedScene_==scene&&pressedButton_==int(buttons_.size());
 const SDL_Color ink=enabled?(material==UiMaterial::Brass?BrassInk:SaveGold):SaveMuted;
 uiControlFace(bounds,material,enabled);
 button(bounds,label,std::move(action),enabled,true,hint);
 const int fontSize=bounds.h>=52&&bounds.w>=180?19:13;
 int labelPixels=0;
 if(*label)TTF_SizeUTF8(font(fontSize),label,&labelPixels,nullptr);
 const int labelWidth=int(std::lround(labelPixels/pixelScale_));
 const int x=bounds.x+(bounds.w-(*label?labelWidth+19:13))/2;
 const int y=bounds.y+(bounds.h-12)/2+(pressed?1:0);
 switch(icon){
  case SaveIcon::Folder:
   box({x+1,y+1,6,3},ink);
   outline({x,y+3,13,9},ink);
   box({x+2,y+5,9,1},ink);
   break;
  case SaveIcon::Disk:
   outline({x,y,13,12},ink);
   box({x+3,y+1,6,3},ink);
   outline({x+3,y+7,7,5},ink);
   break;
  case SaveIcon::Back:
   SDL_SetRenderDrawColor(renderer_,ink.r,ink.g,ink.b,ink.a);
   SDL_RenderDrawLine(renderer_,x+2,y+6,x+11,y+6);
   SDL_RenderDrawLine(renderer_,x+2,y+6,x+6,y+2);
   SDL_RenderDrawLine(renderer_,x+2,y+6,x+6,y+10);
   break;
  case SaveIcon::Map:
   outline({x,y+1,13,11},ink);
   box({x+4,y+2,1,9},ink);
   box({x+8,y+2,1,9},ink);
   box({x+9,y+5,3,2},ink);
   break;
  case SaveIcon::Trophy:
   outline({x+2,y+1,9,6},ink);
   box({x,y+2,2,3},ink);
   box({x+11,y+2,2,3},ink);
   box({x+6,y+7,1,4},ink);
   box({x+3,y+11,7,1},ink);
   break;
  case SaveIcon::Info:
   outline({x+1,y,11,12},ink);
   box({x+6,y+3,1,1},ink);
   box({x+6,y+5,1,5},ink);
   break;
  case SaveIcon::Exit:
   outline({x,y,8,12},ink);
   box({x+5,y+5,8,2},ink);
   box({x+10,y+3,2,6},ink);
   break;
 }
 if(*label)centerText(label,{x+19,bounds.y+(pressed?1:0),labelWidth,bounds.h},fontSize,ink);
}
void Desktop::menuLoad(){
 uiFrame({62,58,696,496},UiMaterial::Indigo);
 uiSurface({69,65,682,44},UiMaterial::Recess);
 text("读取进度",84,73,23,SaveGold);
 rightText(std::to_string(saveEntries_.size())+" 个本地存档",{565,66,169,38},13,SaveMuted);
 box({69,109,682,1},PanelEdge);
 constexpr SDL_Rect details{84,126,288,351};
 uiSurface(details,UiMaterial::Recess);
 outline(details,{109,118,153,255});
 if(menuSaveChoice_>=0){
  const auto& entry=saveEntries_[menuSaveChoice_];
  const SDL_Rect selectedTitle{102,146,251,62};
  SDL_RenderSetClipRect(renderer_,&selectedTitle);
  text(entry.title,102,146,21,SaveGold,251);
  SDL_RenderSetClipRect(renderer_,nullptr);
  box({102,214,251,1},{100,109,140,255});
  if(!entry.scenario.empty()){
   text("场景",102,229,12,SaveMuted);
   text(entry.scenario,102,251,17,SaveGold,251);
  }
  if(entry.day>0)text("第 "+std::to_string(entry.day)+" 天",102,310,15,SaveGold);
  text("保存时间",102,366,13,SaveMuted);
  text(saveDate(entry.modified),102,388,14,SaveGold);
 }
 const int first=menuSavePage_*SavesPerPage;
 const int limit=std::min(int(saveEntries_.size()),first+SavesPerPage);
 for(int slot=first;slot<first+SavesPerPage;++slot){
  const SDL_Rect row{393,126+(slot-first)*53,340,48};
  if(slot>=limit){
   box(row,slot%2?SDL_Color{29,39,64,255}:SDL_Color{25,33,55,255});
   box({row.x,row.y+row.h-1,row.w,1},{74,84,117,255});
   continue;
  }
  const auto& entry=saveEntries_[slot];
  const bool selected=menuSaveChoice_==slot;
  box(row,selected?SDL_Color{58,77,109,255}:SDL_Color{34,45,74,255});
  outline(row,selected?SaveGold:SDL_Color{74,84,117,255});
  if(selected)box({row.x+1,row.y+1,3,row.h-2},{217,181,112,255});
  const SDL_Rect rowText{row.x+11,row.y+4,row.w-22,row.h-8};
  SDL_RenderSetClipRect(renderer_,&rowText);
  text(entry.title,row.x+12,row.y+6,15,SaveGold);
  text(saveDate(entry.modified),row.x+12,row.y+24,10,SaveMuted);
  SDL_RenderSetClipRect(renderer_,nullptr);
  button(row,"",[this,slot]{selectSaveEntry(slot);},true,true,entry.title);
 }
 if(saveEntries_.empty())centerText("暂无本地存档",{393,126,340,290},17,SaveMuted);
 const int pages=(int(saveEntries_.size())+SavesPerPage-1)/SavesPerPage;
 if(pages>1){
  uiControl({416,453,70,32},"上一页",[this]{--menuSavePage_;},UiMaterial::Indigo,menuSavePage_>0);
  centerText(std::to_string(menuSavePage_+1)+" / "+std::to_string(pages),{492,453,137,32},13,SaveGold);
  uiControl({636,453,70,32},"下一页",[this]{++menuSavePage_;},UiMaterial::Indigo,menuSavePage_+1<pages);
 }
 saveControl({419,500,112,44},"返回",SaveIcon::Back,[this]{closeMenuLoad();},true,"取消读档，返回上一界面（Esc）",UiMaterial::Indigo);
 saveControl({620,500,113,44},"读取",SaveIcon::Folder,[this]{loadSelectedSave();},menuSaveChoice_>=0,"读取选中的存档（Enter）",UiMaterial::Brass);
}
void Desktop::openMenuSave(){
 if(!sessionActive_){say("请先开始或读入一局游戏。");return;}
 menuLoadReturn_=scene;
 marching_=false;
 cancelPointer();
 rememberMenuContext();
 scene=Scene::Menu;
 menuView_=MenuView::Save;
 saveName_="";
 saveComposition_.clear();
 saveOverwrite_=false;
 focus_=-1;
 toastUntil_=0;
}
void Desktop::insertSaveText(const std::string& characters){
 auto next=saveName_+characters;
 if(safeSaveName(next)){saveName_=std::move(next);saveOverwrite_=false;}
 saveComposition_.clear();
}
void Desktop::saveNamed(){
 if(!safeSaveName(saveName_)){say("请填写有效的存档名称。");return;}
 const auto path=saveDir_/"named"/(saveName_+".json");
 std::error_code error;
 const auto type=std::filesystem::symlink_status(path,error).type();
 if(type==std::filesystem::file_type::regular&&!saveOverwrite_){
  SDL_StopTextInput();
  saveOverwrite_=true;
  return;
 }
 if(type!=std::filesystem::file_type::not_found&&type!=std::filesystem::file_type::regular){say("无法写入此存档。");return;}
 std::string problem;
 if(!game.save(path,problem)){say("保存失败："+problem);return;}
 closeMenuLoad();
 say("已保存「"+saveName_+"」。");
}
void Desktop::menuSave(){
 const SDL_Rect field{204,134,315,42};
 uiFrame({178,53,444,220},UiMaterial::Leather);
 uiSurface({186,61,428,42},UiMaterial::Garnet);
 box({181,103,438,1},PanelEdge);
 text("保存进度",204,66,22,SaveGold);
 text("存档名称",204,113,13);
 box(field,{38,29,24,255});
 outline(field,{191,148,80,255});
 const auto fieldText=saveName_+saveComposition_;
 const auto inputHint=fieldText.empty()?"点按输入名称":fieldText;
 SDL_RenderSetClipRect(renderer_,&field);
 text(inputHint,field.x+10,field.y+12,13);
 SDL_RenderSetClipRect(renderer_,nullptr);
 button(field,"",[this]{saveOverwrite_=false;SDL_StartTextInput();},true,true,"编辑存档名称");
 uiControl({527,134,69,42},"清空",[this]{saveName_.clear();saveComposition_.clear();saveOverwrite_=false;SDL_StartTextInput();},UiMaterial::Leather);
 if(saveOverwrite_)text("已有同名存档。再次确认会覆盖它。",204,187,13);
 saveControl({204,215,122,38},"取消",SaveIcon::Back,[this]{closeMenuLoad();});
 saveControl({445,215,151,38},saveOverwrite_?"确认覆盖":"保存",SaveIcon::Disk,[this]{saveNamed();},safeSaveName(saveName_),{},UiMaterial::Brass);
}
void Desktop::menu(){
 const auto emblem=[this](SDL_Rect bounds,const char* label,const char* illustration,SaveIcon fallback,std::function<void()> action,const std::string& hint={}){
  auto& painted=image(std::string("assets/demo/ui/folio-menu/")+illustration+".png",false);
  if(!painted.texture){
   saveControl(bounds,label,fallback,std::move(action),true,hint);
   return;
  }

  const int index=int(buttons_.size());
  buttons_.push_back({bounds,std::move(action),true,{},hint.empty()?label:hint});
  const bool highlighted=buttons_.back().contains({mouseX_,mouseY_})||focus_==index;
  const bool pressed=highlighted&&mouseLeftDown_&&pressedScene_==scene&&pressedButton_==index;
  const int offset=pressed?2:0;
  const double scale=std::min(72./painted.w,double(bounds.h)/painted.h);
  const int width=std::max(1,int(std::lround(painted.w*scale)));
  const int height=std::max(1,int(std::lround(painted.h*scale)));
  const SDL_Rect artBounds{bounds.x+(72-width)/2,bounds.y+(bounds.h-height)/2+offset,width,height};
  SDL_SetTextureScaleMode(painted.texture,SDL_ScaleModeLinear);
  const Uint8 tint=pressed?211:highlighted?255:242;
  SDL_SetTextureColorMod(painted.texture,tint,tint,tint);
  SDL_RenderCopy(renderer_,painted.texture,nullptr,&artBounds);
  SDL_SetTextureColorMod(painted.texture,255,255,255);

  constexpr int labelSize=20;
  const int x=bounds.x+82;
  const int y=bounds.y+(bounds.h-int(std::lround(TTF_FontHeight(font(labelSize))/pixelScale_)))/2+offset;
  text(label,x+1,y+2,labelSize,{11,12,13,255});
  text(label,x-1,y+1,labelSize,{11,12,13,255});
  text(label,x,y,labelSize,highlighted?SDL_Color{255,240,200,255}:SaveGold);

  const SDL_Color edge=highlighted?SDL_Color{229,185,107,255}:SDL_Color{170,134,78,205};
  const int ruleY=bounds.y+bounds.h/2+16+offset;
  const int ruleWidth=bounds.w-92;
  box({x+4,ruleY,ruleWidth-4,1},edge);
  box({x,ruleY-1,3,3},edge);
 };
 const bool modal=menuView_==MenuView::Load||menuView_==MenuView::Save||menuView_==MenuView::ConfirmQuit;
 if(!modal||!drawMenuContext())frontEndBackdrop("gamselbk");
 if(menuView_==MenuView::Save){menuSave();return;}
 if(menuView_==MenuView::LoadMode||menuView_==MenuView::NewGame){
  const bool load=menuView_==MenuView::LoadMode;
  const char* title=load?"读取进度":"新游戏";
  centerText(title,{542,172,210,47},28,{13,16,17,255});
  centerText(title,{541,170,210,47},28,SaveGold);
  box({579,220,132,1},{162,124,74,212});
  box({643,218,4,5},SaveGold);
  emblem({536,256,214,56},load?"单人存档":"单人场景",load?"load":"single",load?SaveIcon::Folder:SaveIcon::Map,[this,load]{
   if(load)openSaveList(true);
   else{
    mapsFromMenu_=true;mapsAdvanced_=false;scene=Scene::Maps;
    mapPage_=selectedMap_/6;focus_=-1;
   }
  });
  emblem({536,348,214,50},"返回主菜单","back",SaveIcon::Back,[this,load]{
   if(load)closeMenuLoad();else{menuView_=MenuView::Main;focus_=-1;}
  });
  return;
 }
 if(menuView_==MenuView::ConfirmQuit){
  uiFrame({180,206,440,194},UiMaterial::Leather);
  uiSurface({189,215,422,44},UiMaterial::Garnet);
  centerText("退出游戏？",{198,212,404,45},23,SaveGold);
  centerText("当前进度将写入自动存档。",{198,273,404,32},15);
  saveControl({215,325,164,48},"取消",SaveIcon::Back,[this]{cancelQuit();});
  saveControl({421,325,164,48},"保存并退出",SaveIcon::Exit,[this]{finishQuit();},true,{},UiMaterial::Brass);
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
 if(tabletFrontEnd_){
  emblem({560,58,188,62},"新游戏","new",SaveIcon::Map,[this]{openNewGame();},"选择单人场景（N）");
  emblem({560,158,188,62},"读取进度","load",SaveIcon::Folder,[this]{openMenuLoad();},"读取本地存档（L）");
  emblem({560,258,188,62},"最高得分","scores",SaveIcon::Trophy,[this]{menuView_=MenuView::Scores;focus_=-1;},"查看练习地图成绩（H）");
  emblem({560,358,188,62},"制作组","credits",SaveIcon::Info,[this]{menuView_=MenuView::Credits;focus_=-1;},"查看游戏制作信息（C）");
  emblem({560,458,188,62},"退出游戏","exit",SaveIcon::Exit,[this]{requestQuit();},"关闭游戏（Q）");
  return;
 }
 menuButton(Items[0].rect,Items[0].asset,[this]{openNewGame();});
 menuButton(Items[1].rect,Items[1].asset,[this]{openMenuLoad();});
 menuButton(Items[2].rect,Items[2].asset,[this]{menuView_=MenuView::Scores;focus_=-1;});
 menuButton(Items[3].rect,Items[3].asset,[this]{menuView_=MenuView::Credits;focus_=-1;});
 menuButton(Items[4].rect,Items[4].asset,[this]{requestQuit();});
}
void Desktop::requestQuit(){
 if(!tabletFrontEnd_||!sessionActive_){finishQuit();return;}
 if(scene==Scene::Menu&&menuView_==MenuView::ConfirmQuit)return;
 marching_=false;cancelPointer();
 if(scene!=Scene::Menu)rememberMenuContext();
 if(scene==Scene::Menu&&menuView_==MenuView::Save)SDL_StopTextInput();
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
 sessionActive_=false;
 clearMenuContext();
 route_.clear();destination_.reset();autoCombat_=false;battleMotion_.clear();
 running_=false;
}
void Desktop::cancelQuit(){
 scene=quitReturn_;menuView_=quitReturnMenu_;focus_=-1;toastUntil_=0;
 if(scene!=Scene::Menu)clearMenuContext();
}
void Desktop::openNewGame(){
 clearMenuContext();
 mapsFromMenu_=mapsAdvanced_=false;
 if(tabletFrontEnd_){scene=Scene::Menu;menuView_=MenuView::NewGame;}
 else scene=Scene::Scenario;
 mapPage_=selectedMap_/6;focus_=-1;
}
void Desktop::menuRenderTests(const std::filesystem::path&directory){
 auto check=[](bool ok,const char*message){if(!ok)throw std::runtime_error(message);};
 const bool tablet=tabletFrontEnd_;tabletFrontEnd_=false;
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
 check(!saveEntries_.empty()&&saveEntries_[0].scenario=="边境练习图"&&saveEntries_[0].day==1,"Save summary did not read saved scenario and day");
 shot("original-load-selector");
 click({595,206},false);render();click({685,530},false);
 check(scene==Scene::Adventure&&game.toJson()==autoSave,"Load selector did not read the selected automatic save");
 scene=Scene::Menu;render();click({640,191},false);render();
 key(SDLK_RETURN,KMOD_NONE);check(scene==Scene::Adventure&&game.toJson()==before,"Load selector did not restore the manual save");
 scene=Scene::Menu;mouseX_=mouseY_=-1000;toastUntil_=0;render();e.type=SDL_MOUSEBUTTONDOWN;e.button.x=600;e.button.y=80;handleNativeEvent(e,true);e.type=SDL_MOUSEBUTTONUP;e.button.x=450;e.button.y=80;handleNativeEvent(e,true);check(scene==Scene::Menu,"Dragging off New Game still activated it");
 mouseX_=mouseY_=-1000;settings_.hdArtwork=true;SDL_SetWindowSize(window_,2560,1920);shot("menu-original-retina");
 SDL_SetWindowSize(window_,1512,982);shot("menu-original-wide");auto layout=displayLayout(1512,982,1512,982,false);check(layout.width==800&&layout.height==600,"Wide menu lost its original aspect ratio");
 SDL_SetWindowSize(window_,800,600);render();key(SDLK_i,KMOD_NONE);check(scene==Scene::Codex,"Codex lost its menu keyboard access");scene=Scene::Menu;render();key(SDLK_h,KMOD_NONE);check(menuView_==MenuView::Scores,"Original H hotkey did not open High Score");key(SDLK_ESCAPE,KMOD_NONE);key(SDLK_c,KMOD_NONE);check(menuView_==MenuView::Credits,"Original C hotkey did not open Credits");key(SDLK_ESCAPE,KMOD_NONE);
 render();click({640,510},false);
 check(!running_&&!sessionActive_,"Desktop Quit did not end the session");running_=true;
 check(game.toJson()==before,"Menu navigation changed game state or RNG");
 tabletFrontEnd_=true;SDL_SetWindowSize(window_,1133,744);
 scene=Scene::Menu;menuView_=MenuView::Main;shot("menu-ipad-framed");
 int outputW=0,outputH=0;SDL_GetRendererOutputSize(renderer_,&outputW,&outputH);
 check(frontComposited_&&frontFrame_.w==outputW&&frontFrame_.h==outputH,
       "iPad menu did not render the frame at the full output size");
 auto* full=IMG_Load((directory/"menu-ipad-framed.png").string().c_str());
 check(full&&full->w==outputW&&full->h==outputH,"Menu capture is not the full iPad frame");
 auto* pixels=SDL_ConvertSurfaceFormat(full,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(full);
 check(pixels!=nullptr,"Cannot verify menu pixels");
 auto matteEdge=[&](int x,int y){
  const auto* p=static_cast<const Uint8*>(pixels->pixels)+y*pixels->pitch+4*x;
  return p[0]>=58&&p[0]<=92&&p[0]>p[1]+12&&p[1]>p[2]+9;
 };
 bool edges=matteEdge(2,outputH/2)&&matteEdge(outputW-3,outputH/2)&&matteEdge(outputW/2,2)&&matteEdge(outputW/2,outputH-3);SDL_FreeSurface(pixels);
 check(edges&&std::abs(canvas_.w*3-canvas_.h*4)<=4,"iPad menu did not retain the 4:3 canvas inside its matte");
 click({600,80},false);check(scene==Scene::Menu&&menuView_==MenuView::NewGame,"iPad New Game did not open the mode chooser");
 shot("menu-ipad-new-game");
 click({630,280},false);check(scene==Scene::Maps&&mapsFromMenu_,"iPad single-player entry did not open the scenario list");
 selectMap(0);render();click({475,560},false);
 check(scene==Scene::Maps&&mapsAdvanced_,"iPad advanced options did not stay in the scenario list");
 key(SDLK_ESCAPE,KMOD_NONE);check(scene==Scene::Maps&&!mapsAdvanced_,"Opening settings did not return to the map list");
 key(SDLK_ESCAPE,KMOD_NONE);
 check(scene==Scene::Menu&&menuView_==MenuView::NewGame&&!mapsFromMenu_,"iPad map list could not return to the mode chooser");
 key(SDLK_ESCAPE,KMOD_NONE);check(menuView_==MenuView::Main,"iPad mode chooser could not return to the main menu");
 render();click({640,191},false);
 check(menuView_==MenuView::LoadMode,"iPad main-menu load skipped the mode chooser");
 shot("menu-ipad-load-mode");click({630,280},false);
 check(menuView_==MenuView::Load,"iPad single-player load did not show the local saves");
 key(SDLK_ESCAPE,KMOD_NONE);
 check(menuView_==MenuView::LoadMode,"iPad load selector did not return to the mode chooser");
 key(SDLK_ESCAPE,KMOD_NONE);
 check(menuView_==MenuView::Main,"iPad load mode did not return to the main menu");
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
  render();click({640,510},false);
  check(!running_&&!sessionActive_&&preserved.load(saveDir_/"autosave.json",error)&&preserved.toJson()==previousSave.toJson(),
        "Cold iPad Quit did not exit directly or overwrote the previous session");
  running_=true;
  sessionActive_=true;scene=Scene::Adventure;openOptions();render();
  click({455,490},false);
  check(running_&&menuView_==MenuView::ConfirmQuit&&game.toJson()==latest,
        "iPad Quit skipped confirmation or changed progress");
  check(menuContext_.texture!=nullptr,"Quit lost the current options screen");
  shot("menu-ipad-quit-confirmation");
  click({290,350},false);
  check(scene==Scene::Options&&sessionActive_&&!menuContext_.texture,"Cancel Quit did not restore System Options");
  render();click({455,490},false);render();
  const auto validSaveDir=saveDir_;saveDir_/="manual.json";
  click({500,350},false);saveDir_=validSaveDir;
  check(running_&&sessionActive_&&menuView_==MenuView::ConfirmQuit&&!toast_.empty(),
        "A failed autosave ended the iPad session");
  render();click({500,350},false);
  check(!running_&&!sessionActive_&&game.toJson()==latest,
        "Confirmed iPad Quit failed to stop the game loop");
  check(preserved.load(saveDir_/"autosave.json",error)&&preserved.toJson()==latest,
        "Confirmed iPad Quit did not save the current state");
  running_=true;sessionActive_=true;game=Game::create();game.startBattle(15);
  check(game.battle.has_value(),"Quit fixture could not create a battle");
  const auto battleSave=game.toJson();
  scene=Scene::Battle;openOptions();render();click({455,490},false);render();click({500,350},false);
  check(!running_&&!sessionActive_&&preserved.load(saveDir_/"autosave.json",error)&&preserved.toJson()==battleSave,
        "Confirmed iPad Quit did not preserve the active battle");
  running_=true;
 }
 tabletFrontEnd_=tablet;mapsAdvanced_=false;
 std::ofstream(directory/"menu-audit.json")<<nlohmann::json{{"entries",{"New Game","Load Game","High Score","Credits","Quit"}},{"originalDEFAssets",true},{"localization","original English demo sprites"},{"normalHoverPressedStates",true},{"nativePressRelease",true},{"transparentCornersExcluded",true},{"dragOffCancels",true},{"loadRestoresProgress",true},{"highScoreAndCreditsCorrectDestinations",true},{"scoresScope","Current practice-run result only; original persistent rankings/scoring remain incomplete"},{"originalCanvasSizes",true},{"retinaScreenshot",{2560,1920}},{"wideWindowPoints",{1512,982}},{"gameStateAndRngUnchanged",true}}.dump(2)<<'\n';
 cancelPointer();menuView_=MenuView::Main;settings_=previous;SDL_SetWindowSize(window_,oldW,oldH);game=Game::create();scene=Scene::Town;fixedAnimationTime_=0;mouseX_=mouseY_=-1;focus_=-1;toastUntil_=0;
}
}
