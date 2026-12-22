#define wWinMain appMain
#include "../../windows/src/main.cpp"
#undef wWinMain
#include <cstdio>
using namespace Gdiplus;
static int png(CLSID* id){ UINT n=0,s=0; GetImageEncodersSize(&n,&s); auto* c=(ImageCodecInfo*)malloc(s); GetImageEncoders(n,s,c); for(UINT i=0;i<n;i++) if(!wcscmp(c[i].MimeType,L"image/png")){*id=c[i].Clsid;return 1;} return 0; }
int main(int argc,char** argv){ GdiplusStartupInput in; ULONG_PTR tk; GdiplusStartup(&tk,&in,nullptr); CLSID id; png(&id);
 for(int x=0;x<2;x++){ AppState* app=new AppState; app->settings.showControls=true; app->input.totalKeystrokesToday=3286; app->physics.totalPetSessions=12; app->input.isRawInputRegistered=x==0; app->settings.coatTheme=CatCoatTheme::ClassicBlack; app->settings.eyeTheme=EyeColorTheme::NeonChartreuse; app->settings.showMouseBadges=true;
  const ui::Theme& t=x?ui::everyday():ui::christmas(); app->physics.outfit=x?season::Outfit::None:season::Outfit::SantaHat;
  const float S=argc>1?(float)atof(argv[1]):1.5f; const float U=S/1.5f; Bitmap bm((int)(1150*S),(int)(960*S),PixelFormat32bppPARGB); Graphics g(&bm); g.Clear(x?Color(255,0xBF,0xC4,0xBC):Color(255,0xB4,0xC3,0xC6));
  HMENU m=buildMenu(*app); catmenu::Panel p; p.load(m,true,t);
  auto st=g.Save(); catmenu::Popup::prepare(g,S,40); p.draw(g,t,(int)p.items.size()-6,-1,(int)p.items.size()-7); g.Restore(st);
  int k=0; for(auto& i:p.items) if(i.sub){ catmenu::Panel q; q.load(i.sub,false,t); st=g.Save(); catmenu::Popup::prepare(g,S,0); g.TranslateTransform(k<1?350:k<2?350:k==2?655:655, k==0?30:k==1?560:k==2?30:480); q.draw(g,t,k==1?2:-1,-1,-1); g.Restore(st); k++; }
  st=g.Save(); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit); g.TranslateTransform(-10*S,540*S); g.ScaleTransform(S,S);
  FloatingKeycap a{}; a.label=L"W"; a.position={262,170}; a.lifetime=1; a.age=.3f; app->physics.floatingKeycaps.push_back(a); a.label=L"S"; a.position={225,215}; app->physics.floatingKeycaps.push_back(a); a.label=L"A"; a.position={292,215}; app->physics.floatingKeycaps.push_back(a); a.label=L"左键"; a.mouse=true; a.position={60,215}; app->physics.floatingKeycaps.push_back(a);
  CatRenderer::draw(g,app->physics,app->settings,false); CatRenderer::drawControls(g,app->physics,app->settings,PetControl::Sleep,PetControl::None,true); g.Restore(st);
  wchar_t out[64]; swprintf(out,64,L"%ls-%hs.png",x?L"base":L"xmas",argc>1?argv[1]:"1.5"); bm.Save(out,&id,nullptr); printf("%f\n",p.height); }
 fflush(stdout); ExitProcess(0); }
