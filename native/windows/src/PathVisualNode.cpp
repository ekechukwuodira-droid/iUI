// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "PathVisualNode.h"
namespace iui {HRESULT PathVisualNode::QueryInterface(REFIID r,void**p){if(!p)return E_POINTER;if(r==IID_IUnknown||r==IID_ISceneNode){*p=static_cast<ISceneNode*>(this);AddRef();return S_OK;}*p=nullptr;return E_NOINTERFACE;}HRESULT PathVisualNode::GetKind(SceneNodeKind*k){if(!k)return E_POINTER;*k=SceneNodeKind::Path;return S_OK;}HRESULT PathVisualNode::SetPath(LPCWSTR d,UINT32 f,UINT32 s,float st){if(!d)return E_POINTER;{std::lock_guard<std::mutex>l(m_mutex);m_data=d;m_fill=f;m_stroke=s;m_strokeThickness=st;}return MarkDirty();}}
