// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include "FrameworkTypes.h"
namespace iui {
MIDL_INTERFACE("2B1B9C2E-6B3B-4B7B-9B7D-1B6C9C2E6B3B") ISceneNode:public IUnknown{
public:
 virtual HRESULT STDMETHODCALLTYPE GetKind(SceneNodeKind*)=0;
 virtual HRESULT STDMETHODCALLTYPE GetBounds(RectF*)=0;
 virtual HRESULT STDMETHODCALLTYPE SetBounds(const RectF*)=0;
 virtual HRESULT STDMETHODCALLTYPE SetText(LPCWSTR)=0;
 virtual HRESULT STDMETHODCALLTYPE GetText(LPWSTR,UINT32*)=0;
 virtual HRESULT STDMETHODCALLTYPE SetFill(UINT32)=0;
 virtual HRESULT STDMETHODCALLTYPE GetFill(UINT32*)=0;
 virtual HRESULT STDMETHODCALLTYPE SetOpacity(float)=0;
 virtual HRESULT STDMETHODCALLTYPE GetOpacity(float*)=0;
 virtual HRESULT STDMETHODCALLTYPE SetCornerRadius(float)=0;
 virtual HRESULT STDMETHODCALLTYPE SetBrush(UINT32,UINT32,UINT32,float,float,float,float)=0;
 virtual HRESULT STDMETHODCALLTYPE SetTransform(const MatrixF*)=0;
 virtual HRESULT STDMETHODCALLTYPE SetClip(const RectF*)=0;
 virtual HRESULT STDMETHODCALLTYPE SetShadow(BOOL,float,float,float,float,UINT32,float)=0;
 virtual HRESULT STDMETHODCALLTYPE SetEffect(UINT32,float,UINT32)=0;
 virtual HRESULT STDMETHODCALLTYPE SetFont(LPCWSTR,float,UINT32,int,UINT32,int)=0;
 virtual HRESULT STDMETHODCALLTYPE SetImageSource(LPCWSTR,UINT32)=0;
 virtual HRESULT STDMETHODCALLTYPE SetPath(LPCWSTR,UINT32,UINT32,float)=0;
 virtual HRESULT STDMETHODCALLTYPE MarkDirty()=0;
 virtual HRESULT STDMETHODCALLTYPE TakeDirty(BOOL*)=0;
 virtual HRESULT STDMETHODCALLTYPE GetVisualIndex(UINT32*)=0;
};}
