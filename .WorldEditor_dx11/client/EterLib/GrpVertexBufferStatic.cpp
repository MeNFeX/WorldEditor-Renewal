#include "StdAfx.h"
#include "GrpVertexBufferStatic.h"

bool CStaticVertexBuffer::Create(int vtxCount, EInputLayoutType layout, bool /*isManaged*/)
{
	return CGraphicVertexBuffer::Create(vtxCount, layout, D3D11_USAGE_DYNAMIC);
}

CStaticVertexBuffer::CStaticVertexBuffer()
{
}

CStaticVertexBuffer::~CStaticVertexBuffer()
{
}
