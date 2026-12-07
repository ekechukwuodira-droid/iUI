// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "TextVisualNode.h"
#include <algorithm>
namespace iui {
HRESULT TextVisualNode::QueryInterface(REFIID r,void**p){if(!p)return E_POINTER;if(r==IID_IUnknown||r==IID_ISceneNode){*p=static_cast<ISceneNode*>(this);AddRef();return S_OK;}*p=nullptr;return E_NOINTERFACE;}
HRESULT TextVisualNode::GetKind(SceneNodeKind*k){if(!k)return E_POINTER;*k=SceneNodeKind::Text;return S_OK;}
HRESULT TextVisualNode::SetText(LPCWSTR t){if(!t)return E_POINTER;{std::lock_guard<std::mutex>l(m_mutex);m_text=t;}return MarkDirty();}
HRESULT TextVisualNode::GetText(LPWSTR b,UINT32*c){if(!c)return E_POINTER;std::lock_guard<std::mutex>l(m_mutex);UINT32 req=(UINT32)m_text.size();if(!b){*c=req;return S_OK;}if(*c<req+1){*c=req+1;return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);}std::copy(m_text.begin(),m_text.end(),b);b[req]=L'\0';*c=req;return S_OK;}
HRESULT TextVisualNode::SetFont(LPCWSTR f,float size,UINT32 weight,int italic,UINT32 fg,int wrapping){if(!f)return E_POINTER;{std::lock_guard<std::mutex>l(m_mutex);m_fontFamily=f;m_fontSize=size;m_fontWeight=weight;m_italic=italic!=0;m_foreground=fg;m_wrapping=wrapping;}return MarkDirty();}
}
