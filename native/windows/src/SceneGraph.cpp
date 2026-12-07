// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "TextFeatures.h"
#include "SceneGraph.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwctype>
#include <sstream>
#include <string>
namespace iui {
// Not a Windows SDK constant: device was recovered, caller should repaint and retry.
static constexpr HRESULT E_RETRY = MAKE_HRESULT(SEVERITY_ERROR, FACILITY_ITF, 0x0201);
static void DrawShadowRect(ID2D1DeviceContext* d2d,const D2D1_RECT_F& b,float radius,const VisualNodeBase* v);
static void DrawEffectRect(ID2D1DeviceContext* d2d,const D2D1_RECT_F& b,float radius,const VisualNodeBase* v);
SceneGraph::~SceneGraph() {
    m_pathCache.clear();
    m_pathCacheFactory = nullptr;
    ResetPenStyles();
    m_roundStroke.Reset();
    m_dashStroke.Reset();
    m_visuals.clear();
    m_previousBounds.clear();
    m_imageCache.clear();
    m_imageSources.clear();
    m_nativeImageCache.clear();
    m_rgbaSurfaces.clear();
    m_textFormats.clear();
    m_nativeSolidBrush.Reset();
    m_exportTarget.Reset();
    m_exportReadback.Reset();
    m_wic.Reset();
    m_d3d.Shutdown();
    if (m_comInitialized) CoUninitialize();
}
static D2D1_COLOR_F Color(UINT32 c,float opacity=1){return D2D1::ColorF(((c>>16)&255)/255.f,((c>>8)&255)/255.f,(c&255)/255.f,((c>>24)&255)/255.f*opacity);}
static D2D1_MATRIX_3X2_F ToD2D(const MatrixF&m){return D2D1::Matrix3x2F(m.m11,m.m12,m.m21,m.m22,m.offsetX,m.offsetY);}
HRESULT SceneGraph::QueryInterface(REFIID r,void**p){if(!p)return E_POINTER;if(r==IID_IUnknown||r==IID_ISceneGraph){*p=static_cast<ISceneGraph*>(this);AddRef();return S_OK;}*p=nullptr;return E_NOINTERFACE;}ULONG SceneGraph::AddRef(){return AddRefImpl();}ULONG SceneGraph::Release(){return ReleaseImpl();}
HRESULT SceneGraph::Initialize(HWND w){auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(com==S_OK||com==S_FALSE)m_comInitialized=true;else if(com!=RPC_E_CHANGED_MODE&&FAILED(com))return com;auto hr=m_d3d.Initialize(w);if(FAILED(hr))return hr;return CoCreateInstance(CLSID_WICImagingFactory2,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(m_wic.GetAddressOf()));}
HRESULT SceneGraph::Resize(UINT32 w,UINT32 h){auto hr=m_d3d.Resize(w,h);if(FAILED(hr))return hr;std::lock_guard<std::mutex>l(m_mutex);for(auto&v:m_visuals)v->MarkDirty();return S_OK;}
static void SetCommon(ISceneNode*n,float opacity,const MatrixF*m,const RectF*c){if(m)n->SetTransform(m);if(c)n->SetClip(c);else n->SetClip(nullptr);n->SetOpacity(opacity);}
HRESULT SceneGraph::CreateTextVisual(UINT32 i,const RectF*b,LPCWSTR t,LPCWSTR family,float size,UINT32 weight,int italic,UINT32 fg,int wrapping,float opacity,const MatrixF*m,const RectF*c,ISceneNode**o){if(!b||!o)return E_POINTER;ComPtr<TextVisualNode>n;n.Attach(new TextVisualNode(i,*b,t));n->SetFont(family?family:L"Segoe UI",size,weight,italic,fg,wrapping);SetCommon(n.Get(),opacity,m,c);{std::lock_guard<std::mutex>l(m_mutex);m_visuals.push_back(n);std::sort(m_visuals.begin(),m_visuals.end(),[](auto&a,auto&b){UINT32 x=0,y=0;a->GetVisualIndex(&x);b->GetVisualIndex(&y);return x<y;});}n->AddRef();*o=n.Get();return S_OK;}
HRESULT SceneGraph::CreateRectangleVisual(UINT32 i,const RectF*b,UINT32 f,float r,float opacity,UINT32 bt,UINT32 c1,UINT32 c2,float x1,float y1,float x2,float y2,const MatrixF*m,const RectF*c,ISceneNode**o){if(!b||!o)return E_POINTER;ComPtr<RectangleVisualNode>n;n.Attach(new RectangleVisualNode(i,*b,f,r,opacity));n->SetBrush(bt,c1,c2,x1,y1,x2,y2);SetCommon(n.Get(),opacity,m,c);{std::lock_guard<std::mutex>l(m_mutex);m_visuals.push_back(n);std::sort(m_visuals.begin(),m_visuals.end(),[](auto&a,auto&b){UINT32 x=0,y=0;a->GetVisualIndex(&x);b->GetVisualIndex(&y);return x<y;});}n->AddRef();*o=n.Get();return S_OK;}
HRESULT SceneGraph::CreateImageVisual(UINT32 i,const RectF*b,LPCWSTR s,UINT32 stretch,float opacity,const MatrixF*m,const RectF*c,ISceneNode**o){if(!b||!o)return E_POINTER;ComPtr<ImageVisualNode>n;n.Attach(new ImageVisualNode(i,*b,s,stretch,opacity));SetCommon(n.Get(),opacity,m,c);{std::lock_guard<std::mutex>l(m_mutex);m_visuals.push_back(n);std::sort(m_visuals.begin(),m_visuals.end(),[](auto&a,auto&b){UINT32 x=0,y=0;a->GetVisualIndex(&x);b->GetVisualIndex(&y);return x<y;});}n->AddRef();*o=n.Get();return S_OK;}
HRESULT SceneGraph::CreatePathVisual(UINT32 i,const RectF*b,LPCWSTR d,UINT32 f,UINT32 s,float st,float opacity,const MatrixF*m,const RectF*c,ISceneNode**o){if(!b||!o)return E_POINTER;ComPtr<PathVisualNode>n;n.Attach(new PathVisualNode(i,*b,d,f,s,st,opacity));SetCommon(n.Get(),opacity,m,c);{std::lock_guard<std::mutex>l(m_mutex);m_visuals.push_back(n);std::sort(m_visuals.begin(),m_visuals.end(),[](auto&a,auto&b){UINT32 x=0,y=0;a->GetVisualIndex(&x);b->GetVisualIndex(&y);return x<y;});}n->AddRef();*o=n.Get();return S_OK;}
RectF SceneGraph::TransformedBounds(const RectF&b,const MatrixF&m)const{auto p=[&](float x,float y){return D2D1::Point2F(x*m.m11+y*m.m21+m.offsetX,x*m.m12+y*m.m22+m.offsetY);};auto a=p(b.left,b.top),q=p(b.right,b.top),r=p(b.right,b.bottom),s=p(b.left,b.bottom);return {std::min({a.x,q.x,r.x,s.x}),std::min({a.y,q.y,r.y,s.y}),std::max({a.x,q.x,r.x,s.x}),std::max({a.y,q.y,r.y,s.y})};}
void SceneGraph::AddDirty(const RectF&b){if(b.right<=b.left||b.bottom<=b.top)return;m_dirtyRects.push_back({(LONG)std::floor(b.left),(LONG)std::floor(b.top),(LONG)std::ceil(b.right),(LONG)std::ceil(b.bottom)});}
bool SceneGraph::IntersectsAny(const RectF&b)const{for(auto&r:m_dirtyRects)if(!(r.right<=b.left||r.left>=b.right||r.bottom<=b.top||r.top>=b.bottom))return true;return false;}
HRESULT SceneGraph::RemoveNode(ISceneNode*n){if(!n)return E_POINTER;std::lock_guard<std::mutex>l(m_mutex);auto it=std::find_if(m_visuals.begin(),m_visuals.end(),[&](auto&v){return v.Get()==n;});if(it==m_visuals.end())return E_INVALIDARG;RectF old{};auto p=m_previousBounds.find(n);if(p!=m_previousBounds.end()){old=p->second;AddDirty(old);m_previousBounds.erase(p);}if(auto image=dynamic_cast<ImageVisualNode*>(n)){m_imageCache.erase(image);m_imageSources.erase(image);}m_visuals.erase(it);return S_OK;}
void SceneGraph::DrawTextVisual(TextVisualNode*v){auto*d2d=m_d3d.D2DContext();auto*dw=m_d3d.DWriteFactory();auto b=v->BoundsCopy();auto t=v->TextCopy();DrawShadowRect(d2d,D2D1::RectF(b.left,b.top,b.right,b.bottom),0,v);DrawEffectRect(d2d,D2D1::RectF(b.left,b.top,b.right,b.bottom),0,v);ComPtr<IDWriteTextFormat>fmt;auto weight=(DWRITE_FONT_WEIGHT)v->FontWeightCopy();auto style=v->ItalicCopy()?DWRITE_FONT_STYLE_ITALIC:DWRITE_FONT_STYLE_NORMAL;dw->CreateTextFormat(v->FontFamilyCopy().c_str(),nullptr,weight,style,DWRITE_FONT_STRETCH_NORMAL,v->FontSizeCopy(),L"",fmt.GetAddressOf());if(!fmt)return;fmt->SetWordWrapping(v->WrappingCopy()?DWRITE_WORD_WRAPPING_WRAP:DWRITE_WORD_WRAPPING_NO_WRAP);ComPtr<IDWriteTextLayout>layout;dw->CreateTextLayout(t.c_str(),(UINT32)t.size(),fmt.Get(),std::max(0.f,b.right-b.left),std::max(0.f,b.bottom-b.top),layout.GetAddressOf());ComPtr<ID2D1SolidColorBrush>brush;d2d->CreateSolidColorBrush(Color(v->ForegroundCopy(),v->OpacityCopy()),brush.GetAddressOf());if(layout&&brush)d2d->DrawTextLayout(D2D1::Point2F(b.left,b.top),layout.Get(),brush.Get());}

static void DrawEffectRect(ID2D1DeviceContext* d2d,const D2D1_RECT_F& b,float radius,const VisualNodeBase* v){
 UINT32 type=v->EffectTypeCopy(); if(type==0) return; float amount=std::max(0.f,v->EffectAmountCopy());
 if(type==1){ int passes=std::clamp((int)std::ceil(amount/2.f),1,8); for(int i=passes;i>=1;--i){float f=(float)i/(float)passes;float a=0.025f*(1.f-f);float g=amount*f;ComPtr<ID2D1SolidColorBrush> br;if(FAILED(d2d->CreateSolidColorBrush(Color(v->EffectColorCopy(),a),br.GetAddressOf())))continue;auto r=D2D1::RectF(b.left-g,b.top-g,b.right+g,b.bottom+g);if(radius>0)d2d->FillRoundedRectangle(D2D1::RoundedRect(r,radius+g,radius+g),br.Get());else d2d->FillRectangle(r,br.Get());}}
 else if(type==3){ComPtr<ID2D1SolidColorBrush> br;if(SUCCEEDED(d2d->CreateSolidColorBrush(Color(v->EffectColorCopy(),0.12f),br.GetAddressOf()))){auto r=D2D1::RectF(b.left,b.top,b.right,b.bottom);if(radius>0)d2d->FillRoundedRectangle(D2D1::RoundedRect(r,radius,radius),br.Get());else d2d->FillRectangle(r,br.Get());}}
}
static void DrawShadowRect(ID2D1DeviceContext* d2d,const D2D1_RECT_F& b,float radius,const VisualNodeBase* v){
 if(!v->HasShadowCopy()) return;
 float blur=std::max(0.f,v->ShadowBlurCopy()), spread=std::max(0.f,v->ShadowSpreadCopy());
 int passes=std::clamp((int)std::ceil(blur/2.f),1,8);
 for(int i=passes;i>=1;--i){float f=(float)i/(float)passes;float grow=spread+blur*f;float alpha=v->ShadowOpacityCopy()*(1.f-f)*0.55f; if(passes==1) alpha=v->ShadowOpacityCopy()*0.35f; auto c=Color(v->ShadowColorCopy(),alpha); ComPtr<ID2D1SolidColorBrush> br; if(FAILED(d2d->CreateSolidColorBrush(c,br.GetAddressOf()))) continue; D2D1_RECT_F r=D2D1::RectF(b.left+v->ShadowOxCopy()-grow,b.top+v->ShadowOyCopy()-grow,b.right+v->ShadowOxCopy()+grow,b.bottom+v->ShadowOyCopy()+grow); if(radius>0)d2d->FillRoundedRectangle(D2D1::RoundedRect(r,radius+grow,radius+grow),br.Get()); else d2d->FillRectangle(r,br.Get()); }
}

void SceneGraph::DrawRectangleVisual(RectangleVisualNode*v){auto*d2d=m_d3d.D2DContext();auto b=v->BoundsCopy();D2D1_RECT_F rect=D2D1::RectF(b.left,b.top,b.right,b.bottom);DrawShadowRect(d2d,rect,v->CornerRadiusCopy(),v);DrawEffectRect(d2d,rect,v->CornerRadiusCopy(),v);ComPtr<ID2D1Brush>brush;if(v->BrushTypeCopy()==1){ComPtr<ID2D1LinearGradientBrush>g;D2D1_GRADIENT_STOP stops[2]={{0,Color(v->BrushColor1Copy(),v->OpacityCopy())},{1,Color(v->BrushColor2Copy(),v->OpacityCopy())}};ComPtr<ID2D1GradientStopCollection>sc;d2d->CreateGradientStopCollection(stops,2,D2D1_GAMMA_2_2,D2D1_EXTEND_MODE_CLAMP,sc.GetAddressOf());auto p1=D2D1::Point2F(b.left+(b.right-b.left)*v->BX1Copy(),b.top+(b.bottom-b.top)*v->BY1Copy());auto p2=D2D1::Point2F(b.left+(b.right-b.left)*v->BX2Copy(),b.top+(b.bottom-b.top)*v->BY2Copy());if(SUCCEEDED(d2d->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(p1,p2),sc.Get(),g.GetAddressOf())))brush=g;}else if(v->BrushTypeCopy()==2){ComPtr<ID2D1RadialGradientBrush>g;D2D1_GRADIENT_STOP stops[2]={{0,Color(v->BrushColor1Copy(),v->OpacityCopy())},{1,Color(v->BrushColor2Copy(),v->OpacityCopy())}};ComPtr<ID2D1GradientStopCollection>sc;d2d->CreateGradientStopCollection(stops,2,D2D1_GAMMA_2_2,D2D1_EXTEND_MODE_CLAMP,sc.GetAddressOf());auto center=D2D1::Point2F(b.left+(b.right-b.left)*v->BX1Copy(),b.top+(b.bottom-b.top)*v->BY1Copy());if(SUCCEEDED(d2d->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(center,D2D1::Point2F(0,0),(b.right-b.left)*v->BX2Copy(),(b.bottom-b.top)*v->BX2Copy()),sc.Get(),g.GetAddressOf())))brush=g;}else{ComPtr<ID2D1SolidColorBrush>solid;d2d->CreateSolidColorBrush(Color(v->BrushColor1Copy(),v->OpacityCopy()),solid.GetAddressOf());brush=solid;}if(!brush)return;if(v->CornerRadiusCopy()>0){auto r=v->CornerRadiusCopy();d2d->FillRoundedRectangle(D2D1::RoundedRect(rect,r,r),brush.Get());}else d2d->FillRectangle(rect,brush.Get());}
HRESULT SceneGraph::LoadImage(ImageVisualNode*v,ID2D1Bitmap1**out){if(!out)return E_POINTER;auto source=v->SourceCopy();auto it=m_imageCache.find(v);if(it!=m_imageCache.end()&&m_imageSources[v]==source){*out=it->second.Get();(*out)->AddRef();return S_OK;}if(it!=m_imageCache.end()){m_imageCache.erase(it);m_imageSources.erase(v);}if(!m_wic||v->SourceCopy().empty())return E_INVALIDARG;ComPtr<IWICBitmapDecoder>dec;HRESULT hr=m_wic->CreateDecoderFromFilename(v->SourceCopy().c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,dec.GetAddressOf());if(FAILED(hr))return hr;ComPtr<IWICBitmapFrameDecode>frame;hr=dec->GetFrame(0,frame.GetAddressOf());if(FAILED(hr))return hr;ComPtr<IWICFormatConverter>conv;hr=m_wic->CreateFormatConverter(conv.GetAddressOf());if(FAILED(hr))return hr;hr=conv->Initialize(frame.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeMedianCut);if(FAILED(hr))return hr;ComPtr<ID2D1Bitmap1>bmp;hr=m_d3d.D2DContext()->CreateBitmapFromWicBitmap(conv.Get(),nullptr,bmp.GetAddressOf());if(FAILED(hr))return hr;m_imageCache[v]=bmp;m_imageSources[v]=source;*out=bmp.Detach();return S_OK;}
void SceneGraph::DrawImageVisual(ImageVisualNode*v){ComPtr<ID2D1Bitmap1>bmp;if(FAILED(LoadImage(v,bmp.GetAddressOf()))||!bmp)return;auto*d2d=m_d3d.D2DContext();auto b=v->BoundsCopy();DrawShadowRect(d2d,D2D1::RectF(b.left,b.top,b.right,b.bottom),0,v);DrawEffectRect(d2d,D2D1::RectF(b.left,b.top,b.right,b.bottom),0,v);auto src=bmp->GetSize();D2D1_RECT_F dst=D2D1::RectF(b.left,b.top,b.right,b.bottom);D2D1_RECT_F sourceRect=D2D1::RectF(0,0,src.width,src.height);if(v->StretchCopy()==0){dst=D2D1::RectF(b.left,b.top,b.left+src.width,b.top+src.height);}else if(v->StretchCopy()==2||v->StretchCopy()==3){float sx=(b.right-b.left)/src.width,sy=(b.bottom-b.top)/src.height;float scale=v->StretchCopy()==2?std::min(sx,sy):std::max(sx,sy);float dw=src.width*scale,dh=src.height*scale;dst=D2D1::RectF(b.left+(b.right-b.left-dw)/2,b.top+(b.bottom-b.top-dh)/2,b.left+(b.right-b.left+dw)/2,b.top+(b.bottom-b.top+dh)/2);if(v->StretchCopy()==3){float visibleW=(b.right-b.left)/scale,visibleH=(b.bottom-b.top)/scale;float l=(src.width-visibleW)/2,t=(src.height-visibleH)/2;sourceRect=D2D1::RectF(l,t,l+visibleW,t+visibleH);dst=D2D1::RectF(b.left,b.top,b.right,b.bottom);}}d2d->DrawBitmap(bmp.Get(),dst,v->OpacityCopy(),D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC,sourceRect); }
static bool ReadNumber(const std::wstring&s,size_t&pos,float&v){while(pos<s.size()&&(iswspace(s[pos])||s[pos]==L','))pos++;if(pos>=s.size())return false;size_t end=pos;try{v=std::stof(s.substr(pos),&end);pos+=end;return true;}catch(...){return false;}}
static bool ReadPathNumber(const std::wstring& s,size_t& p,float& out){while(p<s.size()&&(iswspace(s[p])||s[p]==L','))++p;if(p>=s.size())return false;size_t b=p;if(s[p]==L'+'||s[p]==L'-')++p;while(p<s.size()&&iswdigit(s[p]))++p;if(p<s.size()&&s[p]==L'.'){++p;while(p<s.size()&&iswdigit(s[p]))++p;}if(p<s.size()&&(s[p]==L'e'||s[p]==L'E')){++p;if(p<s.size()&&(s[p]==L'+'||s[p]==L'-'))++p;while(p<s.size()&&iswdigit(s[p]))++p;}if(b==p)return false;try{out=std::stof(s.substr(b,p-b));return true;}catch(...){return false;} }
void SceneGraph::DrawPathVisual(PathVisualNode*v){auto*d2d=m_d3d.D2DContext();ComPtr<ID2D1PathGeometry>geo;ComPtr<ID2D1GeometrySink>sink;if(FAILED(m_d3d.D2DFactory()->CreatePathGeometry(geo.GetAddressOf()))||FAILED(geo->Open(sink.GetAddressOf())))return;auto s=v->DataCopy();size_t p=0;wchar_t cmd=0;float x=0,y=0,sx=0,sy=0,cx=0,cy=0,qx=0,qy=0;bool open=false;while(p<s.size()){while(p<s.size()&&(iswspace(s[p])||s[p]==L','))++p;if(p>=s.size())break;if(iswalpha(s[p]))cmd=s[p++];wchar_t c=cmd;switch(c){case L'M':{float a,b;if(!ReadPathNumber(s,p,a)||!ReadPathNumber(s,p,b)){p=s.size();break;}sink->BeginFigure(D2D1::Point2F(a,b),D2D1_FIGURE_BEGIN_FILLED);open=true;x=a;y=b;sx=a;sy=b;cmd=L'L';break;}
case L'm':{float a,b;if(!ReadPathNumber(s,p,a)||!ReadPathNumber(s,p,b)){p=s.size();break;}a+=x;b+=y;sink->BeginFigure(D2D1::Point2F(a,b),D2D1_FIGURE_BEGIN_FILLED);open=true;x=a;y=b;sx=a;sy=b;cmd=L'l';break;}
case L'L':{float a,b;if(!ReadPathNumber(s,p,a)||!ReadPathNumber(s,p,b)){p=s.size();break;}sink->AddLine(D2D1::Point2F(a,b));x=a;y=b;break;}
case L'l':{float a,b;if(!ReadPathNumber(s,p,a)||!ReadPathNumber(s,p,b)){p=s.size();break;}a+=x;b+=y;sink->AddLine(D2D1::Point2F(a,b));x=a;y=b;break;}
case L'H':{float a;if(!ReadPathNumber(s,p,a)){p=s.size();break;}sink->AddLine(D2D1::Point2F(a,y));x=a;break;}
case L'h':{float a;if(!ReadPathNumber(s,p,a)){p=s.size();break;}a+=x;sink->AddLine(D2D1::Point2F(a,y));x=a;break;}
case L'V':{float a;if(!ReadPathNumber(s,p,a)){p=s.size();break;}sink->AddLine(D2D1::Point2F(x,a));y=a;break;}
case L'v':{float a;if(!ReadPathNumber(s,p,a)){p=s.size();break;}a+=y;sink->AddLine(D2D1::Point2F(x,a));y=a;break;}
case L'C':{float x1,y1,x2,y2,a,b;if(!ReadPathNumber(s,p,x1)||!ReadPathNumber(s,p,y1)||!ReadPathNumber(s,p,x2)||!ReadPathNumber(s,p,y2)||!ReadPathNumber(s,p,a)||!ReadPathNumber(s,p,b)){p=s.size();break;}D2D1_BEZIER_SEGMENT bez=D2D1::BezierSegment(D2D1::Point2F(x1,y1),D2D1::Point2F(x2,y2),D2D1::Point2F(a,b));sink->AddBezier(&bez);cx=x2;cy=y2;x=a;y=b;break;}
case L'c':{float x1,y1,x2,y2,a,b;if(!ReadPathNumber(s,p,x1)||!ReadPathNumber(s,p,y1)||!ReadPathNumber(s,p,x2)||!ReadPathNumber(s,p,y2)||!ReadPathNumber(s,p,a)||!ReadPathNumber(s,p,b)){p=s.size();break;}D2D1_BEZIER_SEGMENT bez=D2D1::BezierSegment(D2D1::Point2F(x+x1,y+y1),D2D1::Point2F(x+x2,y+y2),D2D1::Point2F(x+a,y+b));sink->AddBezier(&bez);cx=x+x2;cy=y+y2;x+=a;y+=b;break;}
case L'Q':{float x1,y1,a,b;if(!ReadPathNumber(s,p,x1)||!ReadPathNumber(s,p,y1)||!ReadPathNumber(s,p,a)||!ReadPathNumber(s,p,b)){p=s.size();break;}D2D1_QUADRATIC_BEZIER_SEGMENT qbez=D2D1::QuadraticBezierSegment(D2D1::Point2F(x1,y1),D2D1::Point2F(a,b));sink->AddQuadraticBezier(&qbez);qx=x1;qy=y1;x=a;y=b;break;}
case L'q':{float x1,y1,a,b;if(!ReadPathNumber(s,p,x1)||!ReadPathNumber(s,p,y1)||!ReadPathNumber(s,p,a)||!ReadPathNumber(s,p,b)){p=s.size();break;}D2D1_QUADRATIC_BEZIER_SEGMENT qbez=D2D1::QuadraticBezierSegment(D2D1::Point2F(x+x1,y+y1),D2D1::Point2F(x+a,y+b));sink->AddQuadraticBezier(&qbez);qx=x+x1;qy=y+y1;x+=a;y+=b;break;}
case L'Z':case L'z':if(open){sink->EndFigure(D2D1_FIGURE_END_CLOSED);open=false;x=sx;y=sy;}cmd=0;break;default:p=s.size();break;}}if(open)sink->EndFigure(D2D1_FIGURE_END_OPEN);sink->Close();DrawShadowRect(d2d,D2D1::RectF(v->BoundsCopy().left,v->BoundsCopy().top,v->BoundsCopy().right,v->BoundsCopy().bottom),0,v);DrawEffectRect(d2d,D2D1::RectF(v->BoundsCopy().left,v->BoundsCopy().top,v->BoundsCopy().right,v->BoundsCopy().bottom),0,v);ComPtr<ID2D1SolidColorBrush>fill;d2d->CreateSolidColorBrush(Color(v->FillCopy(),v->OpacityCopy()),fill.GetAddressOf());if(fill)d2d->FillGeometry(geo.Get(),fill.Get());if(v->StrokeThicknessCopy()>0){ComPtr<ID2D1SolidColorBrush>stroke;d2d->CreateSolidColorBrush(Color(v->StrokeCopy(),v->OpacityCopy()),stroke.GetAddressOf());if(stroke)d2d->DrawGeometry(geo.Get(),stroke.Get(),v->StrokeThicknessCopy());}}
void SceneGraph::DrawNode(ISceneNode*n){SceneNodeKind k{};n->GetKind(&k);if(k==SceneNodeKind::Text)DrawTextVisual(static_cast<TextVisualNode*>(n));else if(k==SceneNodeKind::Rectangle)DrawRectangleVisual(static_cast<RectangleVisualNode*>(n));else if(k==SceneNodeKind::Image)DrawImageVisual(static_cast<ImageVisualNode*>(n));else if(k==SceneNodeKind::Path)DrawPathVisual(static_cast<PathVisualNode*>(n));}
HRESULT SceneGraph::Render(UINT32*count,DirtyRect*out,UINT32 max){auto*d2d=m_d3d.D2DContext();if(!d2d)return E_NOT_VALID_STATE;m_dirtyRects.clear();{std::lock_guard<std::mutex>l(m_mutex);for(auto&node:m_visuals){BOOL dirty=FALSE;node->TakeDirty(&dirty);RectF now{};node->GetBounds(&now);MatrixF tm{1,0,0,1,0,0};if(auto base=dynamic_cast<VisualNodeBase*>(node.Get()))tm=base->TransformCopy();now=TransformedBounds(now,tm);if(auto base=dynamic_cast<VisualNodeBase*>(node.Get())){float extra=(base->HasShadowCopy()?base->ShadowBlurCopy()+base->ShadowSpreadCopy():0);extra=std::max(extra,base->EffectTypeCopy()==1?base->EffectAmountCopy():0.f);now.left-=extra;now.top-=extra;now.right+=extra;now.bottom+=extra;}auto old=m_previousBounds.find(node.Get());if(dirty){if(old!=m_previousBounds.end())AddDirty(old->second);AddDirty(now);}m_previousBounds[node.Get()]=now;}if(m_dirtyRects.empty()){if(count)*count=0;return S_OK;}std::vector<RECT>merged;for(auto r:m_dirtyRects){bool mergedOne=false;for(auto&m:merged){RECT x{std::max(m.left,r.left),std::max(m.top,r.top),std::min(m.right,r.right),std::min(m.bottom,r.bottom)};if(x.right>=x.left&&x.bottom>=x.top){m.left=std::min(m.left,r.left);m.top=std::min(m.top,r.top);m.right=std::max(m.right,r.right);m.bottom=std::max(m.bottom,r.bottom);mergedOne=true;break;}}if(!mergedOne)merged.push_back(r);}m_dirtyRects=merged;
    // Too many small damage regions cost more than repainting the scene.
    // Collapse them into a single full-window damage region.
    if(m_dirtyRects.size()>64){RECT full{};GetClientRect(m_d3d.WindowHandle(),&full);m_dirtyRects.clear();m_dirtyRects.push_back(full);}
}
d2d->BeginDraw();d2d->SetTransform(D2D1::Matrix3x2F::Identity());for(auto&r:m_dirtyRects){d2d->PushAxisAlignedClip(D2D1::RectF((float)r.left,(float)r.top,(float)r.right,(float)r.bottom),D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);d2d->Clear(D2D1::ColorF(0,0,0,0));std::lock_guard<std::mutex>l(m_mutex);for(auto&node:m_visuals){auto p=m_previousBounds.find(node.Get());if(p!=m_previousBounds.end()&&!(p->second.right<=r.left||p->second.left>=r.right||p->second.bottom<=r.top||p->second.top>=r.bottom)){auto base=dynamic_cast<VisualNodeBase*>(node.Get());d2d->SetTransform(ToD2D(base->TransformCopy()));if(base->HasClip())d2d->PushAxisAlignedClip(D2D1::RectF(base->ClipCopy().left,base->ClipCopy().top,base->ClipCopy().right,base->ClipCopy().bottom),D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);DrawNode(node.Get());if(base->HasClip())d2d->PopAxisAlignedClip();d2d->SetTransform(D2D1::Matrix3x2F::Identity());}}d2d->PopAxisAlignedClip();}
auto hr=d2d->EndDraw();if(count)*count=std::min<UINT32>((UINT32)m_dirtyRects.size(),max);if(out)for(UINT32 i=0;i<std::min<UINT32>((UINT32)m_dirtyRects.size(),max);++i){out[i].bounds={(float)m_dirtyRects[i].left,(float)m_dirtyRects[i].top,(float)m_dirtyRects[i].right,(float)m_dirtyRects[i].bottom};out[i].lineIndex=i;}return hr;}
HRESULT SceneGraph::Present(){if(m_dirtyRects.empty())return S_OK;return m_d3d.PresentDirty(m_dirtyRects.data(),(UINT32)m_dirtyRects.size());}

HRESULT SceneGraph::DrawNativeText(const NativeDrawCommand& c)
{
    if (!c.textUtf8 || !m_d3d.D2DContext() || !m_d3d.DWriteFactory()) return E_INVALIDARG;
    int n = MultiByteToWideChar(CP_UTF8, 0, c.textUtf8, -1, nullptr, 0);
    if (n <= 0) return HRESULT_FROM_WIN32(GetLastError());
    std::wstring text((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, c.textUtf8, -1, text.data(), n);
    text.resize((size_t)n - 1);
    auto b=c.bounds;
    // The font string is "family" or "family\x1Ffeatures\x1Flanguage\x1Frtl" (see TextFeatures.h).
    const TextSpec spec = ParseTextSpec(Utf8ToWide(c.fontFamilyUtf8), L"Segoe UI");
    const std::wstring& family = spec.family;
    auto weight=(DWRITE_FONT_WEIGHT)(c.fontWeight ? c.fontWeight : DWRITE_FONT_WEIGHT_NORMAL);
    float fontSize = c.fontSize>0?c.fontSize:14.f;
    std::wstring formatKey = family + L"|" + std::to_wstring((int)weight) + L"|" + (c.italic ? L"1" : L"0") + L"|" + std::to_wstring((int)(fontSize * 10.f))
        + L"|" + spec.language + (spec.rtl ? L"|r" : L"|l");
    ComPtr<IDWriteTextFormat> fmt;
    auto it = m_textFormats.find(formatKey);
    if (it != m_textFormats.end()) {
        fmt = it->second;
    } else {
        auto hr=m_d3d.DWriteFactory()->CreateTextFormat(family.c_str(),nullptr,weight,
            c.italic?DWRITE_FONT_STYLE_ITALIC:DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,
            fontSize,spec.language.c_str(),fmt.GetAddressOf());
        if(FAILED(hr)) return hr;
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        // The engine places each right-to-left run at its left edge, so keep the run flush left in its box.
        if (spec.rtl) { fmt->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT); fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING); }
        m_textFormats[formatKey] = fmt;
    }
    ComPtr<IDWriteTextLayout> layout;
    auto hr=m_d3d.DWriteFactory()->CreateTextLayout(text.c_str(),(UINT32)text.size(),fmt.Get(),
        std::max(1.f,b.right-b.left),std::max(1.f,b.bottom-b.top),layout.GetAddressOf());
    if(FAILED(hr)) return hr;
    ApplyFeatures(m_d3d.DWriteFactory(), layout.Get(), spec.features, (UINT32)text.size());
    auto d2d = m_d3d.D2DContext();
    if (!m_nativeSolidBrush) {
        hr = d2d->CreateSolidColorBrush(Color(c.color, c.opacity), m_nativeSolidBrush.GetAddressOf());
        if (FAILED(hr)) return hr;
    } else {
        m_nativeSolidBrush->SetColor(Color(c.color, c.opacity));
    }
    d2d->DrawTextLayout(D2D1::Point2F(b.left,b.top),layout.Get(),m_nativeSolidBrush.Get());
    return S_OK;
}

void SceneGraph::DrawNativeRect(const NativeDrawCommand& c,bool stroke)
{
    auto b=c.bounds;
    auto d2d=m_d3d.D2DContext();
    if (!m_nativeSolidBrush) {
        if (FAILED(d2d->CreateSolidColorBrush(Color(c.color, c.opacity), m_nativeSolidBrush.GetAddressOf()))) return;
    } else {
        m_nativeSolidBrush->SetColor(Color(c.color, c.opacity));
    }
    // fontSize carries the corner radius of a rectangle (0: square corners). Hairline outlines are drawn one
    // physical pixel wide on pixel centres, so 1-DIP borders stay crisp and thin at every display scale.
    const float radius = std::max(0.f, c.fontSize);
    auto r=D2D1::RectF(b.left,b.top,b.right,b.bottom);
    float width = std::max(0.25f, c.thickness);
    if (stroke) {
        D2D1_MATRIX_3X2_F t{}; d2d->GetTransform(&t);
        const bool axisAligned = t._12 == 0.f && t._21 == 0.f && t._11 == 1.f && t._22 == 1.f;
        const float scale = (m_d3d.Dpi() ? m_d3d.Dpi() : 96) / 96.f;
        if (axisAligned && width <= 1.01f) {
            const float px = 1.f / scale;   // one physical pixel in DIPs
            auto snap = [&](float v, float off) { return (std::floor((v + off) * scale) + 0.5f) / scale - off; };
            r.left = snap(r.left, t._31); r.top = snap(r.top, t._32);
            r.right = snap(r.right - px, t._31); r.bottom = snap(r.bottom - px, t._32);
            if (r.right < r.left) r.right = r.left;
            if (r.bottom < r.top) r.bottom = r.top;
            width = px;
        }
        if (radius > 0) d2d->DrawRoundedRectangle(D2D1::RoundedRect(r, radius, radius), m_nativeSolidBrush.Get(), width);
        else d2d->DrawRectangle(r, m_nativeSolidBrush.Get(), width);
    }
    else if (radius > 0) d2d->FillRoundedRectangle(D2D1::RoundedRect(r, radius, radius), m_nativeSolidBrush.Get());
    else d2d->FillRectangle(r,m_nativeSolidBrush.Get());
}


HRESULT SceneGraph::DrawNativeImage(const NativeDrawCommand& c)
{
    if(!c.textUtf8) return E_INVALIDARG;
    if(!m_wic) return E_FAIL;
    std::string utf(c.textUtf8); if(utf.empty()) return S_OK;
    std::wstring path; int n=MultiByteToWideChar(CP_UTF8,0,utf.c_str(),(int)utf.size(),nullptr,0); if(n>0){path.resize(n);MultiByteToWideChar(CP_UTF8,0,utf.c_str(),(int)utf.size(),path.data(),n);} else return E_INVALIDARG;
    if(m_imageCacheGeneration!=m_d3d.DeviceGeneration()){m_nativeImageCache.clear();m_imageCacheGeneration=m_d3d.DeviceGeneration();}
    ComPtr<ID2D1Bitmap1> bmp; auto cached=m_nativeImageCache.find(path); if(cached!=m_nativeImageCache.end()) bmp=cached->second;
    if(!bmp){ComPtr<IWICBitmapDecoder> dec;HRESULT hr=m_wic->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,dec.GetAddressOf());if(FAILED(hr))return hr;ComPtr<IWICBitmapFrameDecode> frame;if(FAILED(hr=dec->GetFrame(0,frame.GetAddressOf())))return hr;ComPtr<IWICFormatConverter> conv;if(FAILED(hr=m_wic->CreateFormatConverter(conv.GetAddressOf())))return hr;if(FAILED(hr=conv->Initialize(frame.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeMedianCut)))return hr;if(FAILED(hr=m_d3d.D2DContext()->CreateBitmapFromWicBitmap(conv.Get(),nullptr,bmp.GetAddressOf())))return hr;m_nativeImageCache[path]=bmp;}
    auto src=bmp->GetSize();auto b=c.bounds;auto dst=D2D1::RectF(b.left,b.top,b.right,b.bottom);auto source=D2D1::RectF(0,0,src.width,src.height);if(c.imageStretch==0){dst=D2D1::RectF(b.left,b.top,b.left+src.width,b.top+src.height);}else if(c.imageStretch==2||c.imageStretch==3){float sx=(b.right-b.left)/src.width,sy=(b.bottom-b.top)/src.height;float scale=c.imageStretch==2?std::min(sx,sy):std::max(sx,sy);float dw=src.width*scale,dh=src.height*scale;dst=D2D1::RectF(b.left+(b.right-b.left-dw)/2,b.top+(b.bottom-b.top-dh)/2,b.left+(b.right-b.left+dw)/2,b.top+(b.bottom-b.top+dh)/2);if(c.imageStretch==3){float vw=(b.right-b.left)/scale,vh=(b.bottom-b.top)/scale;source=D2D1::RectF((src.width-vw)/2,(src.height-vh)/2,(src.width+vw)/2,(src.height+vh)/2);dst=D2D1::RectF(b.left,b.top,b.right,b.bottom);}}
    m_d3d.D2DContext()->DrawBitmap(bmp.Get(),dst,std::clamp(c.opacity,0.f,1.f),D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC,source);return S_OK;
}

HRESULT SceneGraph::RenderNativeCommands(const NativeDrawCommand* commands,UINT32 count,const RECT* dirtyRects,UINT32 dirtyCount)
{
    if(!commands && count) return E_POINTER;
    auto d2d=m_d3d.D2DContext();
    if(!d2d) return E_FAIL;
    std::lock_guard<std::mutex> l(m_mutex);

    // Retained rendering (wave 2). Frames are drawn into a persistent bitmap that keeps its contents,
    // so a paint only redraws its dirty rectangles (each pass runs the full command list under an
    // aliased clip; the clip makes D2D skip everything outside it). The retained frame is then copied
    // whole onto the FLIP_DISCARD back buffer -- whose previous contents are undefined -- and presented
    // with the dirty rects as a compositor hint. Dirty rects arrive in physical pixels.
    auto* retained = m_d3d.RetainedTarget();
    auto* backBuffer = m_d3d.BackBufferTarget();
    const LONG W = static_cast<LONG>(m_d3d.PixelWidth()), H = static_cast<LONG>(m_d3d.PixelHeight());
    std::vector<RECT> dirtyPx;
    if (dirtyRects) {
        for (UINT32 i = 0; i < dirtyCount; ++i) {
            RECT r = dirtyRects[i];
            r.left = std::max<LONG>(0, r.left); r.top = std::max<LONG>(0, r.top);
            r.right = std::min<LONG>(W, r.right); r.bottom = std::min<LONG>(H, r.bottom);
            if (r.right > r.left && r.bottom > r.top) dirtyPx.push_back(r);
        }
    }
    bool full = !retained || !m_d3d.RetainedValid() || dirtyPx.empty();
    if (!full) {
        // Most of the window dirty: one full pass is cheaper than several clipped ones.
        long long area = 0;
        for (const auto& r : dirtyPx) area += static_cast<long long>(r.right - r.left) * (r.bottom - r.top);
        if (area * 10 >= static_cast<long long>(W) * H * 6 || dirtyPx.size() > 16) full = true;
    }
    const float pxToDip = 96.f / static_cast<float>(m_d3d.Dpi() ? m_d3d.Dpi() : 96);
    ++m_framesRendered;
    if (full) ++m_fullFrames; else ++m_partialFrames;

    auto drawCommands = [&]()->HRESULT {
        d2d->Clear(D2D1::ColorF(0.956f,0.961f,0.969f,1.f));
        return DrawCommandList(commands, count);
    };

    d2d->SetTarget(retained ? static_cast<ID2D1Image*>(retained) : static_cast<ID2D1Image*>(backBuffer));
    d2d->BeginDraw();
    d2d->SetTransform(D2D1::Matrix3x2F::Identity());
    // Greyscale antialiasing: smoother, finer UI text (ClearType colour fringes read as heavy on a retained bitmap).
    d2d->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    HRESULT hr = S_OK;
    if (full) {
        hr = drawCommands();
    } else {
        for (const auto& r : dirtyPx) {
            d2d->PushAxisAlignedClip(D2D1::RectF(r.left * pxToDip, r.top * pxToDip, r.right * pxToDip, r.bottom * pxToDip),
                D2D1_ANTIALIAS_MODE_ALIASED);
            hr = drawCommands();
            d2d->PopAxisAlignedClip();
            if (FAILED(hr)) break;
        }
    }
    auto end = d2d->EndDraw();
    if (FAILED(hr) || FAILED(end)) {
        // Whatever was drawn is incomplete: the next frame must be a full one.
        m_d3d.SetRetainedValid(false);
        d2d->SetTarget(backBuffer);
    }
    if (FAILED(hr)) return hr;
    if (end == static_cast<HRESULT>(D2DERR_RECREATE_TARGET)) { auto recover = RecoverDevice(); if (FAILED(recover)) return recover; return E_RETRY; }
    if (FAILED(end)) return end;

    HRESULT present;
    if (retained) {
        m_d3d.SetRetainedValid(true);
        auto blit = m_d3d.BlitRetainedToBackBuffer();
        if (blit == static_cast<HRESULT>(D2DERR_RECREATE_TARGET)) { auto recover = RecoverDevice(); if (FAILED(recover)) return recover; return E_RETRY; }
        if (FAILED(blit)) { m_d3d.SetRetainedValid(false); return blit; }
        present = full ? m_d3d.PresentFull() : m_d3d.PresentDirty(dirtyPx.data(), static_cast<UINT32>(dirtyPx.size()));
    } else {
        present = m_d3d.PresentFull();
    }
    if (present == DXGI_ERROR_DEVICE_REMOVED || present == DXGI_ERROR_DEVICE_RESET) { auto recover = RecoverDevice(); if (FAILED(recover)) return recover; return E_RETRY; }
    return present;
}

HRESULT SceneGraph::RecoverDevice(){
    m_nativeSolidBrush.Reset();
    m_roundStroke.Reset(); m_dashStroke.Reset(); ResetPenStyles();
    m_pathCache.clear();          // geometries belong to the factory that is about to be replaced
    m_pathCacheFactory = nullptr;
    m_textFormats.clear();
    m_nativeImageCache.clear();
    m_imageCache.clear();
    m_exportTarget.Reset();
    m_exportReadback.Reset();
    m_exportW = m_exportH = 0;
    return m_d3d.RecoverDevice();
}

HRESULT SceneGraph::GetVisualCount(UINT32*c){if(!c)return E_POINTER;std::lock_guard<std::mutex>l(m_mutex);*c=(UINT32)m_visuals.size();return S_OK;}

// Runs a command list on the device context's current target (screen frames and image exports share this).
HRESULT SceneGraph::DrawCommandList(const NativeDrawCommand* commands, UINT32 count)
{
    auto d2d = m_d3d.D2DContext();
    if (!d2d) return E_FAIL;
    std::vector<D2D1_RECT_F> clips;
    std::vector<ComPtr<ID2D1Layer>> layers;
    std::vector<D2D1_MATRIX_3X2_F> transforms;
    HRESULT hr=S_OK;
    for(UINT32 i=0;i<count;++i){
        const auto& c=commands[i];
        switch((NativeDrawKind)c.kind){
        case NativeDrawKind::FillRect: DrawNativeRect(c,false); break;
        case NativeDrawKind::StrokeRect: DrawNativeRect(c,true); break;
        case NativeDrawKind::Text: hr=DrawNativeText(c); break;
        case NativeDrawKind::PushClip:
            d2d->PushAxisAlignedClip(D2D1::RectF(c.bounds.left,c.bounds.top,c.bounds.right,c.bounds.bottom),D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            clips.push_back(D2D1::RectF(c.bounds.left,c.bounds.top,c.bounds.right,c.bounds.bottom)); break;
        case NativeDrawKind::PopClip:
            if(!clips.empty()){ d2d->PopAxisAlignedClip(); clips.pop_back(); } break;
        case NativeDrawKind::PushLayer:{
            ComPtr<ID2D1Layer> layer;
            hr=d2d->CreateLayer(nullptr,layer.GetAddressOf());
            // A layer with path data clips what follows to that path (in the current transform); fontWeight is its fill rule.
            ComPtr<ID2D1PathGeometry> mask;
            if(SUCCEEDED(hr) && c.textUtf8 && c.textUtf8[0]) { if(FAILED(PathGeometry(c.textUtf8, c.fontWeight, mask.GetAddressOf()))) mask.Reset(); }
            ComPtr<ID2D1Brush> opacityBrush;
            if(SUCCEEDED(hr) && c.fontFamilyUtf8 && c.fontFamilyUtf8[0] == 'G') {
                if(FAILED(CreateGradientBrush(c.fontFamilyUtf8, 1.f, opacityBrush.GetAddressOf()))) opacityBrush.Reset();
            }
            if(SUCCEEDED(hr)){
                D2D1_RECT_F contentBounds = (c.bounds.right > c.bounds.left && c.bounds.bottom > c.bounds.top)
                    ? D2D1::RectF(c.bounds.left, c.bounds.top, c.bounds.right, c.bounds.bottom)
                    : D2D1::InfiniteRect();
                D2D1_LAYER_PARAMETERS1 lp=D2D1::LayerParameters1(
                    contentBounds,
                    mask.Get(),D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,D2D1::Matrix3x2F::Identity(),
                    std::clamp(c.opacity,0.f,1.f),opacityBrush.Get(),D2D1_LAYER_OPTIONS1_NONE);
                d2d->PushLayer(lp,layer.Get());
                layers.push_back(layer);
            }
            break; }
        case NativeDrawKind::PopLayer:
            if(!layers.empty()){d2d->PopLayer();layers.pop_back();} break;
        case NativeDrawKind::PushTransform:{
            D2D1_MATRIX_3X2_F cur;
            d2d->GetTransform(&cur);
            transforms.push_back(cur);
            auto t = D2D1::Matrix3x2F(c.bounds.left,c.bounds.top,c.bounds.right,c.bounds.bottom,c.thickness,c.fontSize);
            d2d->SetTransform(t * cur);
            break; }
        case NativeDrawKind::PopTransform:
            if(!transforms.empty()){
                d2d->SetTransform(transforms.back());
                transforms.pop_back();
            } else {
                d2d->SetTransform(D2D1::Matrix3x2F::Identity());
            }
            break;
        case NativeDrawKind::Line:{
            if (!m_nativeSolidBrush) {
                if (FAILED(d2d->CreateSolidColorBrush(Color(c.color, c.opacity), m_nativeSolidBrush.GetAddressOf()))) break;
            } else {
                m_nativeSolidBrush->SetColor(Color(c.color, c.opacity));
            }
            d2d->DrawLine(D2D1::Point2F(c.bounds.left,c.bounds.top),D2D1::Point2F(c.bounds.right,c.bounds.bottom),m_nativeSolidBrush.Get(),std::max(1.f,c.thickness));
            break; }
        case NativeDrawKind::Ellipse:{
            if (!m_nativeSolidBrush) {
                if (FAILED(d2d->CreateSolidColorBrush(Color(c.color, c.opacity), m_nativeSolidBrush.GetAddressOf()))) break;
            } else {
                m_nativeSolidBrush->SetColor(Color(c.color, c.opacity));
            }
            d2d->FillEllipse(D2D1::Ellipse(D2D1::Point2F((c.bounds.left+c.bounds.right)/2.f,(c.bounds.top+c.bounds.bottom)/2.f),(c.bounds.right-c.bounds.left)/2.f,(c.bounds.bottom-c.bounds.top)/2.f),m_nativeSolidBrush.Get());
            break; }
        case NativeDrawKind::Image: hr=DrawNativeImage(c); if(FAILED(hr)) hr=S_OK; break;
        case NativeDrawKind::FillPath: DrawNativePath(c,false); break;
        case NativeDrawKind::StrokePath: DrawNativePath(c,true); break;
        case NativeDrawKind::StrokeEllipse: DrawNativeStrokeEllipse(c); break;
        case NativeDrawKind::RgbaSurface: DrawNativeRgbaSurface(c); break;
        default: break;
        }
        if(FAILED(hr)) break;
    }
    while(!transforms.empty()){d2d->SetTransform(transforms.back());transforms.pop_back();}
    while(!layers.empty()){d2d->PopLayer();layers.pop_back();}
    while(!clips.empty()){d2d->PopAxisAlignedClip();clips.pop_back();}
    return hr;
}

namespace {
bool ValidateRgbaBuffer(UINT32 width, UINT32 height, UINT64 bufferBytes, UINT32 stride, UINT32& resolvedStride) noexcept {
    if (width == 0 || height == 0) return false;
    const uint64_t rowBytes = static_cast<uint64_t>(width) * 4ull;
    if (rowBytes > 0xFFFFFFFFull) return false;
    const UINT32 eff = (stride == 0) ? static_cast<UINT32>(rowBytes) : stride;
    if (static_cast<uint64_t>(eff) < rowBytes) return false;
    const uint64_t required = static_cast<uint64_t>(height - 1u) * static_cast<uint64_t>(eff) + rowBytes;
    if (bufferBytes < required) return false;
    resolvedStride = eff;
    return true;
}
} // namespace

HRESULT SceneGraph::UpdateRgbaSurface(UINT32 surfaceId, UINT32 width, UINT32 height, const uint8_t* rgba, UINT64 bufferBytes, UINT32 stride)
{
    UINT32 effStride = 0;
    if (!rgba || !ValidateRgbaBuffer(width, height, bufferBytes, stride, effStride)) return E_INVALIDARG;
    stride = effStride;
    std::lock_guard<std::mutex> lock(m_mutex);
    auto* d2d = m_d3d.D2DContext();
    if (!d2d) return E_FAIL;
    if (m_imageCacheGeneration != m_d3d.DeviceGeneration()) {
        m_rgbaSurfaces.clear();
        m_imageCacheGeneration = m_d3d.DeviceGeneration();
    }
    // Convert straight RGBA to premultiplied RGBA for Direct2D (into a buffer kept between calls: a full-size
    // allocation per update cost ~100 MB per brush move on a 24-megapixel photo).
    auto& premul = m_rgbaScratch;
    premul.resize((size_t)width * height * 4);
    for (UINT32 y = 0; y < height; ++y) {
        const uint8_t* src = rgba + (size_t)y * stride;
        uint8_t* dst = premul.data() + (size_t)y * width * 4;
        for (UINT32 x = 0; x < width; ++x) {
            uint8_t a = src[x * 4 + 3];
            if (a == 255) {
                dst[x * 4 + 0] = src[x * 4 + 0];
                dst[x * 4 + 1] = src[x * 4 + 1];
                dst[x * 4 + 2] = src[x * 4 + 2];
                dst[x * 4 + 3] = 255;
            } else if (a == 0) {
                dst[x * 4 + 0] = dst[x * 4 + 1] = dst[x * 4 + 2] = dst[x * 4 + 3] = 0;
            } else {
                dst[x * 4 + 0] = (uint8_t)((src[x * 4 + 0] * a + 127) / 255);
                dst[x * 4 + 1] = (uint8_t)((src[x * 4 + 1] * a + 127) / 255);
                dst[x * 4 + 2] = (uint8_t)((src[x * 4 + 2] * a + 127) / 255);
                dst[x * 4 + 3] = a;
            }
        }
    }
    auto it = m_rgbaSurfaces.find(surfaceId);
    if (it != m_rgbaSurfaces.end() && it->second) {
        auto sz = it->second->GetPixelSize();
        if (sz.width == width && sz.height == height) {
            D2D1_RECT_U rc = D2D1::RectU(0, 0, width, height);
            const HRESULT copied = it->second->CopyFromMemory(&rc, premul.data(), width * 4);
            if (SUCCEEDED(copied)) return copied;
            // The bitmap belongs to a lost device (the shared cache generation can move on without clearing
            // surfaces): drop it and create a fresh one below.
        }
        m_rgbaSurfaces.erase(it);
    }
    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_R8G8B8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    ComPtr<ID2D1Bitmap1> bmp;
    HRESULT hr = d2d->CreateBitmap(D2D1::SizeU(width, height), premul.data(), width * 4, &props, bmp.GetAddressOf());
    if (SUCCEEDED(hr)) m_rgbaSurfaces[surfaceId] = bmp;
    return hr;
}

HRESULT SceneGraph::UpdateRgbaSurfaceRect(UINT32 surfaceId, UINT32 width, UINT32 height, UINT32 x, UINT32 y,
                                          UINT32 rectWidth, UINT32 rectHeight, const uint8_t* rgba, UINT64 bufferBytes, UINT32 stride)
{
    UINT32 effStride = 0;
    if (!rgba || !ValidateRgbaBuffer(rectWidth, rectHeight, bufferBytes, stride, effStride)) return E_INVALIDARG;
    if (x > width || y > height || rectWidth > width - x || rectHeight > height - y) return E_INVALIDARG;
    stride = effStride;
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_imageCacheGeneration != m_d3d.DeviceGeneration()) return E_FAIL;   // device lost: caller re-uploads whole
    auto it = m_rgbaSurfaces.find(surfaceId);
    if (it == m_rgbaSurfaces.end() || !it->second) return E_FAIL;            // no surface yet: caller uploads whole
    auto sz = it->second->GetPixelSize();
    if (sz.width != width || sz.height != height) return E_FAIL;              // size changed: caller uploads whole
    auto& premul = m_rgbaScratch;
    premul.resize((size_t)rectWidth * rectHeight * 4);
    for (UINT32 row = 0; row < rectHeight; ++row) {
        const uint8_t* src = rgba + (size_t)row * stride;
        uint8_t* dst = premul.data() + (size_t)row * rectWidth * 4;
        for (UINT32 col = 0; col < rectWidth; ++col) {
            const uint8_t a = src[col * 4 + 3];
            if (a == 255) { std::memcpy(dst + col * 4, src + col * 4, 4); }
            else if (a == 0) { dst[col * 4 + 0] = dst[col * 4 + 1] = dst[col * 4 + 2] = dst[col * 4 + 3] = 0; }
            else {
                dst[col * 4 + 0] = (uint8_t)((src[col * 4 + 0] * a + 127) / 255);
                dst[col * 4 + 1] = (uint8_t)((src[col * 4 + 1] * a + 127) / 255);
                dst[col * 4 + 2] = (uint8_t)((src[col * 4 + 2] * a + 127) / 255);
                dst[col * 4 + 3] = a;
            }
        }
    }
    D2D1_RECT_U rc = D2D1::RectU(x, y, x + rectWidth, y + rectHeight);
    return it->second->CopyFromMemory(&rc, premul.data(), rectWidth * 4);
}

void SceneGraph::ReleaseRgbaSurface(UINT32 surfaceId)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_rgbaSurfaces.erase(surfaceId);
}

void SceneGraph::DrawNativeRgbaSurface(const NativeDrawCommand& c)
{
    auto* d2d = m_d3d.D2DContext();
    if (!d2d) return;
    auto it = m_rgbaSurfaces.find(c.fontWeight);
    if (it == m_rgbaSurfaces.end() || !it->second) return;
    D2D1_RECT_F dst = D2D1::RectF(c.bounds.left, c.bounds.top, c.bounds.right, c.bounds.bottom);
    auto interp = (c.imageStretch == 0) ? D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR : D2D1_INTERPOLATION_MODE_LINEAR;
    d2d->DrawBitmap(it->second.Get(), &dst, c.opacity, interp);
}
} // namespace iui
