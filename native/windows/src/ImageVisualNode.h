// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include "VisualNodeBase.h"
#include <string>
namespace iui {class ImageVisualNode final:public VisualNodeBase{public:ImageVisualNode(UINT32 i,const RectF& b,LPCWSTR s,UINT32 stretch,float o):VisualNodeBase(i,b),m_source(s?s:L""),m_stretch(stretch){m_opacity=o;}HRESULT QueryInterface(REFIID,void**)override;HRESULT GetKind(SceneNodeKind*)override;HRESULT SetImageSource(LPCWSTR,UINT32)override;std::wstring SourceCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_source;}UINT32 StretchCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_stretch;}private:std::wstring m_source;UINT32 m_stretch=2;};}
