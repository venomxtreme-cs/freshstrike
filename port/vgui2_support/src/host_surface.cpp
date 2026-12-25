#include "host_surface.h"
#include "host_font.h"

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vgui2_log.h"

using vgui2::VPANEL;
using vgui2::HFont;
using vgui2::HCursor;
using vgui2::HTexture;

static inline float InterpTCoord( float val, float mins, float maxs, float tMin, float tMax )
{
	float flPercent;
	if( mins != maxs )
		flPercent = ( float )( val - mins ) / ( maxs - mins );
	else
		flPercent = 0.5f;
	return tMin + ( tMax - tMin ) * flPercent;
}

HostSurface::HostSurface()
{
	_embeddedPanel = 0;
	_translateX = _translateY = 0;
	_scissorLeft = _scissorTop = _scissorRight = _scissorBottom = 0;
	for( int i = 0; i < 4; i++ )
	{
		_drawColor[i] = 255;
		_drawTextColor[i] = 255;
		_surfaceBounds[i] = 0;
	}
	memset( &_screeninfo, 0, sizeof( _screeninfo ));
	_screeninfo.iSize = sizeof( _screeninfo );
	_drawTextPos[0] = _drawTextPos[1] = 0;
	_currentFont = 0;
	_currentTexture = 0;
	_restrictedPanel = 0;
	_modalPanel = 0;
	_currentCursor = 0;
	_cursorLocked = false;
	_needMouse = true;
	_needKB = true;
	_ignoreMouseVisCalc = false;
	_allowJavaScript = false;
	_translateExtendedKeys = true;
	_alphaMul = 1.0f;
	strncpy( _language, "english", sizeof( _language ));
	_language[sizeof( _language ) - 1] = 0;

	FontRecord dummy = {};
	_fonts.clear();
	_fonts.push_back( dummy );
	_nextFont = 1;
	_panelTreeDumped = false;
	_paintCalls = 0;
	_paintTraverseCalls = 0;
	_filledRectDraws = 0;
	_filledRectSkips = 0;
	_texturedRectDraws = 0;
	_texturedRectSkips = 0;
	_textDrawCalls = 0;
	_textCallbackMissing = 0;
	_texFileAttempts = 0;
	_texFileOk = 0;
	_texFileFail = 0;
	_texFileLogCount = 0;
	_texFileNames.clear();
	_texRgbaUploads = 0;
	_texRgbaLogCount = 0;
	_fontCreateCount = 0;
	_glyphSetLogCount = 0;
	_customFontLogCount = 0;
	_loggedScreenW = -1;
	_loggedScreenH = -1;
	_loggedCharH = -1;

	_uiScale = 1.0f;
	_logicalWidth = 0;
	_logicalHeight = 0;
	_fontRenderer = new HostFontRenderer();
	_ttfLogged = false;
}

HostSurface::~HostSurface()
{
	delete _fontRenderer;
	_fontRenderer = nullptr;
}

HostSurface *HostSurface_Create( void )
{
	return new HostSurface();
}

void HostSurface::Init( VPANEL embeddedPanel )
{
	if( g_host.engfuncs && g_host.engfuncs->pfnGetScreenInfo )
	{
		goldsrc::SCREENINFO info;
		memset( &info, 0, sizeof( info ));
		info.iSize = sizeof( info );
		g_host.engfuncs->pfnGetScreenInfo( &info );
		SetScreenInfo( &info );
		if( _logicalWidth <= 0 || _logicalHeight <= 0 )
			SetScreenInfo( nullptr );
	}
	else
	{
		_screeninfo.iWidth = g_host.width;
		_screeninfo.iHeight = g_host.height;
		SetScreenInfo( &_screeninfo );
	}

	if( _logicalWidth > 0 && _logicalHeight > 0 )
		SetScreenBounds( 0, 0, _logicalWidth, _logicalHeight );
	else
		SetScreenBounds( 0, 0, g_host.width, g_host.height );

	SetEmbeddedPanel( embeddedPanel );
}

void HostSurface::SetScreenBounds( int x, int y, int wide, int tall )
{
	_surfaceBounds[0] = x;
	_surfaceBounds[1] = y;
	_surfaceBounds[2] = wide;
	_surfaceBounds[3] = tall;
}

void HostSurface::GetLogicalScreenSize( int &wide, int &tall ) const
{
	wide = _logicalWidth;
	tall = _logicalHeight;
	if( wide <= 0 || tall <= 0 )
	{
		wide = _screeninfo.iWidth > 0 ? _screeninfo.iWidth : g_host.width;
		tall = _screeninfo.iHeight > 0 ? _screeninfo.iHeight : g_host.height;
	}
}

void HostSurface::SetScreenInfo( const goldsrc::SCREENINFO *scrinfo )
{
	if( scrinfo && scrinfo != &_screeninfo )
	{
		size_t n = (size_t)scrinfo->iSize;
		if( n == 0 || n > sizeof( _screeninfo ))
			n = sizeof( _screeninfo );
		memcpy( &_screeninfo, scrinfo, n );
	}

	int physW = _screeninfo.iWidth;
	int physH = _screeninfo.iHeight;
	if( physW <= 0 || physH <= 0 )
	{
		physW = g_host.width;
		physH = g_host.height;
		if( physW > 0 && _screeninfo.iWidth <= 0 )
			_screeninfo.iWidth = physW;
		if( physH > 0 && _screeninfo.iHeight <= 0 )
			_screeninfo.iHeight = physH;
	}

	if( physW > 0 && physH > 0 )
	{
		float newScale = (float)physH / 660.0f;
		if( newScale < 0.25f )
			newScale = 1.0f;

		int logW = (int)lround((float)physW / newScale );
		int logH = (int)lround((float)physH / newScale );
		if( logW < 1 ) logW = 1;
		if( logH < 1 ) logH = 1;

		bool changed = ( logW != _logicalWidth || logH != _logicalHeight ||
			fabsf( newScale - _uiScale ) > 0.0001f );
		_uiScale = newScale;
		_logicalWidth = logW;
		_logicalHeight = logH;
		if( _fontRenderer )
			_fontRenderer->Reset( _uiScale );

		/* Keep the shared metrics in sync for input and glue code. */
		g_host.uiScale = _uiScale;
		g_host.logicalWidth = _logicalWidth;
		g_host.logicalHeight = _logicalHeight;

		if( changed )
		{
			_loggedScreenW = -1;
			_loggedScreenH = -1;
			_loggedCharH = -1;
		}
	}

	if( _screeninfo.iWidth != _loggedScreenW || _screeninfo.iHeight != _loggedScreenH || _screeninfo.iCharHeight != _loggedCharH )
	{
		_loggedScreenW = _screeninfo.iWidth;
		_loggedScreenH = _screeninfo.iHeight;
		_loggedCharH = _screeninfo.iCharHeight;
		NkLog( "screeninfo: %dx%d logical=%dx%d scale=%.4f charH=%d wSp=%d wA=%d w0=%d flags=0x%x",
			_screeninfo.iWidth, _screeninfo.iHeight, _logicalWidth, _logicalHeight, _uiScale,
			_screeninfo.iCharHeight, _screeninfo.charWidths[' '], _screeninfo.charWidths['A'],
			_screeninfo.charWidths['0'], _screeninfo.iFlags );
	}
}

void HostSurface::Shutdown()
{
}

void HostSurface::RunFrame()
{
}

VPANEL HostSurface::GetEmbeddedPanel()
{
	return _embeddedPanel;
}

void HostSurface::SetEmbeddedPanel( VPANEL panel )
{
	_embeddedPanel = panel;
}

void HostSurface::SetupPaintState( const PaintState &state )
{
	_translateX = state.translateX;
	_translateY = state.translateY;
	_scissorLeft = state.scissorLeft;
	_scissorTop = state.scissorTop;
	_scissorRight = state.scissorRight;
	_scissorBottom = state.scissorBottom;
}

void HostSurface::PushMakeCurrent( VPANEL panel, bool useInsets )
{
	if( !g_host.ipanel )
		return;

	int inSets[4] = { 0, 0, 0, 0 };
	int absExtents[4] = { 0, 0, 0, 0 };
	int clipRect[4] = { 0, 0, 0, 0 };
	int wide = 0, tall = 0;

	if( useInsets )
		g_host.ipanel->GetInset( panel, inSets[0], inSets[1], inSets[2], inSets[3] );

	g_host.ipanel->GetAbsPos( panel, absExtents[0], absExtents[1] );
	g_host.ipanel->GetSize( panel, wide, tall );
	absExtents[2] = absExtents[0] + wide;
	absExtents[3] = absExtents[1] + tall;
	g_host.ipanel->GetClipRect( panel, clipRect[0], clipRect[1], clipRect[2], clipRect[3] );

	PaintState state;
	state.panel = panel;
	state.translateX = inSets[0] + absExtents[0] - _surfaceBounds[0];
	state.translateY = inSets[1] + absExtents[1] - _surfaceBounds[1];
	state.scissorLeft = clipRect[0] - _surfaceBounds[0];
	state.scissorTop = clipRect[1] - _surfaceBounds[1];
	state.scissorRight = clipRect[2] - _surfaceBounds[0];
	state.scissorBottom = clipRect[3] - _surfaceBounds[1];

	_paintStack.push_back( state );
	SetupPaintState( state );
}

void HostSurface::PopMakeCurrent( VPANEL panel )
{
	(void)panel;
	if( _paintStack.empty() )
		return;
	_paintStack.pop_back();
	if( !_paintStack.empty() )
		SetupPaintState( _paintStack.back() );
}

void HostSurface::InitVertex( vpoint_t &vertex, int x, int y, float u, float v )
{
	vertex.point[0] = ( float )( x + _translateX );
	vertex.point[1] = ( float )( y + _translateY );
	vertex.coord[0] = u;
	vertex.coord[1] = v;
}

void HostSurface::EmitQuad( const vpoint_t &ul, const vpoint_t &lr )
{
	if( !g_host.haveDrawApi || !g_host.drawApi.DrawQuad )
		return;
	vpoint_t a = ul;
	vpoint_t b = lr;
	a.point[0] *= _uiScale;
	a.point[1] *= _uiScale;
	b.point[0] *= _uiScale;
	b.point[1] *= _uiScale;
	g_host.drawApi.DrawQuad( &a, &b );
}

bool HostSurface::ClipRect( const vpoint_t &inUL, const vpoint_t &inLR, vpoint_t *pOutUL, vpoint_t *pOutLR )
{
	if( _scissorLeft > inUL.point[0] )
		pOutUL->point[0] = ( float )_scissorLeft;
	else
		pOutUL->point[0] = inUL.point[0];

	if( _scissorRight <= inLR.point[0] )
		pOutLR->point[0] = ( float )_scissorRight;
	else
		pOutLR->point[0] = inLR.point[0];

	if( _scissorTop > inUL.point[1] )
		pOutUL->point[1] = ( float )_scissorTop;
	else
		pOutUL->point[1] = inUL.point[1];

	if( _scissorBottom <= inLR.point[1] )
		pOutLR->point[1] = ( float )_scissorBottom;
	else
		pOutLR->point[1] = inLR.point[1];

	if(( pOutUL->point[0] > pOutLR->point[0] ) || ( pOutUL->point[1] > pOutLR->point[1] ))
		return false;

	pOutUL->coord[0] = InterpTCoord( pOutUL->point[0], inUL.point[0], inLR.point[0], inUL.coord[0], inLR.coord[0] );
	pOutLR->coord[0] = InterpTCoord( pOutLR->point[0], inUL.point[0], inLR.point[0], inUL.coord[0], inLR.coord[0] );
	pOutUL->coord[1] = InterpTCoord( pOutUL->point[1], inUL.point[1], inLR.point[1], inUL.coord[1], inLR.coord[1] );
	pOutLR->coord[1] = InterpTCoord( pOutLR->point[1], inUL.point[1], inLR.point[1], inUL.coord[1], inLR.coord[1] );
	return true;
}

void HostSurface::DrawSetColor( int r, int g, int b, int a )
{
	_drawColor[0] = r;
	_drawColor[1] = g;
	_drawColor[2] = b;
	_drawColor[3] = 255 - a;
}

void HostSurface::DrawSetColor( Color col )
{
	col.GetColor( _drawColor[0], _drawColor[1], _drawColor[2], _drawColor[3] );
	_drawColor[3] = 255 - _drawColor[3];
}

void HostSurface::DrawFilledRect( int x0, int y0, int x1, int y1 )
{
	if( _drawColor[3] >= 255 )
	{
		_filledRectSkips++;
		return;
	}
	if( !g_host.haveDrawApi )
	{
		_filledRectSkips++;
		return;
	}

	vpoint_t rect[2], clipped[2];
	InitVertex( rect[0], x0, y0, 0, 0 );
	InitVertex( rect[1], x1, y1, 0, 0 );
	if( !ClipRect( rect[0], rect[1], &clipped[0], &clipped[1] ))
	{
		_filledRectSkips++;
		return;
	}

	_filledRectDraws++;
	if( g_host.drawApi.SetupDrawingRect )
		g_host.drawApi.SetupDrawingRect( _drawColor );
	if( g_host.drawApi.EnableTexture )
		g_host.drawApi.EnableTexture( false );
	EmitQuad( clipped[0], clipped[1] );
	if( g_host.drawApi.EnableTexture )
		g_host.drawApi.EnableTexture( true );
}

void HostSurface::DrawOutlinedRect( int x0, int y0, int x1, int y1 )
{
	if( _drawColor[3] >= 255 )
		return;
	DrawFilledRect( x0, y0, x1, y0 + 1 );
	DrawFilledRect( x0, y1 - 1, x1, y1 );
	DrawFilledRect( x0, y0 + 1, x0 + 1, y1 - 1 );
	DrawFilledRect( x1 - 1, y0 + 1, x1, y1 - 1 );
}

void HostSurface::DrawLine( int x0, int y0, int x1, int y1 )
{
	(void)x0; (void)y0; (void)x1; (void)y1;
}

void HostSurface::DrawPolyLine( int *px, int *py, int numPoints )
{
	(void)px; (void)py; (void)numPoints;
}

void HostSurface::DrawSetTextFont( HFont font )
{
	_currentFont = font;
}

void HostSurface::DrawSetTextColor( int r, int g, int b, int a )
{
	_drawTextColor[0] = r;
	_drawTextColor[1] = g;
	_drawTextColor[2] = b;
	_drawTextColor[3] = a;
}

void HostSurface::DrawSetTextColor( Color col )
{
	col.GetColor( _drawTextColor[0], _drawTextColor[1], _drawTextColor[2], _drawTextColor[3] );
}

void HostSurface::DrawSetTextPos( int x, int y )
{
	_drawTextPos[0] = x;
	_drawTextPos[1] = y;
}

void HostSurface::DrawGetTextPos( int &x, int &y )
{
	x = _drawTextPos[0];
	y = _drawTextPos[1];
}

void HostSurface::DrawPrintText( const wchar_t *text, int textLen )
{
	if( !text || textLen <= 0 )
		return;

	// Rasterize every glyph needed by this run first, then upload the atlas once.
	// Otherwise DrawTtfGlyph would trigger a full atlas upload for each new glyph.
	if( TtfReady() && _fontRenderer && _drawTextColor[3] > 0 )
	{
		int face = HOST_FONT_FACE_SANS;
		int weight = 400;
		if( _currentFont > 0 && (size_t)_currentFont < _fonts.size() && _fonts[(size_t)_currentFont].hasGlyph )
		{
			face = FaceForFontName( _fonts[(size_t)_currentFont].name );
			weight = _fonts[(size_t)_currentFont].weight;
		}
		int px = FontPixelHeight( _currentFont );

		_fontRenderer->GetGlyph((HostFontFace)face, px, weight, ' ' );
		_fontRenderer->GetGlyph((HostFontFace)face, px, weight, '?' );
		for( int i = 0; i < textLen; ++i )
		{
			uint32_t cp = (uint32_t)text[i];
			if( cp > 0x10FFFF )
				cp = '?';
			if( cp >= 32 && cp != 127 && cp != '\t' )
				_fontRenderer->GetGlyph((HostFontFace)face, px, weight, cp );
		}
		_fontRenderer->UploadIfDirty();
	}

	for( int i = 0; i < textLen; ++i )
		DrawUnicodeChar( text[i] );
}

void HostSurface::DrawUnicodeChar( wchar_t wch )
{
	if( TtfReady())
	{
		DrawTtfGlyph( wch, true );
		return;
	}

	_textDrawCalls++;
	if( !g_host.engfuncs || !g_host.engfuncs->pfnVGUI2DrawCharacterAdd )
	{
		_textCallbackMissing++;
		return;
	}
	g_host.engfuncs->pfnVGUI2DrawCharacterAdd(
		_drawTextPos[0] + _translateX,
		_drawTextPos[1] + _translateY,
		(int)wch,
		_drawTextColor[0], _drawTextColor[1], _drawTextColor[2],
		(unsigned int)_currentFont );
	_drawTextPos[0] += CharWidthFor( _currentFont, (int)wch );
}

void HostSurface::DrawUnicodeCharAdd( wchar_t wch )
{
	if( TtfReady())
	{
		DrawTtfGlyph( wch, false );
		return;
	}

	_textDrawCalls++;
	if( !g_host.engfuncs || !g_host.engfuncs->pfnVGUI2DrawCharacterAdd )
	{
		_textCallbackMissing++;
		return;
	}
	g_host.engfuncs->pfnVGUI2DrawCharacterAdd(
		_drawTextPos[0] + _translateX,
		_drawTextPos[1] + _translateY,
		(int)wch,
		_drawTextColor[0], _drawTextColor[1], _drawTextColor[2],
		(unsigned int)_currentFont );
}

void HostSurface::DrawFlushText()
{
}

/*
 * Minimal BMP reader for the VGUI2 surface.
 *
 * Stock CS/Valve spray logos are 8-bit indexed uncompressed BMPs, and the
 * logo remapper writes the same shape, while the engine's COM_LoadFile path
 * used by DrawSetTextureFile does not decode BMP to RGBA for us. Supported:
 * uncompressed (BI_RGB) 8-bit palette, 24-bit BGR and 32-bit BGRA. Rows are
 * normalized to top-down RGBA, matching HostDecodeTGA.
 */
static unsigned int HostReadLE16( const unsigned char *p )
{
	return ( unsigned int )p[0] | (( unsigned int )p[1] << 8 );
}

static unsigned int HostReadLE32( const unsigned char *p )
{
	return ( unsigned int )p[0] | (( unsigned int )p[1] << 8 ) |
		(( unsigned int )p[2] << 16 ) | (( unsigned int )p[3] << 24 );
}

static unsigned char *HostDecodeBMP( const unsigned char *data, int size, int &outWide, int &outTall )
{
	outWide = outTall = 0;

	if( !data || size < 54 || data[0] != 'B' || data[1] != 'M' )
		return nullptr;

	const unsigned int pixelOffset = HostReadLE32( data + 10 );
	const unsigned int dibSize = HostReadLE32( data + 14 );
	if( dibSize < 40 || dibSize > ( unsigned int )( size - 14 ))
		return nullptr;

	const int wide = ( int )HostReadLE32( data + 18 );
	const int rawHeight = ( int )HostReadLE32( data + 22 );
	const unsigned int bpp = HostReadLE16( data + 28 );
	const unsigned int compression = HostReadLE32( data + 30 );
	const unsigned int colorsUsed = HostReadLE32( data + 46 );

	if( wide <= 0 || wide > 8192 || rawHeight == 0 || rawHeight > 8192 || rawHeight < -8192 )
		return nullptr;
	if( compression != 0 ) // BI_RGB only
		return nullptr;
	if( bpp != 8 && bpp != 24 && bpp != 32 )
		return nullptr;
	if( pixelOffset < 14 + dibSize || pixelOffset >= ( unsigned int )size )
		return nullptr;

	const int tall = rawHeight < 0 ? -rawHeight : rawHeight;
	const bool topDown = rawHeight < 0;
	unsigned char palette[256][4];
	memset( palette, 0, sizeof( palette ));

	if( bpp == 8 )
	{
		if( colorsUsed > 256 )
			return nullptr;

		const unsigned int paletteCount = colorsUsed ? colorsUsed : 256;
		const unsigned int paletteStart = 14 + dibSize;
		const size_t paletteBytes = ( size_t )paletteCount * 4;

		if( paletteStart > pixelOffset || paletteBytes > pixelOffset - paletteStart ||
		    paletteBytes > ( size_t )size - paletteStart )
			return nullptr;

		for( unsigned int i = 0; i < paletteCount; i++ )
		{
			const unsigned char *entry = data + paletteStart + ( size_t )i * 4;
			palette[i][0] = entry[2]; // R
			palette[i][1] = entry[1]; // G
			palette[i][2] = entry[0]; // B
			palette[i][3] = 255;
		}
	}

	const size_t stride = ((( size_t )wide * bpp + 31 ) / 32 ) * 4;
	if( stride == 0 || pixelOffset > ( unsigned int )size ||
	    stride > ( size_t )size - pixelOffset ||
	    ( size_t )tall > (( size_t )size - pixelOffset ) / stride )
		return nullptr;

	const size_t total = ( size_t )wide * tall;
	unsigned char *rgba = ( unsigned char * )malloc( total * 4 );
	if( !rgba )
		return nullptr;

	for( int y = 0; y < tall; y++ )
	{
		const int srcY = topDown ? y : tall - 1 - y;
		const unsigned char *row = data + pixelOffset + ( size_t )srcY * stride;
		unsigned char *dstRow = rgba + ( size_t )y * wide * 4;

		for( int x = 0; x < wide; x++ )
		{
			unsigned char r, g, b, a = 255;

			if( bpp == 8 )
			{
				const unsigned int index = row[x];
				r = palette[index][0];
				g = palette[index][1];
				b = palette[index][2];
			}
			else if( bpp == 24 )
			{
				const unsigned char *px = row + ( size_t )x * 3;
				b = px[0]; g = px[1]; r = px[2];
			}
			else
			{
				const unsigned char *px = row + ( size_t )x * 4;
				b = px[0]; g = px[1]; r = px[2];
			}

			unsigned char *dst = dstRow + ( size_t )x * 4;
			dst[0] = r; dst[1] = g; dst[2] = b; dst[3] = a;
		}
	}

	outWide = wide;
	outTall = tall;
	return rgba;
}

/*
 * Minimal TGA reader for the VGUI2 surface.
 *
 * The engine's imagelib is not exported to support modules, so the host has to
 * decode the image formats VGUI2 resources actually use and hand RGBA to the
 * engine's UploadTexture callback.  Supported: uncompressed/RLE true-color
 * (24/32-bit), colormapped (8-bit index, 24/32-bit palette) and grayscale
 * (8/16-bit).  Rows are normalized to top-down, matching what the engine's
 * Image_LoadTGA produces for the same file.
 */
static unsigned char *HostDecodeTGA( const unsigned char *data, int size, int &outWide, int &outTall )
{
	const unsigned char *end = data + size;
	const unsigned char *p = data;
	int idLength, cmapType, imageType, cmapFirst, cmapLength, cmapBits;
	int wide, tall, pixelBits, attributes;

	outWide = outTall = 0;

	if( !data || size < 18 )
		return nullptr;

	idLength    = p[0];
	cmapType    = p[1];
	imageType   = p[2];
	cmapFirst   = p[3] | ( p[4] << 8 );
	cmapLength  = p[5] | ( p[6] << 8 );
	cmapBits    = p[7];
	wide        = p[12] | ( p[13] << 8 );
	tall        = p[14] | ( p[15] << 8 );
	pixelBits   = p[16];
	attributes  = p[17];
	p += 18;

	if( wide <= 0 || tall <= 0 || wide > 8192 || tall > 8192 )
		return nullptr;

	if( idLength > 0 )
	{
		p += idLength;
		if( p > end )
			return nullptr;
	}

	if( imageType != 1 && imageType != 2 && imageType != 3 &&
	    imageType != 9 && imageType != 10 && imageType != 11 )
		return nullptr;

	unsigned char palette[256][4];
	memset( palette, 0, sizeof( palette ));

	if( cmapType == 1 )
	{
		int entryBytes = ( cmapBits + 7 ) / 8;

		if( entryBytes < 3 || entryBytes > 4 )
			return nullptr;
		if( ( size_t )( end - p ) < ( size_t )cmapLength * entryBytes )
			return nullptr;

		for( int i = 0; i < cmapLength; i++ )
		{
			int index = cmapFirst + i;

			if( index >= 0 && index < 256 )
			{
				palette[index][0] = p[2];
				palette[index][1] = p[1];
				palette[index][2] = p[0];
				palette[index][3] = entryBytes == 4 ? p[3] : 255;
			}
			p += entryBytes;
		}
	}

	if(( imageType == 1 || imageType == 9 ) && pixelBits != 8 )
		return nullptr;
	if(( imageType == 2 || imageType == 10 ) && pixelBits != 24 && pixelBits != 32 )
		return nullptr;
	if(( imageType == 3 || imageType == 11 ) && pixelBits != 8 && pixelBits != 16 )
		return nullptr;

	const int total = wide * tall;
	unsigned char *rgba = ( unsigned char * )malloc( ( size_t )total * 4 );

	if( !rgba )
		return nullptr;

	auto readPixel = [&]( unsigned char &r, unsigned char &g, unsigned char &b, unsigned char &a ) -> bool
	{
		if( imageType == 1 || imageType == 9 )
		{
			if( p >= end )
				return false;
			int index = *p++;
			r = palette[index][0];
			g = palette[index][1];
			b = palette[index][2];
			a = palette[index][3];
		}
		else if( imageType == 2 || imageType == 10 )
		{
			if( pixelBits == 32 )
			{
				if( p + 4 > end )
					return false;
				b = p[0]; g = p[1]; r = p[2]; a = p[3];
				p += 4;
			}
			else
			{
				if( p + 3 > end )
					return false;
				b = p[0]; g = p[1]; r = p[2]; a = 255;
				p += 3;
			}
		}
		else
		{
			if( pixelBits == 16 )
			{
				if( p + 2 > end )
					return false;
				r = g = b = p[0]; a = p[1];
				p += 2;
			}
			else
			{
				if( p >= end )
					return false;
				r = g = b = *p++; a = 255;
			}
		}
		return true;
	};

	const bool compressed = ( imageType >= 9 );
	int pixel = 0;

	while( pixel < total )
	{
		int run = 1;
		bool rle = false;

		if( compressed )
		{
			if( p >= end )
			{
				free( rgba );
				return nullptr;
			}
			int packet = *p++;
			run = 1 + ( packet & 0x7f );
			rle = ( packet & 0x80 ) != 0;
		}

		if( rle )
		{
			unsigned char r, g, b, a;

			if( !readPixel( r, g, b, a ))
			{
				free( rgba );
				return nullptr;
			}
			for( int i = 0; i < run && pixel < total; i++, pixel++ )
			{
				unsigned char *dst = rgba + ( size_t )pixel * 4;
				dst[0] = r; dst[1] = g; dst[2] = b; dst[3] = a;
			}
		}
		else
		{
			for( int i = 0; i < run && pixel < total; i++, pixel++ )
			{
				unsigned char r, g, b, a;

				if( !readPixel( r, g, b, a ))
				{
					free( rgba );
					return nullptr;
				}
				unsigned char *dst = rgba + ( size_t )pixel * 4;
				dst[0] = r; dst[1] = g; dst[2] = b; dst[3] = a;
			}
		}
	}

	// TGA default origin is bottom-left; UploadTexture expects top-down rows.
	if( !( attributes & 0x20 ))
	{
		for( int y = 0; y < tall / 2; y++ )
		{
			unsigned char *top = rgba + ( size_t )y * wide * 4;
			unsigned char *bottom = rgba + ( size_t )( tall - 1 - y ) * wide * 4;

			for( int x = 0; x < wide * 4; x++ )
			{
				unsigned char tmp = top[x];
				top[x] = bottom[x];
				bottom[x] = tmp;
			}
		}
	}

	outWide = wide;
	outTall = tall;
	return rgba;
}

static unsigned char *HostDecodeImage( const unsigned char *data, int size, int &outWide, int &outTall )
{
	if( data && size >= 2 && data[0] == 'B' && data[1] == 'M' )
		return HostDecodeBMP( data, size, outWide, outTall );
	return HostDecodeTGA( data, size, outWide, outTall );
}

void HostSurface::DrawSetTextureFile( int id, const char *filename, int hardwareFilter, bool forceReload )
{
	(void)hardwareFilter;

	char nameBuf[512];
	char pathBuf[512];
	const char *requested = filename;

	snprintf( nameBuf, sizeof( nameBuf ), "%s", requested ? requested : "(null)" );
	filename = nameBuf;

	if( id <= 0 || !requested || !*requested )
	{
		_texFileAttempts++;
		_texFileFail++;
		if( _texFileLogCount < 96 )
		{
			_texFileLogCount++;
			NkLog( "texfile: id=%d '%s' bad-args", id, filename );
		}
		return;
	}

	// Nothing to do when the same file is already bound to this texture id,
	// unless the caller explicitly asked for a reload.
	if( !forceReload )
	{
		auto cached = _texFileNames.find( id );
		if( cached != _texFileNames.end() && cached->second == filename )
			return;
	}

	_texFileAttempts++;
	bool doLog = ( _texFileLogCount < 96 );

	if( !g_host.haveDrawApi || !g_host.drawApi.UploadTexture )
	{
		_texFileFail++;
		if( doLog )
		{
			_texFileLogCount++;
			NkLog( "texfile: id=%d '%s' no-upload-api", id, filename );
		}
		return;
	}
	if( !g_host.engfuncs || !g_host.engfuncs->COM_LoadFile )
	{
		_texFileFail++;
		if( doLog )
		{
			_texFileLogCount++;
			NkLog( "texfile: id=%d '%s' no-load-api", id, filename );
		}
		return;
	}

	int length = 0;
	const char *loadedName = filename;
	unsigned char *data = g_host.engfuncs->COM_LoadFile( filename, 0, &length );

	if( !data && !strchr( filename, '.' ))
	{
		static const char *const kFallbackExts[] = { ".tga", ".bmp" };

		for( const char *ext : kFallbackExts )
		{
			snprintf( pathBuf, sizeof( pathBuf ), "%s%s", filename, ext );
			length = 0;
			data = g_host.engfuncs->COM_LoadFile( pathBuf, 0, &length );
			if( data )
			{
				loadedName = pathBuf;
				break;
			}
		}
	}

	if( !data || length <= 0 )
	{
		if( data && g_host.engfuncs->COM_FreeFile )
			g_host.engfuncs->COM_FreeFile( data );
		_texFileFail++;
		_texFileNames.erase( id );
		if( doLog )
		{
			_texFileLogCount++;
			NkLog( "texfile: id=%d '%s' load-fail len=%d", id, filename, length );
		}
		return;
	}

	int wide = 0, tall = 0;
	unsigned char *rgba = HostDecodeImage( data, length, wide, tall );

	if( g_host.engfuncs->COM_FreeFile )
		g_host.engfuncs->COM_FreeFile( data );

	if( !rgba )
	{
		_texFileFail++;
		_texFileNames.erase( id );
		if( doLog )
		{
			_texFileLogCount++;
			NkLog( "texfile: id=%d '%s' decode-fail len=%d", id, filename, length );
		}
		return;
	}

	g_host.drawApi.UploadTexture( id, ( const char * )rgba, wide, tall );
	free( rgba );
	_texFileOk++;
	_texFileNames[id] = filename;
	if( doLog )
	{
		_texFileLogCount++;
		NkLog( "texfile: id=%d '%s' ok len=%d dims=%dx%d", id, loadedName, length, wide, tall );
	}
}

vgui2::IHTML *HostSurface::CreateHTMLWindow( vgui2::IHTMLEvents *events, vgui2::VPANEL context )
{
	(void)events; (void)context;
	return nullptr;
}

void HostSurface::PaintHTMLWindow( vgui2::IHTML *htmlwin )
{
	(void)htmlwin;
}

void HostSurface::DeleteHTMLWindow( vgui2::IHTML *htmlwin )
{
	(void)htmlwin;
}

void HostSurface::DrawSetTextureRGBA( int id, const unsigned char *rgba, int wide, int tall, int hardwareFilter, bool forceReload )
{
	(void)hardwareFilter; (void)forceReload;

	if( id <= 0 || !rgba || wide <= 0 || tall <= 0 )
		return;
	if( g_host.haveDrawApi && g_host.drawApi.UploadTexture )
	{
		g_host.drawApi.UploadTexture( id, ( const char * )rgba, wide, tall );
		// Raw uploads supersede any image-file cache entry for this texture id.
		_texFileNames.erase( id );
		_texRgbaUploads++;
		if( _texRgbaLogCount < 8 )
		{
			_texRgbaLogCount++;
			NkLog( "texrgba: id=%d dims=%dx%d", id, wide, tall );
		}
	}
}

void HostSurface::DrawSetTexture( int id )
{
	_currentTexture = id;
	if( g_host.haveDrawApi && g_host.drawApi.BindTexture )
		g_host.drawApi.BindTexture( id );
}

void HostSurface::DrawGetTextureSize( int id, int &wide, int &tall )
{
	wide = tall = 0;
	if( !g_host.haveDrawApi || !g_host.drawApi.BindTexture || !g_host.drawApi.GetTextureSizes )
		return;
	int width = 0, height = 0;
	g_host.drawApi.BindTexture( id );
	g_host.drawApi.GetTextureSizes( &width, &height );
	g_host.drawApi.BindTexture( _currentTexture );
	wide = width;
	tall = height;
}

void HostSurface::DrawTexturedRect( int x0, int y0, int x1, int y1 )
{
	if( !g_host.haveDrawApi || !g_host.drawApi.DrawQuad )
	{
		_texturedRectSkips++;
		return;
	}

	vpoint_t rect[2], clipped[2];
	InitVertex( rect[0], x0, y0, 0, 0 );
	InitVertex( rect[1], x1, y1, 1, 1 );
	if( !ClipRect( rect[0], rect[1], &clipped[0], &clipped[1] ))
	{
		_texturedRectSkips++;
		return;
	}
	if( g_host.drawApi.SetupDrawingImage )
		g_host.drawApi.SetupDrawingImage( _drawColor );
	_texturedRectDraws++;
	EmitQuad( clipped[0], clipped[1] );
}

bool HostSurface::IsTextureIDValid( int id )
{
	return id > 0;
}

int HostSurface::CreateNewTextureID( bool procedural )
{
	(void)procedural;
	if( g_host.haveDrawApi && g_host.drawApi.GenerateTexture )
		return g_host.drawApi.GenerateTexture();
	return 0;
}

void HostSurface::DestroyTextureID( int id )
{
	(void)id;
}

bool HostSurface::IsCachedForRendering( int id, bool bSyncWait )
{
	(void)id; (void)bSyncWait;
	return false;
}

void HostSurface::CopyFrontBufferToBackBuffer()
{
}

void HostSurface::UncacheUnusedMaterials()
{
}

void HostSurface::GetScreenSize( int &wide, int &tall )
{
	wide = _logicalWidth;
	tall = _logicalHeight;
	if( wide <= 0 || tall <= 0 )
	{
		wide = _screeninfo.iWidth;
		tall = _screeninfo.iHeight;
	}
}

void HostSurface::SetAsTopMost( VPANEL panel, bool state )
{
	(void)panel; (void)state;
}

void HostSurface::BringToFront( VPANEL panel )
{
	if( !g_host.ipanel )
		return;
	g_host.ipanel->MoveToFront( panel );
	if( g_host.ipanel->IsPopup( panel ))
		MovePopupToFront( panel );
}

void HostSurface::SetForegroundWindow( VPANEL panel )
{
	BringToFront( panel );
}

void HostSurface::SetPanelVisible( VPANEL panel, bool state )
{
	(void)panel; (void)state;
}

void HostSurface::SetMinimized( VPANEL panel, bool state )
{
	if( !g_host.ipanel )
		return;
	if( state )
		g_host.ipanel->SetVisible( panel, false );
}

bool HostSurface::IsMinimized( VPANEL panel )
{
	(void)panel;
	return false;
}

void HostSurface::FlashWindow( VPANEL panel, bool state )
{
	(void)panel; (void)state;
}

void HostSurface::SetTitle( VPANEL panel, const wchar_t *title )
{
	(void)panel; (void)title;
}

void HostSurface::SetAsToolBar( VPANEL panel, bool state )
{
	(void)panel; (void)state;
}

void HostSurface::CreatePopup( VPANEL panel, bool minimised, bool showTaskbarIcon, bool disabled, bool mouseInput, bool kbInput )
{
	(void)minimised; (void)showTaskbarIcon; (void)disabled;
	if( !g_host.ipanel )
		return;
	if( !g_host.ipanel->GetParent( panel ))
		g_host.ipanel->SetParent( panel, GetEmbeddedPanel() );
	g_host.ipanel->SetPopup( panel, true );
	g_host.ipanel->SetKeyBoardInputEnabled( panel, kbInput );
	g_host.ipanel->SetMouseInputEnabled( panel, mouseInput );
	if( std::find( _popupList.begin(), _popupList.end(), panel ) == _popupList.end() )
		_popupList.push_back( panel );
}

void HostSurface::SwapBuffers( VPANEL panel )
{
	(void)panel;
}

void HostSurface::Invalidate( VPANEL panel )
{
	(void)panel;
}

void HostSurface::SetCursor( HCursor cursor )
{
	_currentCursor = cursor;
	if( g_host.haveDrawApi && g_host.drawApi.CursorSelect )
		g_host.drawApi.CursorSelect((VGUI_DefaultCursor)cursor );
}

bool HostSurface::IsCursorVisible()
{
	return _currentCursor != (HCursor)dc_none;
}

void HostSurface::ApplyChanges()
{
}

bool HostSurface::IsWithin( int x, int y )
{
	(void)x; (void)y;
	return true;
}

bool HostSurface::HasFocus()
{
	return true;
}

bool HostSurface::SupportsFeature( SurfaceFeature_e feature )
{
	return feature < ESCAPE_KEY;
}

void HostSurface::RestrictPaintToSinglePanel( VPANEL panel )
{
	_restrictedPanel = panel;
	if( g_host.input )
		g_host.input->SetAppModalSurface( panel );
}

void HostSurface::SetModalPanel( VPANEL panel )
{
	_modalPanel = panel;
}

VPANEL HostSurface::GetModalPanel()
{
	return _restrictedPanel;
}

void HostSurface::UnlockCursor()
{
	_cursorLocked = false;
}

void HostSurface::LockCursor()
{
	_cursorLocked = true;
}

void HostSurface::SetTranslateExtendedKeys( bool state )
{
	_translateExtendedKeys = state;
}

VPANEL HostSurface::GetTopmostPopup()
{
	if( !_popupList.empty() )
		return _popupList.back();
	return 0;
}

void HostSurface::SetTopLevelFocus( VPANEL subFocus )
{
	if( !g_host.ipanel )
		return;
	while( subFocus )
	{
		if( g_host.ipanel->IsPopup( subFocus ))
		{
			BringToFront( subFocus );
			break;
		}
		subFocus = g_host.ipanel->GetParent( subFocus );
	}
}

HFont HostSurface::CreateFont()
{
	HFont handle = _nextFont++;
	FontRecord rec = {};
	rec.tall = 0;
	rec.weight = 400;
	rec.flags = 0;
	rec.hasGlyph = false;
	if( (size_t)handle != _fonts.size() )
		_fonts.resize( (size_t)handle + 1 );
	_fonts[(size_t)handle] = rec;
	_fontCreateCount++;
	if( _fontCreateCount <= 48 )
		NkLog( "font: CreateFont -> %d (count=%d)", (int)handle, _fontCreateCount );
	return handle;
}

bool HostSurface::AddGlyphSetToFont( HFont font, const char *windowsFontName, int tall, int weight, int blur, int scanlines, int flags, int lowRange, int highRange )
{
	(void)blur; (void)scanlines; (void)lowRange; (void)highRange;

	if( font > 0 )
	{
		if( (size_t)font >= _fonts.size() )
			_fonts.resize( (size_t)font + 1 );
		FontRecord &rec = _fonts[(size_t)font];
		if( !rec.hasGlyph )
		{
			rec.hasGlyph = true;
			rec.tall = tall;
			rec.weight = weight;
			rec.flags = flags;
			if( windowsFontName )
				strncpy( rec.name, windowsFontName, sizeof( rec.name ) - 1 );
			rec.name[sizeof( rec.name ) - 1] = 0;
		}
	}
	if( _glyphSetLogCount < 48 )
	{
		_glyphSetLogCount++;
		NkLog( "font: AddGlyphSet handle=%d face='%s' tall=%d weight=%d flags=0x%x",
			(int)font, windowsFontName ? windowsFontName : "(null)", tall, weight, flags );
	}
	return true;
}

bool HostSurface::AddCustomFontFile( const char *fontFileName )
{
	if( _customFontLogCount < 8 )
	{
		_customFontLogCount++;
		NkLog( "font: AddCustomFontFile '%s'", fontFileName ? fontFileName : "(null)" );
	}
	if( _fontRenderer && fontFileName && *fontFileName )
		_fontRenderer->AddCustomFontFile( fontFileName );
	return true;
}

bool HostSurface::TtfReady()
{
	if( !_fontRenderer )
		return false;
	if( !_fontRenderer->Ready())
		return false;
	if( !_ttfLogged )
	{
		_ttfLogged = true;
		NkLog( "font: ttf renderer active (marlett=%d scale=%.4f)",
			_fontRenderer->HasMarlett() ? 1 : 0, _uiScale );
	}
	return true;
}

int HostSurface::FaceForFontName( const char *name ) const
{
	if( name && *name )
	{
		char lower[64];
		size_t n = strlen( name );
		if( n >= sizeof( lower ))
			n = sizeof( lower ) - 1;
		for( size_t i = 0; i < n; ++i )
		{
			char c = name[i];
			if( c >= 'A' && c <= 'Z' )
				c = (char)( c - 'A' + 'a' );
			lower[i] = c;
		}
		lower[n] = 0;
		if( strstr( lower, "marlett" ))
			return HOST_FONT_FACE_MARLETT;
	}
	return HOST_FONT_FACE_SANS;
}

int HostSurface::FontPixelHeight( HFont font )
{
	int tall = FontTallFor( font );
	if( _fontRenderer )
		return _fontRenderer->PixelHeight( tall );
	return std::max( 1, tall );
}

int HostSurface::TtfAdvanceLogical( HFont font, uint32_t cp )
{
	if( !_fontRenderer || _uiScale <= 0.0001f )
		return 0;
	if( cp == 0 || cp == '\r' || cp == '\n' || cp > 0x10FFFF )
		return 0;

	int face = HOST_FONT_FACE_SANS;
	int weight = 400;
	if( font > 0 && (size_t)font < _fonts.size() && _fonts[(size_t)font].hasGlyph )
	{
		face = FaceForFontName( _fonts[(size_t)font].name );
		weight = _fonts[(size_t)font].weight;
	}

	int px = FontPixelHeight( font );

	if( cp == '\t' )
	{
		const HostFontGlyph *space = _fontRenderer->GetGlyph((HostFontFace)face, px, weight, ' ' );
		if( space && space->advance > 0 )
			return (int)lround((double)space->advance * 4.0 / (double)_uiScale );
		return std::max( 1, FontTallFor( font ) / 2 ) * 4;
	}
	if( cp < 32 || cp == 127 )
		return 0;

	const HostFontGlyph *glyph = _fontRenderer->GetGlyph((HostFontFace)face, px, weight, cp );
	if( !glyph )
		return std::max( 1, FontTallFor( font ) / 2 );
	int adv = (int)lround((double)glyph->advance / (double)_uiScale );
	if( adv < 0 )
		adv = 0;
	return adv;
}

static inline int HostUtfIndex( int ch )
{
	if( g_host.haveDrawApi && g_host.drawApi.ProcessUtfChar )
		ch = g_host.drawApi.ProcessUtfChar( ch );
	if( ch < 0 || ch > 255 )
		ch = 0;
	return ch;
}

int HostSurface::FontTallFor( HFont font )
{
	int tall = 0;
	if( font > 0 && (size_t)font < _fonts.size() )
		tall = _fonts[(size_t)font].tall;
	if( tall <= 0 )
		tall = _screeninfo.iCharHeight;
	if( tall <= 0 )
		tall = 16;
	return tall;
}

int HostSurface::CharWidthFor( HFont font, int ch )
{
	if( TtfReady())
	{
		uint32_t cp = (uint32_t)ch;
		if( cp > 0x10FFFF )
			cp = '?';
		int adv = TtfAdvanceLogical( font, cp );
		if( cp >= 32 && cp != 127 && cp != '\t' && adv < 1 )
			adv = 1;
		return adv;
	}

	int idx = HostUtfIndex( ch );
	int width = _screeninfo.charWidths[idx];
	if( width > 0 )
		return width;

	int tall = FontTallFor( font );
	if( idx == '\t' )
		return tall;
	if( idx < 32 )
		return 0;
	if( idx == ' ' )
		return std::max( 1, tall / 3 );
	if( idx == '.' || idx == ',' || idx == ':' || idx == ';' || idx == '!' || idx == '\'' || idx == '|' || idx == 'i' || idx == 'l' )
		return std::max( 1, tall / 4 );
	return std::max( 1, tall / 2 );
}

void HostSurface::DrawTtfGlyph( wchar_t wch, bool advance )
{
	_textDrawCalls++;
	if( !_fontRenderer || !g_host.haveDrawApi || !g_host.drawApi.DrawQuad )
		return;

	uint32_t cp = (uint32_t)wch;
	if( cp > 0x10FFFF )
		cp = '?';

	int face = HOST_FONT_FACE_SANS;
	int weight = 400;
	if( _currentFont > 0 && (size_t)_currentFont < _fonts.size() && _fonts[(size_t)_currentFont].hasGlyph )
	{
		face = FaceForFontName( _fonts[(size_t)_currentFont].name );
		weight = _fonts[(size_t)_currentFont].weight;
	}

	if( _drawTextColor[3] > 0 && cp >= 32 && cp != 127 && cp != '\t' )
	{
		int px = FontPixelHeight( _currentFont );
		const HostFontGlyph *glyph = _fontRenderer->GetGlyph((HostFontFace)face, px, weight, cp );
		if( glyph && glyph->atlasW > 0 && glyph->atlasH > 0 )
		{
			int texId = _fontRenderer->AtlasTextureId();
			const HostFontAtlasInfo &atlas = _fontRenderer->AtlasInfo();
			if( texId > 0 && atlas.width > 0 && atlas.height > 0 && _uiScale > 0.0001f )
			{
				int ascent = _fontRenderer->AscentPx((HostFontFace)face, px );
				double invScale = 1.0 / (double)_uiScale;
				double logX = (double)( _drawTextPos[0] + _translateX ) + (double)glyph->xoff * invScale;
				double logY = (double)( _drawTextPos[1] + _translateY ) + (double)( ascent + glyph->yoff ) * invScale;
				double logW = (double)glyph->atlasW * invScale;
				double logH = (double)glyph->atlasH * invScale;

				double x0 = logX, y0 = logY, x1 = logX + logW, y1 = logY + logH;
				double cx0 = (double)_scissorLeft, cy0 = (double)_scissorTop;
				double cx1 = (double)_scissorRight, cy1 = (double)_scissorBottom;
				if( x0 < cx0 ) x0 = cx0;
				if( y0 < cy0 ) y0 = cy0;
				if( x1 > cx1 ) x1 = cx1;
				if( y1 > cy1 ) y1 = cy1;
				if( x1 > x0 && y1 > y0 && logW > 0.0 && logH > 0.0 )
				{
					float u0 = (float)glyph->atlasX / (float)atlas.width;
					float v0 = (float)glyph->atlasY / (float)atlas.height;
					float u1 = (float)( glyph->atlasX + glyph->atlasW ) / (float)atlas.width;
					float v1 = (float)( glyph->atlasY + glyph->atlasH ) / (float)atlas.height;
					float fu0 = (float)(( x0 - logX ) / logW );
					float fu1 = (float)(( x1 - logX ) / logW );
					float fv0 = (float)(( y0 - logY ) / logH );
					float fv1 = (float)(( y1 - logY ) / logH );

					vpoint_t ul, lr;
					ul.point[0] = (float)x0;
					ul.point[1] = (float)y0;
					ul.coord[0] = u0 + ( u1 - u0 ) * fu0;
					ul.coord[1] = v0 + ( v1 - v0 ) * fv0;
					lr.point[0] = (float)x1;
					lr.point[1] = (float)y1;
					lr.coord[0] = u0 + ( u1 - u0 ) * fu1;
					lr.coord[1] = v0 + ( v1 - v0 ) * fv1;

					int textColor[4] = { _drawTextColor[0], _drawTextColor[1], _drawTextColor[2], 255 - _drawTextColor[3] };
					if( g_host.drawApi.SetupDrawingText )
						g_host.drawApi.SetupDrawingText( textColor );
					if( g_host.drawApi.EnableTexture )
						g_host.drawApi.EnableTexture( true );
					if( g_host.drawApi.BindTexture )
						g_host.drawApi.BindTexture( texId );
					EmitQuad( ul, lr );
					if( g_host.drawApi.BindTexture )
						g_host.drawApi.BindTexture( _currentTexture );
				}
			}
		}
	}

	if( advance )
		_drawTextPos[0] += TtfAdvanceLogical( _currentFont, cp );
}

int HostSurface::GetFontTall( HFont font )
{
	return FontTallFor( font );
}

void HostSurface::GetCharABCwide( HFont font, int ch, int &a, int &b, int &c )
{
	a = 0;
	b = CharWidthFor( font, ch );
	c = 0;
}

int HostSurface::GetCharacterWidth( HFont font, int ch )
{
	return CharWidthFor( font, ch );
}

void HostSurface::GetTextSize( HFont font, const wchar_t *text, int &wide, int &tall )
{
	wide = 0;
	tall = FontTallFor( font );
	if( !text )
		return;
	for( ; *text != 0; ++text )
		wide += CharWidthFor( font, (int)*text );
}

VPANEL HostSurface::GetNotifyPanel()
{
	return 0;
}

void HostSurface::SetNotifyIcon( VPANEL context, HTexture icon, VPANEL panelToReceiveMessages, const char *text )
{
	(void)context; (void)icon; (void)panelToReceiveMessages; (void)text;
}

void HostSurface::PlaySound( const char *fileName )
{
	if( !fileName || !g_host.engfuncs || !g_host.engfuncs->pfnPlaySoundByName )
		return;
	g_host.engfuncs->pfnPlaySoundByName( fileName, 1.0f ); /* VOL_NORM */
}

int HostSurface::GetPopupCount()
{
	return (int)_popupList.size();
}

VPANEL HostSurface::GetPopup( int index )
{
	if( index >= 0 && index < (int)_popupList.size() )
		return _popupList[index];
	return 0;
}

bool HostSurface::ShouldPaintChildPanel( VPANEL childPanel )
{
	if( _restrictedPanel && g_host.ipanel && !g_host.ipanel->HasParent( childPanel, _restrictedPanel ))
		return false;

	bool isPopup = g_host.ipanel && g_host.ipanel->IsPopup( childPanel );
	if( isPopup && g_host.ipanel )
	{
		for( int i = 0; i < GetPopupCount(); ++i )
		{
			if( childPanel == GetPopup( i ))
			{
				g_host.ipanel->Render_SetPopupVisible( childPanel, true );
				break;
			}
		}
	}
	return !isPopup;
}

bool HostSurface::RecreateContext( VPANEL panel )
{
	(void)panel;
	return true;
}

void HostSurface::AddPanel( VPANEL panel )
{
	if( g_host.ipanel && g_host.ipanel->IsPopup( panel ))
		CreatePopup( panel, false, false, false, true, true );
}

void HostSurface::ReleasePanel( VPANEL panel )
{
	std::vector<VPANEL>::iterator it = std::find( _popupList.begin(), _popupList.end(), panel );
	if( it != _popupList.end() )
		_popupList.erase( it );
	if( _restrictedPanel == panel )
		_restrictedPanel = 0;
	if( _modalPanel == panel )
		_modalPanel = 0;
}

void HostSurface::MovePopupToFront( VPANEL panel )
{
	std::vector<VPANEL>::iterator it = std::find( _popupList.begin(), _popupList.end(), panel );
	if( it != _popupList.end() )
		_popupList.erase( it );
	_popupList.push_back( panel );
}

void HostSurface::MovePopupToBack( VPANEL panel )
{
	std::vector<VPANEL>::iterator it = std::find( _popupList.begin(), _popupList.end(), panel );
	if( it != _popupList.end() )
		_popupList.erase( it );
	_popupList.insert( _popupList.begin(), panel );
}

void HostSurface::InternalSchemeSettingsTraverse( VPANEL panel, bool force )
{
	if( !g_host.ipanel )
		return;
	int count = g_host.ipanel->GetChildCount( panel );
	for( int i = 0; i < count; ++i )
	{
		VPANEL child = g_host.ipanel->GetChild( panel, i );
		if( g_host.ipanel->IsVisible( child ) || force )
			InternalSchemeSettingsTraverse( child, force );
	}
	g_host.ipanel->PerformApplySchemeSettings( panel );
}

void HostSurface::InternalThinkTraverse( VPANEL panel )
{
	if( !g_host.ipanel )
		return;
	g_host.ipanel->Think( panel );
	int count = g_host.ipanel->GetChildCount( panel );
	for( int i = 0; i < count; ++i )
	{
		VPANEL child = g_host.ipanel->GetChild( panel, i );
		if( g_host.ipanel->IsVisible( child ))
			InternalThinkTraverse( child );
	}
}

void HostSurface::InternalSolveTraverse( VPANEL panel )
{
	if( !g_host.ipanel )
		return;
	g_host.ipanel->Solve( panel );
	int count = g_host.ipanel->GetChildCount( panel );
	for( int i = 0; i < count; ++i )
	{
		VPANEL child = g_host.ipanel->GetChild( panel, i );
		if( g_host.ipanel->IsVisible( child ))
			InternalSolveTraverse( child );
	}
}

void HostSurface::SolveTraverse( VPANEL panel, bool forceApplySchemeSettings )
{
	InternalSchemeSettingsTraverse( panel, forceApplySchemeSettings );
	InternalThinkTraverse( panel );
	InternalSolveTraverse( panel );
}

void HostSurface::PaintTraverse( VPANEL panel )
{
	_paintTraverseCalls++;
	if( !g_host.ipanel || !panel )
		return;
	if( !g_host.ipanel->IsVisible( panel ))
		return;

	if( panel != GetEmbeddedPanel() )
	{
		g_host.ipanel->PaintTraverse( panel, true, true );
		return;
	}

	if( _restrictedPanel )
		panel = _restrictedPanel;

	for( int i = 0; i < GetPopupCount(); ++i )
		g_host.ipanel->Render_SetPopupVisible( GetPopup( i ), false );

	g_host.ipanel->PaintTraverse( panel, true, true );

	for( int i = 0; i < GetPopupCount(); ++i )
	{
		VPANEL pop = GetPopup( i );
		if( g_host.ipanel->Render_GetPopupVisible( pop ))
			g_host.ipanel->PaintTraverse( pop, true, true );
	}
}

void HostSurface::EnableMouseCapture( VPANEL panel, bool state )
{
	(void)panel; (void)state;
}

void HostSurface::GetWorkspaceBounds( int &x, int &y, int &wide, int &tall )
{
	x = y = 0;
	wide = tall = 0;
	if( g_host.ipanel )
		g_host.ipanel->GetSize( _embeddedPanel, wide, tall );
}

void HostSurface::GetAbsoluteWindowBounds( int &x, int &y, int &wide, int &tall )
{
	x = _surfaceBounds[0];
	y = _surfaceBounds[1];
	wide = _surfaceBounds[2];
	tall = _surfaceBounds[3];
}

void HostSurface::GetProportionalBase( int &width, int &height )
{
	width = 640;
	height = 480;
}

void HostSurface::CalculateMouseVisible()
{
	if( _ignoreMouseVisCalc )
		return;

	_needMouse = false;
	_needKB = false;

	for( int i = 0; i < GetPopupCount(); i++ )
	{
		VPANEL pop = GetPopup( i );
		if( !pop || !g_host.ipanel )
			continue;

		bool isVisible = g_host.ipanel->IsVisible( pop );
		VPANEL p = g_host.ipanel->GetParent( pop );

		while( p && isVisible )
		{
			if( !g_host.ipanel->IsVisible( p ))
			{
				isVisible = false;
				break;
			}
			p = g_host.ipanel->GetParent( p );
		}

		if( isVisible )
		{
			_needMouse = _needMouse || g_host.ipanel->IsMouseInputEnabled( pop );
			_needKB = _needKB || g_host.ipanel->IsKeyBoardInputEnabled( pop );
		}
	}

	UnlockCursor();
	if( _needMouse )
	{
		SetCursor((HCursor)dc_arrow );
	}
	else
	{
		SetCursor((HCursor)dc_none );
		LockCursor();
	}
}

bool HostSurface::NeedKBInput()
{
	return _needKB;
}

bool HostSurface::HasCursorPosFunctions()
{
	return true;
}

void HostSurface::SurfaceGetCursorPos( int &x, int &y )
{
	x = y = 0;
	if( g_host.haveDrawApi && g_host.drawApi.GetCursorPos )
	{
		int cx = 0, cy = 0;
		g_host.drawApi.GetCursorPos( &cx, &cy );
		float s = _uiScale > 0.0001f ? _uiScale : 1.0f;
		x = (int)lround((double)cx / (double)s );
		y = (int)lround((double)cy / (double)s );
	}
}

void HostSurface::SurfaceSetCursorPos( int x, int y )
{
	(void)x; (void)y;
}

void HostSurface::DrawTexturedPolygon( vgui2::VGuiVertex *pVertices, int n )
{
	(void)pVertices; (void)n;
}

int HostSurface::GetFontAscent( HFont font, wchar_t wch )
{
	(void)wch;
	if( _fontRenderer )
	{
		int face = HOST_FONT_FACE_SANS;
		if( font > 0 && (size_t)font < _fonts.size() && _fonts[(size_t)font].hasGlyph )
			face = FaceForFontName( _fonts[(size_t)font].name );
		int px = FontPixelHeight( font );
		int ascPx = _fontRenderer->AscentPx((HostFontFace)face, px );
		float s = _uiScale > 0.0001f ? _uiScale : 1.0f;
		int logical = (int)lround((double)ascPx / (double)s );
		if( logical < 1 )
			logical = 1;
		return logical;
	}
	int tall = FontTallFor( font );
	return tall > 2 ? tall - 2 : tall;
}

void HostSurface::SetAllowHTMLJavaScript( bool state )
{
	_allowJavaScript = state;
}

void HostSurface::SetLanguage( const char *pchLang )
{
	if( pchLang && *pchLang )
	{
		strncpy( _language, pchLang, sizeof( _language ) - 1 );
		_language[sizeof( _language ) - 1] = 0;
	}
	else
	{
		strncpy( _language, "english", sizeof( _language ));
	}
}

const char *HostSurface::GetLanguage()
{
	return _language;
}

bool HostSurface::DeleteTextureByID( int id )
{
	(void)id;
	return false;
}

void HostSurface::DrawUpdateRegionTextureBGRA( int nTextureID, int x, int y, const unsigned char *pchData, int wide, int tall )
{
	(void)nTextureID; (void)x; (void)y; (void)pchData; (void)wide; (void)tall;
}

void HostSurface::DrawSetTextureBGRA( int id, const unsigned char *bgra, int wide, int tall )
{
	if( !bgra || wide <= 0 || tall <= 0 )
		return;
	size_t count = ( size_t )wide * tall * 4;
	unsigned char *rgba = ( unsigned char * )malloc( count );
	if( !rgba )
		return;
	for( size_t i = 0; i < count; i += 4 )
	{
		rgba[i + 0] = bgra[i + 2];
		rgba[i + 1] = bgra[i + 1];
		rgba[i + 2] = bgra[i + 0];
		rgba[i + 3] = bgra[i + 3];
	}
	if( g_host.haveDrawApi && g_host.drawApi.UploadTexture )
		g_host.drawApi.UploadTexture( id, ( const char * )rgba, wide, tall );
	free( rgba );
}

void HostSurface::CreateBrowser( VPANEL panel, IHTMLResponses *pBrowser, bool bPopupWindow, const char *pchUserAgentIdentifier )
{
	(void)panel; (void)pBrowser; (void)bPopupWindow; (void)pchUserAgentIdentifier;
}

void HostSurface::RemoveBrowser( VPANEL panel, IHTMLResponses *pBrowser )
{
	(void)panel; (void)pBrowser;
}

IHTMLChromeController *HostSurface::AccessChromeHTMLController()
{
	return nullptr;
}

bool HostSurface::setFullscreenMode( int wide, int tall, int bpp )
{
	(void)wide; (void)tall; (void)bpp;
	return false;
}

void HostSurface::setWindowedMode()
{
}

void HostSurface::SetAsTopMost( bool state )
{
	(void)state;
}

void HostSurface::SetAsToolBar( bool state )
{
	(void)state;
}

void HostSurface::PanelRequestFocus( VPANEL panel )
{
	(void)panel;
}

void HostSurface::EnableMouseCapture( bool state )
{
	(void)state;
}

void HostSurface::DrawPrintChar( int x, int y, int wide, int tall, float s0, float t0, float s1, float t1 )
{
	(void)s0; (void)t0; (void)s1; (void)t1;
	DrawTexturedRect( x, y, x + wide, y + tall );
}

void HostSurface::SetNotifyIcon( vgui2::Image *image, VPANEL panel, char const *text )
{
	(void)image; (void)panel; (void)text;
}

bool HostSurface::SetWatchForComputerUse( bool state )
{
	(void)state;
	return false;
}

double HostSurface::GetTimeSinceLastUse()
{
	return 0.0;
}

float HostSurface::DrawGetAlphaMultiplier() const
{
	return _alphaMul;
}

void HostSurface::DrawSetAlphaMultiplier( float a )
{
	_alphaMul = a;
}

void HostSurface::LogPanelNode( VPANEL panel, int depth, int &budget )
{
	if( !panel || !g_host.ipanel || budget <= 0 || depth > 10 )
		return;
	budget--;

	int x = 0, y = 0, w = 0, h = 0;
	int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
	g_host.ipanel->GetAbsPos( panel, x, y );
	g_host.ipanel->GetSize( panel, w, h );
	g_host.ipanel->GetClipRect( panel, x0, y0, x1, y1 );
	const char *name = g_host.ipanel->GetName( panel );
	const char *cls = g_host.ipanel->GetClassName( panel );

	NkLog( "pnl: d=%d ptr=%llu '%s' '%s' vis=%d pop=%d pos=%d,%d size=%dx%d clip=%d,%d,%d,%d scheme=%d",
		depth, (unsigned long long)(uintptr_t)panel, name ? name : "", cls ? cls : "",
		g_host.ipanel->IsVisible( panel ) ? 1 : 0,
		g_host.ipanel->IsPopup( panel ) ? 1 : 0,
		x, y, w, h, x0, y0, x1, y1,
		(int)g_host.ipanel->GetScheme( panel ));

	int count = g_host.ipanel->GetChildCount( panel );
	for( int i = 0; i < count; ++i )
		LogPanelNode( g_host.ipanel->GetChild( panel, i ), depth + 1, budget );
}

void HostSurface::DumpPanelTree( int maxDepth )
{
	(void)maxDepth;
	if( !g_host.ipanel || !_embeddedPanel )
		return;
	int budget = 160;
	NkLog( "panel tree: embedded=%llu", (unsigned long long)(uintptr_t)_embeddedPanel );
	LogPanelNode( _embeddedPanel, 0, budget );
	_panelTreeDumped = true;
}

static void HostLogUiNode( vgui2::VPANEL panel, int depth, int &budget )
{
	if( !panel || !g_host.ipanel || budget <= 0 || depth > 3 )
		return;
	if( !g_host.ipanel->IsVisible( panel ))
		return;
	budget--;

	int x = 0, y = 0, w = 0, h = 0;
	g_host.ipanel->GetAbsPos( panel, x, y );
	g_host.ipanel->GetSize( panel, w, h );
	const char *name = g_host.ipanel->GetName( panel );
	const char *cls = g_host.ipanel->GetClassName( panel );
	NkLog( "ui: d=%d '%s' '%s' pop=%d pos=%d,%d size=%dx%d",
		depth, name ? name : "", cls ? cls : "",
		g_host.ipanel->IsPopup( panel ) ? 1 : 0, x, y, w, h );

	int count = g_host.ipanel->GetChildCount( panel );
	for( int i = 0; i < count && budget > 0; ++i )
		HostLogUiNode( g_host.ipanel->GetChild( panel, i ), depth + 1, budget );
}

void HostSurface::LogUiSummary( int paintCall )
{
	if( !g_host.ipanel )
		return;
	int visiblePopups = 0;
	for( int i = 0; i < (int)_popupList.size(); ++i )
	{
		vgui2::VPANEL pop = _popupList[i];
		if( pop && g_host.ipanel->IsVisible( pop ))
			visiblePopups++;
	}
	if( visiblePopups <= 0 )
		return;

	NkLog( "ui-summary: paint=%d logical=%dx%d scale=%.4f popups=%d visible=%d",
		paintCall, _logicalWidth, _logicalHeight, _uiScale, (int)_popupList.size(), visiblePopups );

	int budget = 70;
	for( int i = _popupList.size() - 1; i >= 0 && budget > 0; --i )
	{
		vgui2::VPANEL pop = _popupList[i];
		if( pop && g_host.ipanel->IsVisible( pop ))
			HostLogUiNode( pop, 0, budget );
	}
}

void HostSurface::LogPaintDiag( int paintCall )
{
	_paintCalls = paintCall;
	if( paintCall != 1 && paintCall != 2 && paintCall != 5 && paintCall != 30 &&
	    paintCall != 120 && ( paintCall % 600 ) != 0 )
		return;

	int sw = 0, st = 0;
	GetScreenSize( sw, st );
	HostFontAtlasInfo atlas = { 0, 0, 0, 0, 0 };
	if( _fontRenderer )
		atlas = _fontRenderer->AtlasInfo();
	NkLog( "HostPaint: n=%d screen=%dx%d bounds=%d,%d,%d,%d charH=%d wSp=%d wA=%d texFile=%d/%d rgba=%d fill=%d/%d texrect=%d/%d text=%d missing=%d ttf=%dx%d tex=%d glyphs=%d uploads=%d traverse=%d popups=%d fonts=%d",
		paintCall, sw, st,
		_surfaceBounds[0], _surfaceBounds[1], _surfaceBounds[2], _surfaceBounds[3],
		_screeninfo.iCharHeight, _screeninfo.charWidths[' '], _screeninfo.charWidths['A'],
		_texFileOk, _texFileAttempts, _texRgbaUploads,
		_filledRectDraws, _filledRectSkips, _texturedRectDraws, _texturedRectSkips,
		_textDrawCalls, _textCallbackMissing,
		atlas.width, atlas.height, atlas.texId, atlas.glyphCount, atlas.uploads,
		_paintTraverseCalls, (int)_popupList.size(), (int)_nextFont - 1 );

	if( paintCall == 1 )
		DumpPanelTree( 6 );
	if( !_popupList.empty() && ( paintCall == 30 || paintCall == 120 || ( paintCall % 600 ) == 0 ))
		LogUiSummary( paintCall );
}
