// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include "ComBase.h"
#include "D3D11Context.h"
#include "TextVisualNode.h"
#include "RectangleVisualNode.h"
#include "ImageVisualNode.h"
#include "PathVisualNode.h"
#include "framework/ISceneGraph.h"
#include <mutex>
#include <cstdint>
#include <vector>
#include <string>
#include <unordered_map>
namespace iui {
class SceneGraph final:public ISceneGraph,public ComRefCounted{
public:
 ~SceneGraph();
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID,void**)override;ULONG STDMETHODCALLTYPE AddRef()override;ULONG STDMETHODCALLTYPE Release()override;
 HRESULT STDMETHODCALLTYPE Initialize(HWND)override;HRESULT STDMETHODCALLTYPE Resize(UINT32,UINT32)override;
 HRESULT STDMETHODCALLTYPE CreateTextVisual(UINT32,const RectF*,LPCWSTR,LPCWSTR,float,UINT32,int,UINT32,int,float,const MatrixF*,const RectF*,ISceneNode**)override;
 HRESULT STDMETHODCALLTYPE CreateRectangleVisual(UINT32,const RectF*,UINT32,float,float,UINT32,UINT32,UINT32,float,float,float,float,const MatrixF*,const RectF*,ISceneNode**)override;
 HRESULT STDMETHODCALLTYPE CreateImageVisual(UINT32,const RectF*,LPCWSTR,UINT32,float,const MatrixF*,const RectF*,ISceneNode**)override;
 HRESULT STDMETHODCALLTYPE CreatePathVisual(UINT32,const RectF*,LPCWSTR,UINT32,UINT32,float,float,const MatrixF*,const RectF*,ISceneNode**)override;
 HRESULT STDMETHODCALLTYPE RemoveNode(ISceneNode*)override;HRESULT STDMETHODCALLTYPE Render(UINT32*,DirtyRect*,UINT32)override;HRESULT STDMETHODCALLTYPE Present()override;HRESULT STDMETHODCALLTYPE GetVisualCount(UINT32*)override;
 HRESULT RenderNativeCommands(const NativeDrawCommand*,UINT32,const RECT* dirtyRects=nullptr,UINT32 dirtyCount=0);
 // Runs a command list on the current target of the device context (shared by frames and exports).
 HRESULT DrawCommandList(const NativeDrawCommand* commands, UINT32 count);
 // Renders commands (in output pixels) off-screen and writes a PNG (format 0) or JPEG (format 1).
 HRESULT RenderCommandsToImage(const NativeDrawCommand* commands, UINT32 count, UINT32 width, UINT32 height, UINT32 backgroundArgb, const wchar_t* path, UINT32 format, float quality, float dpi);
 // Renders commands (in output pixels) off-screen into a caller-provided top-down 32bpp BGRA buffer.
 HRESULT RenderCommandsToBgra(const NativeDrawCommand* commands, UINT32 count, UINT32 width, UINT32 height, UINT32 backgroundArgb, uint8_t* dstBgra, UINT32 dstStride);
 HRESULT RecoverDevice();
 HRESULT UpdateRgbaSurface(UINT32 surfaceId, UINT32 width, UINT32 height, const uint8_t* rgba, UINT64 bufferBytes, UINT32 stride);
 // Updates one rectangle of an existing surface (rgba holds just that rectangle). E_FAIL when the surface is
 // missing, a different size or its device was lost: the caller then uploads the whole surface.
 HRESULT UpdateRgbaSurfaceRect(UINT32 surfaceId, UINT32 width, UINT32 height, UINT32 x, UINT32 y, UINT32 rectWidth, UINT32 rectHeight, const uint8_t* rgba, UINT64 bufferBytes, UINT32 stride);
 void ReleaseRgbaSurface(UINT32 surfaceId);
 uint64_t DeviceGeneration() const noexcept { return m_d3d.DeviceGeneration(); }
 // Frame statistics for diagnostics and tests: total frames, full redraws, dirty-rect-only redraws.
 void FrameStats(UINT64* frames, UINT64* full, UINT64* partial) const noexcept { if(frames)*frames=m_framesRendered; if(full)*full=m_fullFrames; if(partial)*partial=m_partialFrames; }
private:
 void DrawNode(ISceneNode*);void DrawTextVisual(TextVisualNode*);void DrawRectangleVisual(RectangleVisualNode*);void DrawImageVisual(ImageVisualNode*);void DrawPathVisual(PathVisualNode*);
 RectF TransformedBounds(const RectF&,const MatrixF&) const;bool IntersectsAny(const RectF&) const;void AddDirty(const RectF&);HRESULT LoadImage(ImageVisualNode*,ID2D1Bitmap1**);
 HRESULT DrawNativeText(const NativeDrawCommand&);
 void DrawNativeRect(const NativeDrawCommand&,bool);
 HRESULT DrawNativeImage(const NativeDrawCommand&);
 void DrawNativeRgbaSurface(const NativeDrawCommand&);
 HRESULT PathGeometry(const char* text,UINT32 fillMode,ID2D1PathGeometry** out);
 HRESULT CreateGradientBrush(const char* spec,float opacity,ID2D1Brush** out);
 void DrawNativePath(const NativeDrawCommand&,bool stroke);
 void DrawNativeStrokeEllipse(const NativeDrawCommand&);
 std::unordered_map<std::string,ComPtr<ID2D1PathGeometry>> m_pathCache;ID2D1Factory* m_pathCacheFactory=nullptr;ComPtr<ID2D1StrokeStyle> m_roundStroke,m_dashStroke;ComPtr<ID2D1StrokeStyle> m_penStyles[2][9];ID2D1StrokeStyle* PenStyle(bool dashed,int capJoin);std::unordered_map<std::string,ComPtr<ID2D1StrokeStyle>> m_dashStyles;ID2D1StrokeStyle* DashStyle(const char* pattern,int capJoin);void ResetPenStyles(){for(auto& row:m_penStyles)for(auto& s:row)s.Reset();m_dashStyles.clear();}
 D3D11Context m_d3d;std::mutex m_mutex;std::vector<ComPtr<ISceneNode>> m_visuals;std::vector<RECT>m_dirtyRects;std::unordered_map<ISceneNode*,RectF>m_previousBounds;std::unordered_map<ImageVisualNode*,ComPtr<ID2D1Bitmap1>>m_imageCache;std::unordered_map<ImageVisualNode*,std::wstring>m_imageSources;std::unordered_map<std::wstring,ComPtr<ID2D1Bitmap1>>m_nativeImageCache;std::unordered_map<UINT32,ComPtr<ID2D1Bitmap1>>m_rgbaSurfaces;std::vector<uint8_t>m_rgbaScratch;std::unordered_map<std::wstring,ComPtr<IDWriteTextFormat>>m_textFormats;ComPtr<ID2D1SolidColorBrush>m_nativeSolidBrush;ComPtr<ID2D1Bitmap1>m_exportTarget,m_exportReadback;UINT32 m_exportW=0,m_exportH=0;uint64_t m_exportGen=0;uint64_t m_imageCacheGeneration=0;ComPtr<IWICImagingFactory>m_wic; bool m_comInitialized=false; UINT64 m_framesRendered=0,m_fullFrames=0,m_partialFrames=0;
};}
