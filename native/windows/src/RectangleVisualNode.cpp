// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "RectangleVisualNode.h"
namespace iui {HRESULT RectangleVisualNode::QueryInterface(REFIID r,void**p){if(!p)return E_POINTER;if(r==IID_IUnknown||r==IID_ISceneNode){*p=static_cast<ISceneNode*>(this);AddRef();return S_OK;}*p=nullptr;return E_NOINTERFACE;}HRESULT RectangleVisualNode::GetKind(SceneNodeKind*k){if(!k)return E_POINTER;*k=SceneNodeKind::Rectangle;return S_OK;}}
