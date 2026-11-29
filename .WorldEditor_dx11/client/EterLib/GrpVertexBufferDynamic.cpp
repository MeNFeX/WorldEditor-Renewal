#include "StdAfx.h"
#include "GrpVertexBufferDynamic.h"

bool CDynamicVertexBuffer::Create(int vtxCount, EInputLayoutType layout)
{
	if (GetBuffer())
	{
		if (m_layout == layout)
		{
			if (m_vtxCount >= vtxCount)
				return true;
		}
	}

	m_vtxCount = vtxCount;
	m_layout = layout;

	return CGraphicVertexBuffer::Create(m_vtxCount, layout, D3D11_USAGE_DYNAMIC);
}

CDynamicVertexBuffer::CDynamicVertexBuffer()
{
	m_vtxCount = 0;
	m_layout = INPUT_LAYOUT_COUNT;
}

CDynamicVertexBuffer::~CDynamicVertexBuffer()
{
}
