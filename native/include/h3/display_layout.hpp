#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace h3 {
inline constexpr int TabletBattleWidth=956,TabletBattleHeight=692;
// Adventure view uses window points as layout units, while Retina only changes
// the pixel density. Small windows retain the classic minimum canvas.
inline std::array<int,2> logicalCanvasSize(int width,int height,bool expandMap,bool tabletBattle=false){
 const int minimumWidth=tabletBattle?TabletBattleWidth:800;
 const int minimumHeight=tabletBattle?TabletBattleHeight:600;
 if(!expandMap&&!tabletBattle)return {minimumWidth,minimumHeight};
 const double scale=std::min({1.,width/double(minimumWidth),height/double(minimumHeight)});
 if(scale<=0)return {minimumWidth,minimumHeight};
 return {std::max(minimumWidth,int(std::floor(width/scale+.00001))),
         std::max(minimumHeight,int(std::floor(height/scale+.00001)))};
}
struct DisplayLayout {
 int width=800,height=600,pixelWidth=800,pixelHeight=600,pixelX=0,pixelY=0;
 double pointScale=1,pixelScale=1,pointX=0,pointY=0;
};
inline DisplayLayout displayLayout(int windowWidth,int windowHeight,int outputWidth,int outputHeight,bool expandMap,bool inset=false,bool tabletBattle=false){
 auto size=logicalCanvasSize(windowWidth,windowHeight,expandMap,tabletBattle);DisplayLayout out;out.width=size[0];out.height=size[1];
 const double frameScale=inset?.92:1.;
 out.pointScale=frameScale*std::min(windowWidth/double(out.width),windowHeight/double(out.height));
 out.pixelScale=frameScale*std::min(outputWidth/double(out.width),outputHeight/double(out.height));
 out.pointX=(windowWidth-out.width*out.pointScale)/2;out.pointY=(windowHeight-out.height*out.pointScale)/2;
 out.pixelWidth=int(std::lround(out.width*out.pixelScale));out.pixelHeight=int(std::lround(out.height*out.pixelScale));
 out.pixelX=(outputWidth-out.pixelWidth)/2;out.pixelY=(outputHeight-out.pixelHeight)/2;return out;
}
}
