#include "StdAfx.h"

#include <assert.h>

#include "../eterBase/MappedFile.h"
#include "TGAImage.h"

CTGAImage::CTGAImage() : m_dwFlag(0)
{
}

CTGAImage::~CTGAImage()
{
}

CTGAImage::CTGAImage(CImage &image) : m_dwFlag(0)
{
	int w = image.GetWidth();
	int h = image.GetHeight();

	Create(w, h);

	DWORD * pdwDest = GetBasePointer();
	memcpy(pdwDest, image.GetBasePointer(), w * h * sizeof(DWORD));
	FlipTopToBottom();
}

void CTGAImage::Create(int width, int height)
{
	memset(&m_Header, 0, sizeof(m_Header));

	m_Header.imgType	= 2;
	m_Header.width		= (short) width;
	m_Header.height		= (short) height;
	m_Header.colorBits	= 32;
	m_Header.desc		= 0x08;	// alpha channel ????

	CImage::Create(width, height);
}

bool CTGAImage::LoadFromMemory(int iSize, const BYTE * c_pbMem)
{
	if (!c_pbMem || iSize < 18)
		return false;

	if (iSize >= 8 &&
		(unsigned char)c_pbMem[0] == 0x89 &&
		c_pbMem[1] == 'P' && c_pbMem[2] == 'N' && c_pbMem[3] == 'G')
		return false;

	if (iSize >= 3 &&
		(unsigned char)c_pbMem[0] == 0xFF &&
		(unsigned char)c_pbMem[1] == 0xD8)
		return false;

	memcpy(&m_Header, c_pbMem, 18);

	if (m_Header.width < 1 || m_Header.height < 1 ||
		m_Header.width > 4096 || m_Header.height > 4096)
		return false;

	if (m_Header.imgType != 1 && m_Header.imgType != 2 && m_Header.imgType != 3 &&
		m_Header.imgType != 9 && m_Header.imgType != 10 && m_Header.imgType != 11)
		return false;

	if (m_Header.colorBits != 8 && m_Header.colorBits != 16 &&
		m_Header.colorBits != 24 && m_Header.colorBits != 32)
		return false;

	c_pbMem += 18;
	iSize -= 18;

	CImage::Create(m_Header.width, m_Header.height);
	if (IsEmpty())
		return false;

	UINT hxw = m_Header.width * m_Header.height;
	BYTE r, g, b, a;
	DWORD i;

	DWORD * pdwDest = GetBasePointer();
	if (!pdwDest)
		return false;

	// Zero so rejected/partial loads never upload garbage (TV static on UI boards).
	memset(pdwDest, 0, hxw * sizeof(DWORD));

	if (m_Header.idLen > 0)
	{
		if (iSize < (int)(unsigned char)m_Header.idLen)
			return false;
		c_pbMem += (unsigned char)m_Header.idLen;
		iSize -= (unsigned char)m_Header.idLen;
	}

	DWORD palette[256];
	memset(palette, 0, sizeof(palette));
	const bool bHasPalette = (m_Header.palType == 1 && m_Header.colorCount > 0);
	if (bHasPalette)
	{
		const int entryBytes = ((unsigned char)m_Header.palEntrySize + 7) / 8;
		const int palBytes = (int)m_Header.colorCount * entryBytes;
		if (m_Header.colorCount > 256 || entryBytes < 1 || entryBytes > 4 || iSize < palBytes)
			return false;

		for (WORD pi = 0; pi < m_Header.colorCount; ++pi)
		{
			BYTE pr = 0, pg = 0, pb = 0, pa = 0xff;
			if (entryBytes == 2)
			{
				WORD w;
				memcpy(&w, c_pbMem, 2);
				c_pbMem += 2;
				pb = (BYTE)((w & 0x1F) << 3);
				pg = (BYTE)(((w >> 5) & 0x1F) << 3);
				pr = (BYTE)(((w >> 10) & 0x1F) << 3);
				pa = (w & 0x8000) ? 0xff : 0xff;
			}
			else if (entryBytes == 3)
			{
				pb = c_pbMem[0]; pg = c_pbMem[1]; pr = c_pbMem[2];
				c_pbMem += 3;
			}
			else
			{
				pb = c_pbMem[0]; pg = c_pbMem[1]; pr = c_pbMem[2]; pa = c_pbMem[3];
				c_pbMem += 4;
			}
			palette[pi] = (pa << 24) | (pr << 16) | (pg << 8) | pb;
		}
		iSize -= palBytes;
	}

	switch (m_Header.imgType)
	{
		case 1: // Uncompressed paletted (border_o UI TGAs)
			{
				if (!bHasPalette || m_Header.colorBits != 8)
					return false;
				if (iSize < (int)hxw)
					return false;
				for (i = 0; i < hxw; ++i)
				{
					BYTE idx = (BYTE)*(c_pbMem++);
					pdwDest[i] = palette[idx];
				}
				iSize -= (int)hxw;
			}
			break;

		case 9: // RLE paletted
			{
				if (!bHasPalette || m_Header.colorBits != 8)
					return false;
				i = 0;
				while (i < hxw)
				{
					if (iSize < 1)
						return false;
					BYTE rle = (BYTE)*(c_pbMem++); --iSize;
					if (rle < 0x80)
					{
						rle++;
						while (rle && i < hxw)
						{
							if (iSize < 1)
								return false;
							BYTE idx = (BYTE)*(c_pbMem++); --iSize;
							pdwDest[i++] = palette[idx];
							--rle;
						}
					}
					else
					{
						rle -= 127;
						if (iSize < 1)
							return false;
						BYTE idx = (BYTE)*(c_pbMem++); --iSize;
						DWORD color = palette[idx];
						while (rle && i < hxw)
						{
							pdwDest[i++] = color;
							--rle;
						}
					}
				}
			}
			break;

		case 3:	// ???��? ??? ?? (1bytes per pixel, ???? ?????)
			{
				for (i = 0; i < hxw; ++i)
				{
					a = (char) *(c_pbMem++);
					pdwDest[i] = (a << 24) | (a << 16) | (a << 8) | a;
				}
			}
			break;

		case 2:	// ???? ??? TGA
			{
				if (m_Header.colorBits == 16)	// 16bit
				{
					for (i = 0; i < hxw; ++i)
					{
						WORD w;

						memcpy(&w, c_pbMem, sizeof(WORD));
						c_pbMem += sizeof(WORD);
						iSize -= sizeof(WORD);

						b = (BYTE) (w & 0x1F);
						g = (BYTE) ((w >> 5) & 0x1F);
						r = (BYTE) ((w >> 10) & 0x1F);

						b <<= 3;
						g <<= 3;
						r <<= 3;
						a = 0xff;

						pdwDest[i] = (a << 24) | (r << 16) | (g << 8) | b;
					}
				}
				else if (m_Header.colorBits == 24)	// 24bit
				{
					for (i = 0; i < hxw; ++i)
					{
						r = (BYTE) *(c_pbMem++); --iSize;
						g = (BYTE) *(c_pbMem++); --iSize;
						b = (BYTE) *(c_pbMem++); --iSize;
						a = 0xff;

						pdwDest[i] = (a << 24) | (r << 16) | (g << 8) | b;
					}
				}
				else if (m_Header.colorBits == 32)	// 32bit
				{
					int size = GetWidth();
					size *= GetHeight() * 4;

					memcpy(pdwDest, c_pbMem, size);
					c_pbMem += size;
					iSize -= size;
				}
			}
			break;

		case 10: // ???? ?? TGA (RLE)
			{
				BYTE rle;

				if (m_Header.colorBits == 24)
				{
					i = 0;
					while (i < hxw)
					{
						rle = (BYTE) *(c_pbMem++); --iSize;

						if (rle < 0x80)	// ???? ??? ??
						{
							rle++;

							while (rle)
							{
								b = (BYTE) *(c_pbMem++); --iSize;
								g = (BYTE) *(c_pbMem++); --iSize;
								r = (BYTE) *(c_pbMem++); --iSize;
								a = 0xff;
								pdwDest[i++] = (a << 24) | (r << 16) | (g << 8) | b;

								if (i > hxw)
								{
									assert(!"RLE overflow");
									printf("RLE overflow");
									return false;
								}
								--rle;
							}
						}
						else
						{
							// ???? ?? ??
							rle -= 127;

							b = (BYTE) *(c_pbMem++); --iSize;
							g = (BYTE) *(c_pbMem++); --iSize;
							r = (BYTE) *(c_pbMem++); --iSize;
							a = 0xff;

							while (rle)
							{
								pdwDest[i++] = (a << 24) | (r << 16) | (g << 8) | b;

								if (i > hxw)
								{
									assert(!"RLE overflow");
									printf("RLE overflow");
									return false;
								}
								--rle;
							}
						}
					}
				}
				else if (m_Header.colorBits == 32)
				{
					i = 0;
					while (i < hxw)
					{
						rle = (BYTE) *(c_pbMem++); --iSize;

						if (rle < 0x80)
						{
							rle++;

							while (rle)
							{
								b = (BYTE) *(c_pbMem++); --iSize;
								g = (BYTE) *(c_pbMem++); --iSize;
								r = (BYTE) *(c_pbMem++); --iSize;
								a = (BYTE) *(c_pbMem++); --iSize;
								pdwDest[i++] = (a << 24) | (r << 16) | (g << 8) | b;

								if (i > hxw)
								{
									assert(!"RLE overflow");
									printf("RLE overflow");
									return false;
								}
								--rle;
							}
						}
						else
						{
							rle -= 127;

							b = (BYTE) *(c_pbMem++); --iSize;
							g = (BYTE) *(c_pbMem++); --iSize;
							r = (BYTE) *(c_pbMem++); --iSize;
							a = (BYTE) *(c_pbMem++); --iSize;

							while (rle)
							{
								pdwDest[i++] = (a << 24) | (r << 16) | (g << 8) | b;

								if (i > hxw)
								{
									assert(!"RLE overflow");
									printf("RLE overflow");
									return false;
								}

								--rle;
							}
						}
					}
				}
			}
			break;
	}

	if (!(m_Header.desc & 0x20))
	{
		FlipTopToBottom();
	}

	return true;
}

bool CTGAImage::LoadFromDiskFile(const char * c_szFileName)
{
	CMappedFile file;

	const BYTE * c_pbMap;

	if (!file.Create(c_szFileName, (const void **) &c_pbMap, 0, 0))
		return false;

	return LoadFromMemory(file.Size(), c_pbMap);
}

int CTGAImage::GetRLEPixelCount(const DWORD * data)
{
    int r = 0;
	DWORD pixel;

    r = 1;

    if (data >= m_pdwEndPtr)
        return 0;

	pixel = *data;

    while ((r < 127) && (data < m_pdwEndPtr))
    {
		if (pixel != *(++data))
			return r;

        r++;
    }

	return r;
}

int CTGAImage::GetRawPixelCount(const DWORD * data)
{
    int i = 0;

    if (data >= m_pdwEndPtr)
        return 0;

    while ((data < m_pdwEndPtr) && (i < 127))
    {
		int rle = GetRLEPixelCount(data);

		if (rle >= 4)
			break;

        data++;
        i++;
    }

    return i;
}

void CTGAImage::SetCompressed(bool isCompress)
{
	if (isCompress)
		m_Header.imgType = 10;
	else
		m_Header.imgType = 2;
}

void CTGAImage::SetAlphaChannel(bool isExist)
{
	if (isExist)
		m_Header.desc |= 0x08;
	else
		m_Header.desc &= ~0x08;
}

bool CTGAImage::SaveToDiskFile(const char* c_szFileName)
{
	FILE * fp = fopen(c_szFileName, "wb");

	if (!fp)
		return false;

	fwrite(&m_Header, 18, 1, fp);

	if (m_Header.imgType == 10)	// RLE ???????? ????
	{
		DWORD * data = GetBasePointer();

		while (data < m_pdwEndPtr)
		{
			int rle = GetRLEPixelCount(data);

			if (rle < 4)
			{
				int raw = GetRawPixelCount(data);

				if (raw == 0)
					break;

				fputc(raw - 1, fp);

				while (raw)
				{
					fwrite(data, sizeof(DWORD), 1, fp);
					data++;
					raw--;
				}
			}
			else
			{
				fputc((rle - 1) | 0x80, fp);
				fwrite(data, sizeof(DWORD), 1, fp);
				data += rle;
			}
		}
	}
	else
	{
		int size = GetWidth();
		size *= GetHeight() * 4;
		fwrite(GetBasePointer(), size, 1, fp);
	}

	fclose(fp);
	return true;
}

TGA_HEADER & CTGAImage::GetHeader()
{
	return m_Header;
}
