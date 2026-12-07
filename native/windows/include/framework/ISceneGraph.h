// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include "FrameworkTypes.h"
#include "ISceneNode.h"
namespace iui {
MIDL_INTERFACE("3C2C0D3F-7C4C-4C8C-8C4E-2C7D0D3F7C4C") ISceneGraph:public IUnknown{
public:
 virtual HRESULT STDMETHODCALLTYPE Initialize(HWND)=0;
 virtual HRESULT STDMETHODCALLTYPE Resize(UINT32,UINT32)=0;
 virtual HRESULT STDMETHODCALLTYPE CreateTextVisual(UINT32,const RectF*,LPCWSTR,LPCWSTR,float,UINT32,int,UINT32,int,float,const MatrixF*,const RectF*,ISceneNode**)=0;
 virtual HRESULT STDMETHODCALLTYPE CreateRectangleVisual(UINT32,const RectF*,UINT32,float,float,UINT32,UINT32,UINT32,float,float,float,float,const MatrixF*,const RectF*,ISceneNode**)=0;
 virtual HRESULT STDMETHODCALLTYPE CreateImageVisual(UINT32,const RectF*,LPCWSTR,UINT32,float,const MatrixF*,const RectF*,ISceneNode**)=0;
 virtual HRESULT STDMETHODCALLTYPE CreatePathVisual(UINT32,const RectF*,LPCWSTR,UINT32,UINT32,float,float,const MatrixF*,const RectF*,ISceneNode**)=0;
 virtual HRESULT STDMETHODCALLTYPE RemoveNode(ISceneNode*)=0;
 virtual HRESULT STDMETHODCALLTYPE Render(UINT32*,DirtyRect*,UINT32)=0;
 virtual HRESULT STDMETHODCALLTYPE Present()=0;
 virtual HRESULT STDMETHODCALLTYPE GetVisualCount(UINT32*)=0;
};}
