// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include "ComBase.h"
#include "framework/ISceneNode.h"
#include <atomic>
#include <mutex>
namespace iui {
class VisualNodeBase : public ISceneNode, public ComRefCounted {
public:
 VisualNodeBase(UINT32 i,const RectF& b):m_visualIndex(i),m_bounds(b){}
 ULONG AddRef() override{return AddRefImpl();} ULONG Release() override{return ReleaseImpl();}
 HRESULT GetBounds(RectF* b) override{if(!b)return E_POINTER;std::lock_guard<std::mutex>l(m_mutex);*b=m_bounds;return S_OK;}
 HRESULT SetBounds(const RectF* b) override{if(!b)return E_POINTER;{std::lock_guard<std::mutex>l(m_mutex);m_bounds=*b;}return MarkDirty();}
 HRESULT SetText(LPCWSTR) override{return E_NOTIMPL;} HRESULT GetText(LPWSTR,UINT32*) override{return E_NOTIMPL;}
 HRESULT SetFill(UINT32 f) override{{std::lock_guard<std::mutex>l(m_mutex);m_fill=f;}return MarkDirty();}
 HRESULT GetFill(UINT32* f) override{if(!f)return E_POINTER;std::lock_guard<std::mutex>l(m_mutex);*f=m_fill;return S_OK;}
 HRESULT SetOpacity(float o) override{{std::lock_guard<std::mutex>l(m_mutex);m_opacity=o;}return MarkDirty();}
 HRESULT GetOpacity(float* o) override{if(!o)return E_POINTER;std::lock_guard<std::mutex>l(m_mutex);*o=m_opacity;return S_OK;}
 HRESULT SetCornerRadius(float r) override{{std::lock_guard<std::mutex>l(m_mutex);m_cornerRadius=r;}return MarkDirty();}
 HRESULT SetBrush(UINT32 t,UINT32 c1,UINT32 c2,float x1,float y1,float x2,float y2) override{{std::lock_guard<std::mutex>l(m_mutex);m_brushType=t;m_brushColor1=c1;m_brushColor2=c2;m_bx1=x1;m_by1=y1;m_bx2=x2;m_by2=y2;}return MarkDirty();}
 HRESULT SetTransform(const MatrixF* m) override{if(!m)return E_POINTER;{std::lock_guard<std::mutex>l(m_mutex);m_transform=*m;}return MarkDirty();}
 HRESULT SetClip(const RectF* c) override{{std::lock_guard<std::mutex>l(m_mutex);if(c){m_clip=*c;m_hasClip=true;}else m_hasClip=false;}return MarkDirty();}
 HRESULT SetShadow(BOOL enabled,float ox,float oy,float blur,float spread,UINT32 color,float opacity) override{{std::lock_guard<std::mutex>l(m_mutex);m_hasShadow=enabled!=FALSE;m_shadowOx=ox;m_shadowOy=oy;m_shadowBlur=blur;m_shadowSpread=spread;m_shadowColor=color;m_shadowOpacity=opacity;}return MarkDirty();}
 HRESULT SetEffect(UINT32 type,float amount,UINT32 color) override{{std::lock_guard<std::mutex>l(m_mutex);m_effectType=type;m_effectAmount=amount;m_effectColor=color;}return MarkDirty();}
 HRESULT SetFont(LPCWSTR,float,UINT32,int,UINT32,int) override{return E_NOTIMPL;} HRESULT SetImageSource(LPCWSTR,UINT32) override{return E_NOTIMPL;} HRESULT SetPath(LPCWSTR,UINT32,UINT32,float) override{return E_NOTIMPL;}
 HRESULT MarkDirty() override{m_dirty.store(true);return S_OK;}
 HRESULT TakeDirty(BOOL* d) override{if(!d)return E_POINTER;*d=m_dirty.exchange(false)?TRUE:FALSE;return S_OK;}
 HRESULT GetVisualIndex(UINT32* i) override{if(!i)return E_POINTER;*i=m_visualIndex;return S_OK;}
 RectF BoundsCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_bounds;} MatrixF TransformCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_transform;} bool HasClip()const{std::lock_guard<std::mutex>l(m_mutex);return m_hasClip;} RectF ClipCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_clip;} UINT32 FillCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_fill;} float OpacityCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_opacity;} UINT32 BrushTypeCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_brushType;} UINT32 BrushColor1Copy()const{std::lock_guard<std::mutex>l(m_mutex);return m_brushColor1;} UINT32 BrushColor2Copy()const{std::lock_guard<std::mutex>l(m_mutex);return m_brushColor2;} float BX1Copy()const{std::lock_guard<std::mutex>l(m_mutex);return m_bx1;} float BY1Copy()const{std::lock_guard<std::mutex>l(m_mutex);return m_by1;} float BX2Copy()const{std::lock_guard<std::mutex>l(m_mutex);return m_bx2;} float BY2Copy()const{std::lock_guard<std::mutex>l(m_mutex);return m_by2;} float CornerRadiusCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_cornerRadius;} bool HasShadowCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_hasShadow;} UINT32 EffectTypeCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_effectType;} float EffectAmountCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_effectAmount;} UINT32 EffectColorCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_effectColor;} float ShadowOxCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_shadowOx;} float ShadowOyCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_shadowOy;} float ShadowBlurCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_shadowBlur;} float ShadowSpreadCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_shadowSpread;} UINT32 ShadowColorCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_shadowColor;} float ShadowOpacityCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_shadowOpacity;}
protected:UINT32 m_visualIndex;mutable std::mutex m_mutex;RectF m_bounds{};UINT32 m_fill=0;float m_opacity=1;float m_cornerRadius=0;MatrixF m_transform{1,0,0,1,0,0};RectF m_clip{};bool m_hasClip=false;UINT32 m_brushType=0,m_brushColor1=0xFFFFFFFF,m_brushColor2=0xFFFFFFFF;float m_bx1=0,m_by1=0,m_bx2=1,m_by2=0;bool m_hasShadow=false;float m_shadowOx=0,m_shadowOy=0,m_shadowBlur=0,m_shadowSpread=0,m_shadowOpacity=1;UINT32 m_shadowColor=0x99000000;UINT32 m_effectType=0;float m_effectAmount=0;UINT32 m_effectColor=0x99000000;std::atomic<bool>m_dirty{true};
};
}
