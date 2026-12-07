// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "ImageVisualNode.h"
namespace iui {HRESULT ImageVisualNode::QueryInterface(REFIID r,void**p){if(!p)return E_POINTER;if(r==IID_IUnknown||r==IID_ISceneNode){*p=static_cast<ISceneNode*>(this);AddRef();return S_OK;}*p=nullptr;return E_NOINTERFACE;}HRESULT ImageVisualNode::GetKind(SceneNodeKind*k){if(!k)return E_POINTER;*k=SceneNodeKind::Image;return S_OK;}HRESULT ImageVisualNode::SetImageSource(LPCWSTR s,UINT32 stretch){if(!s)return E_POINTER;{std::lock_guard<std::mutex>l(m_mutex);m_source=s;m_stretch=stretch;}return MarkDirty();}}
