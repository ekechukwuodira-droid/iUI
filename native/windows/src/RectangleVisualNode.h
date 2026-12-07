// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include "VisualNodeBase.h"
namespace iui {class RectangleVisualNode final:public VisualNodeBase{public:RectangleVisualNode(UINT32 i,const RectF& b,UINT32 f,float r,float o):VisualNodeBase(i,b){m_fill=f;m_cornerRadius=r;m_opacity=o;}HRESULT QueryInterface(REFIID,void**)override;HRESULT GetKind(SceneNodeKind*)override;};}
