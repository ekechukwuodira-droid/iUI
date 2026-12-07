// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include "VisualNodeBase.h"
#include <string>
namespace iui {class PathVisualNode final:public VisualNodeBase{public:PathVisualNode(UINT32 i,const RectF& b,LPCWSTR d,UINT32 f,UINT32 s,float st,float o):VisualNodeBase(i,b),m_data(d?d:L""),m_stroke(s),m_strokeThickness(st){m_fill=f;m_opacity=o;}HRESULT QueryInterface(REFIID,void**)override;HRESULT GetKind(SceneNodeKind*)override;HRESULT SetPath(LPCWSTR,UINT32,UINT32,float)override;std::wstring DataCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_data;}UINT32 StrokeCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_stroke;}float StrokeThicknessCopy()const{std::lock_guard<std::mutex>l(m_mutex);return m_strokeThickness;}private:std::wstring m_data;UINT32 m_stroke=0;float m_strokeThickness=0;};}
