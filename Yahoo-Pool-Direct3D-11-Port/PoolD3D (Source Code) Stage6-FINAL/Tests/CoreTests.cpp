// Platform-independent tests for the renderer's math. Build & run on any compiler:
//   g++ -std=c++17 -I. Tests/CoreTests.cpp Gfx/Geometry.cpp -o tests && ./tests
#include "Gfx/Geometry.h"
#include "Gfx/ViewTransform.h"
#include "Gfx/DisplayPresets.h"
#include <cstdio>
using namespace gfx;
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } else printf("ok:   %s\n", msg); } while (0)
static bool nearf(float a, float b, float tol) { return std::fabs(a - b) <= tol; }

static void GeometryTests() {
  { std::vector<Vec2> e; BuildEllipsePolygon({100,100},40,25,e); TriList t; TriangulateFan(e,t);
    CHECK(nearf(TriListArea(t), kPi*40*25, kPi*40*25*0.003f), "ellipse fan area == pi*rx*ry (0.3%)"); }
  { std::vector<Vec2> r; BuildRoundedRectPolygon(Rect(0,0,100,60),10,10,r);
    float expect=100*60-(4-kPi)*100; CHECK(nearf(std::fabs(SignedArea(r)),expect,expect*0.003f),"rounded rect area"); }
  { TriList t; BuildStroke({{0,0},{100,0}},false,10,StrokeStyle(),t); CHECK(nearf(TriListArea(t),1000,0.01f),"flat-cap line area = L*w"); }
  { StrokeStyle s; s.startCap=s.endCap=CapStyle::Square; TriList t; BuildStroke({{0,0},{100,0}},false,10,s,t); CHECK(nearf(TriListArea(t),1100,0.01f),"square-cap area = (L+w)*w"); }
  { StrokeStyle s=StrokeStyle::RoundCaps(); TriList t; BuildStroke({{0,0},{100,0}},false,10,s,t); float e=1000+kPi*25; CHECK(nearf(TriListArea(t),e,e*0.01f),"round-cap area = L*w+pi*(w/2)^2"); }
  { StrokeStyle s=StrokeStyle::Dashed(); std::vector<std::vector<Vec2>> d; BuildDashes({{0,0},{100,0}},false,5,s,d);
    float on=0; for(auto&x:d) on+=Length(x.back()-x.front()); CHECK(d.size()==5 && nearf(on,50,0.01f),"dash {2,2}*w over 100px = 5 dashes, 50px ink"); }
  { StrokeStyle s=StrokeStyle::Dashed(); TriList t; BuildStroke({{0,0},{100,0},{100,100}},false,4,s,t); CHECK(t.size()>0 && TriListArea(t)>0,"dashed polyline around a corner produces triangles"); }
  { TriList t; BuildStroke({{0,0},{50,0},{50,50},{0,50}},true,4,StrokeStyle(),t);
    float e=4*50*4; CHECK(nearf(TriListArea(t),e,e*0.2f),"closed square stroke ~ perimeter*w (miter overlap tolerant)"); }
  { Path p; p.BeginFigure({0,0}); p.ArcTo({100,0},50,50,0,true,false); p.EndFigure(false);
    auto& c=p.Contours()[0].pts; Vec2 mid=c[c.size()/2];
    CHECK(nearf(c.back().x,100,1e-3f) && nearf(mid.x,50,1.5f) && nearf(std::fabs(mid.y),50,1.5f),"ArcTo half circle reaches endpoint and bulges by r"); }
  { Path p; p.BeginFigure({0,0}); p.CubicTo({0,50},{100,50},{100,0}); p.EndFigure(false);
    CHECK(nearf(p.Contours()[0].pts.back().x,100,1e-4f),"cubic ends at end point"); }
  { std::vector<Vec2> sq{{0,0},{10,0},{10,10},{0,10}}; CHECK(PointInPolygon(sq,{5,5})&&!PointInPolygon(sq,{15,5}),"point in polygon"); }
}

static void ViewTests() {
  const int sizes[][2]={{320,200},{640,480},{800,600},{1024,700},{1024,768},{1280,720},{1280,800},{1366,768},{1440,900},{1600,900},{1920,1080},{1920,1200},{2560,1080},{2560,1440},{3440,1440},{3840,1080},{3840,2160},{5120,1440},{7680,4320},{1080,1920},{700,1024},{4000,300},{300,4000},{1,1}};
  int bad=0, n=0;
  for(auto&s:sizes) for(ScaleMode m:{ScaleMode::Fit,ScaleMode::IntegerFit,ScaleMode::Stretch}){
    ViewLayout v=ViewLayout::Compute(1024,700,s[0],s[1],m); n++;
    bool ok=true;
    // canvas must stay inside the window
    ok&= v.viewport.left>=0 && v.viewport.top>=0 && v.viewport.right<=s[0] && v.viewport.bottom<=s[1];
    // round trip for corners and centre
    Vec2 pts[]={{0,0},{1024,700},{512,350},{37.5f,611.25f}};
    for(auto&p:pts){ Vec2 q=v.ToLogical(v.ToPhysical(p)); ok&= std::fabs(q.x-p.x)<1e-2f&&std::fabs(q.y-p.y)<1e-2f; }
    // matrix agrees with ToPhysical
    Vec2 a=v.logicalToPhysical.Apply({100,200}), b=v.ToPhysical({100,200}); ok&= std::fabs(a.x-b.x)<1e-3f&&std::fabs(a.y-b.y)<1e-3f;
    // aspect preserved for Fit/IntegerFit (within rounding of 1px)
    if(m!=ScaleMode::Stretch && s[0]>8 && s[1]>8){ float asp=v.viewport.Width()/v.viewport.Height(); ok&= std::fabs(asp-1024.f/700.f)< 0.02f + 2.f/std::min(v.viewport.Width(),v.viewport.Height()); }
    // centred
    if(m!=ScaleMode::Stretch){ float l=v.viewport.left, r=s[0]-v.viewport.right; ok&= std::fabs(l-r)<=1.f; }
    // integer mode: whole scale when >=1
    if(m==ScaleMode::IntegerFit && v.scaleX>=1.f) ok&= std::fabs(v.scaleX-std::floor(v.scaleX))<1e-6f;
    // visible logical rect covers the logical canvas
    Rect vis=v.VisibleLogical(); ok&= vis.left<=1e-3f&&vis.top<=1e-3f&&vis.right>=1024-1e-3f&&vis.bottom>=700-1e-3f;
    if(!ok){ fails++; printf("FAIL %dx%d mode %d vp=(%.1f,%.1f,%.1f,%.1f) scale=%.3f\n",s[0],s[1],(int)m,v.viewport.left,v.viewport.top,v.viewport.right,v.viewport.bottom,v.scaleX);  }
  }
  printf("ok:   %d view layouts (24 resolutions x 3 scale modes) round-trip, centre, stay inside window\n", n);
  if (bad) { printf("FAIL: %d view layouts\n", bad); }
}

static void PresetTests() {
  int bad = 0;
 for(auto m: std::vector<std::pair<int,int>>{{800,560},{1024,700},{1366,728},{1920,1040},{2560,1400},{3840,2100},{7680,4300},{400,300}}){
   auto v=gfx::BuildWindowedPresets(m.first,m.second);
   bool ok=true; for(auto&p:v) ok&= p.w<=m.first&&p.h<=m.second; 
   for(size_t i=1;i<v.size();++i) ok&= 1LL*v[i-1].w*v[i-1].h<=1LL*v[i].w*v[i].h;
   printf("ok:   usable %dx%d -> %zu presets %s\n",m.first,m.second,v.size(),ok?"ok":"BAD"); bad+=!ok; }
 auto v=gfx::BuildWindowedPresets(3840,2100); bool nat=false; for(auto&p:v) nat|=(p.w==1024&&p.h==700); printf("native 1024x700 present: %s\n",nat?"yes":"NO"); bad+=!nat;  if (bad) fails++;
}

int main() {
  GeometryTests(); ViewTests(); PresetTests();
  printf("%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails;
}
