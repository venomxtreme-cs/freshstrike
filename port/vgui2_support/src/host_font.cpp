#include "host_font.h"
#include "host_runtime.h"

#include "vgui2_log.h"

#include <algorithm>
#include <math.h>
#include <string.h>

#include <string>
#include <unordered_map>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

struct FaceData
{
	std::vector<unsigned char> bytes;
	stbtt_fontinfo info;
	bool valid;

	FaceData() : valid( false )
	{
		memset( &info, 0, sizeof( info ));
	}
};

struct HostFontRenderer::Impl
{
	float uiScale = 1.0f;
	FaceData faces[HOST_FONT_FACE_COUNT];
	std::vector<std::string> customFiles;
	bool fontsLoadAttempted = false;

	std::vector<unsigned char> atlas;
	int atlasW = 1024;
	int atlasH = 1024;
	int shelfX = 0;
	int shelfY = 0;
	int shelfH = 0;

	int atlasTexId = 0;
	bool dirty = false;
	int uploads = 0;
	int glyphCount = 0;
	bool loggedAtlas = false;
	HostFontAtlasInfo info = {};

	std::unordered_map<uint64_t, HostFontGlyph> glyphs;
	std::vector<uint64_t> keys;

	static uint64_t EncodeKey( int face, int px, bool bold, uint32_t cp )
	{
		return ((uint64_t)( face & 3 ) << 62 ) |
		       ((uint64_t)( bold ? 1 : 0 ) << 61 ) |
		       ((uint64_t)( px & 0xFFFF ) << 45 ) |
		       ((uint64_t)( cp & 0x1FFFFFFFFFFULL ));
	}

	static void DecodeKey( uint64_t key, int &face, int &px, bool &bold, uint32_t &cp )
	{
		face = (int)(( key >> 62 ) & 3 );
		bold = (( key >> 61 ) & 1 ) != 0;
		px = (int)(( key >> 45 ) & 0xFFFF );
		cp = (uint32_t)( key & 0x1FFFFFFFFFFULL );
	}

	void InitAtlas( int w, int h )
	{
		atlasW = w;
		atlasH = h;
		atlas.assign((size_t)atlasW * (size_t)atlasH * 4, 0 );
		shelfX = shelfY = shelfH = 0;
		glyphs.clear();
		glyphCount = 0;
		keys.clear();
		dirty = true;
		info.texId = atlasTexId;
		info.width = atlasW;
		info.height = atlasH;
		info.glyphCount = 0;
	}

	bool LoadFace( int faceIndex, const std::vector<std::string> &candidates )
	{
		if( !g_host.engfuncs || !g_host.engfuncs->COM_LoadFile )
			return false;

		for( const std::string &candidate : candidates )
		{
			int length = 0;
			unsigned char *data = g_host.engfuncs->COM_LoadFile( candidate.c_str(), 0, &length );
			if( !data || length < 16 )
			{
				if( data && g_host.engfuncs->COM_FreeFile )
					g_host.engfuncs->COM_FreeFile( data );
				continue;
			}

			FaceData &face = faces[faceIndex];
			face.bytes.assign( data, data + length );
			if( g_host.engfuncs->COM_FreeFile )
				g_host.engfuncs->COM_FreeFile( data );

			int offset = stbtt_GetFontOffsetForIndex( face.bytes.data(), 0 );
			if( offset >= 0 && stbtt_InitFont( &face.info, face.bytes.data(), offset ))
			{
				face.valid = true;
				NkLog( "font: ttf loaded '%s' (%d bytes)", candidate.c_str(), length );
				return true;
			}
			face.bytes.clear();
		}
		return false;
	}

	static bool ContainsNoCase( const std::string &haystack, const char *needle )
	{
		std::string lower = haystack;
		for( char &c : lower )
			if( c >= 'A' && c <= 'Z' )
				c = (char)( c - 'A' + 'a' );
		return lower.find( needle ) != std::string::npos;
	}

	void EnsureFontsLoaded()
	{
		if( fontsLoadAttempted )
			return;
		fontsLoadAttempted = true;

		std::vector<std::string> sansCandidates;
		for( const std::string &custom : customFiles )
		{
			if( ContainsNoCase( custom, "marlett" ))
				continue;
			sansCandidates.push_back( custom );
		}
		sansCandidates.push_back( "resource/fonts/DejaVuSans.ttf" );
		sansCandidates.push_back( "resource/DejaVuSans.ttf" );
		sansCandidates.push_back( "fonts/DejaVuSans.ttf" );
		sansCandidates.push_back( "DejaVuSans.ttf" );

		std::vector<std::string> marlettCandidates;
		for( const std::string &custom : customFiles )
		{
			if( ContainsNoCase( custom, "marlett" ))
				marlettCandidates.push_back( custom );
		}
		marlettCandidates.push_back( "resource/marlett.ttf" );
		marlettCandidates.push_back( "resource/fonts/marlett.ttf" );
		marlettCandidates.push_back( "resource/Marlett.ttf" );
		marlettCandidates.push_back( "marlett.ttf" );

		LoadFace( HOST_FONT_FACE_SANS, sansCandidates );
		LoadFace( HOST_FONT_FACE_MARLETT, marlettCandidates );

		NkLog( "font: ttf sans=%s(%d) marlett=%s(%d) scale=%.4f",
			faces[HOST_FONT_FACE_SANS].valid ? "yes" : "no",
			(int)faces[HOST_FONT_FACE_SANS].bytes.size(),
			faces[HOST_FONT_FACE_MARLETT].valid ? "yes" : "no",
			(int)faces[HOST_FONT_FACE_MARLETT].bytes.size(),
			uiScale );
	}

	bool BuildGlyph( uint64_t key, std::vector<unsigned char> &bitmap, HostFontGlyph &glyph )
	{
		int faceIndex, px;
		bool bold;
		uint32_t cp;
		DecodeKey( key, faceIndex, px, bold, cp );

		FaceData &face = faces[faceIndex];
		if( !face.valid )
			return false;

		stbtt_fontinfo &font = face.info;
		float scale = stbtt_ScaleForPixelHeight( &font, (float)px );

		int advance = 0, lsb = 0;
		stbtt_GetCodepointHMetrics( &font, (int)cp, &advance, &lsb );

		glyph.advance = (int)lround( advance * scale );
		glyph.atlasX = glyph.atlasY = 0;
		glyph.atlasW = glyph.atlasH = 0;
		glyph.xoff = glyph.yoff = 0;

		int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
		stbtt_GetCodepointBitmapBox( &font, (int)cp, scale, scale, &x0, &y0, &x1, &y1 );

		int wide = x1 - x0;
		int tall = y1 - y0;
		if( wide < 0 ) wide = 0;
		if( tall < 0 ) tall = 0;
		glyph.xoff = x0;
		glyph.yoff = y0;
		glyph.atlasW = wide;
		glyph.atlasH = tall;

		if( wide == 0 || tall == 0 )
		{
			bitmap.clear();
			return true;
		}

		bitmap.assign((size_t)wide * (size_t)tall, 0 );
		stbtt_MakeCodepointBitmap( &font, bitmap.data(), wide, tall, wide, scale, scale, (int)cp );

		if( bold )
		{
			for( int y = 0; y < tall; y++ )
			{
				unsigned char *row = bitmap.data() + (size_t)y * wide;
				for( int x = wide - 1; x > 0; --x )
				{
					if( row[x - 1] > row[x] )
						row[x] = row[x - 1];
				}
			}
		}
		return true;
	}

	/* Packs a rasterized glyph into the atlas; returns false when the atlas is full. */
	bool PlaceGlyph( HostFontGlyph &glyph, const std::vector<unsigned char> &bitmap )
	{
		if( glyph.atlasW == 0 || glyph.atlasH == 0 )
			return true;

		const int pad = 1;
		if( shelfX + glyph.atlasW + pad > atlasW )
		{
			shelfX = 0;
			shelfY += shelfH + pad;
			shelfH = 0;
		}
		if( shelfY + glyph.atlasH + pad > atlasH )
			return false;

		glyph.atlasX = shelfX;
		glyph.atlasY = shelfY;
		for( int y = 0; y < glyph.atlasH; y++ )
		{
			unsigned char *dst = atlas.data() + (((size_t)( shelfY + y ) * atlasW + shelfX ) * 4 );
			const unsigned char *src = bitmap.data() + (size_t)y * glyph.atlasW;
			for( int x = 0; x < glyph.atlasW; x++ )
			{
				dst[x * 4 + 0] = 255;
				dst[x * 4 + 1] = 255;
				dst[x * 4 + 2] = 255;
				dst[x * 4 + 3] = src[x];
			}
		}
		shelfX += glyph.atlasW + pad;
		shelfH = std::max( shelfH, glyph.atlasH );
		return true;
	}

	bool GrowAtlas()
	{
		if( atlasW >= 2048 )
			return false;

		int newSize = std::min( 2048, atlasW * 2 );
		std::vector<uint64_t> oldKeys = keys;
		InitAtlas( newSize, newSize );

		for( uint64_t key : oldKeys )
		{
			HostFontGlyph glyph;
			std::vector<unsigned char> bitmap;
			if( !BuildGlyph( key, bitmap, glyph ))
				continue;
			if( !PlaceGlyph( glyph, bitmap ))
				continue;
			glyphs.emplace( key, glyph );
			keys.push_back( key );
			glyphCount++;
		}
		NkLog( "font: ttf atlas grown to %dx%d (%d glyphs)", atlasW, atlasH, glyphCount );
		return true;
	}
};

HostFontRenderer::HostFontRenderer() : m_impl( new Impl())
{
	m_impl->InitAtlas( 1024, 1024 );
	m_impl->dirty = false;
}

HostFontRenderer::~HostFontRenderer()
{
	delete m_impl;
}

void HostFontRenderer::Shutdown()
{
	if( !m_impl )
		return;
	m_impl->glyphs.clear();
	m_impl->keys.clear();
	m_impl->atlas.clear();
	for( FaceData &face : m_impl->faces )
	{
		face.bytes.clear();
		face.valid = false;
	}
	m_impl->fontsLoadAttempted = false;
	m_impl->atlasTexId = 0;
}

void HostFontRenderer::Reset( float uiScale )
{
	if( !m_impl )
		return;
	if( uiScale < 0.25f )
		uiScale = 1.0f;
	if( fabsf( m_impl->uiScale - uiScale ) < 0.0001f && !m_impl->glyphs.empty())
		return;

	bool scaleChanged = fabsf( m_impl->uiScale - uiScale ) >= 0.0001f;
	m_impl->uiScale = uiScale;
	if( scaleChanged || m_impl->glyphs.empty())
		m_impl->InitAtlas( 1024, 1024 );
}

void HostFontRenderer::AddCustomFontFile( const char *fileName )
{
	if( !fileName || !*fileName )
		return;
	m_impl->customFiles.push_back( std::string( fileName ));
}

bool HostFontRenderer::Ready()
{
	m_impl->EnsureFontsLoaded();
	return m_impl->faces[HOST_FONT_FACE_SANS].valid;
}

bool HostFontRenderer::HasMarlett()
{
	m_impl->EnsureFontsLoaded();
	return m_impl->faces[HOST_FONT_FACE_MARLETT].valid;
}

int HostFontRenderer::PixelHeight( int logicalTall ) const
{
	if( logicalTall <= 0 )
		logicalTall = 16;
	float px = (float)logicalTall * m_impl->uiScale;
	int result = (int)lround( px );
	if( result < 1 ) result = 1;
	if( result > 512 ) result = 512;
	return result;
}

int HostFontRenderer::AscentPx( HostFontFace face, int px )
{
	if( face == HOST_FONT_FACE_MARLETT && !m_impl->faces[HOST_FONT_FACE_MARLETT].valid )
		face = HOST_FONT_FACE_SANS;
	if( px <= 0 )
		px = 16;
	FaceData &fd = m_impl->faces[face];
	if( !fd.valid )
		return px > 2 ? px - 2 : px;

	int asc = 0, desc = 0, gap = 0;
	stbtt_GetFontVMetrics( &fd.info, &asc, &desc, &gap );
	float scale = stbtt_ScaleForPixelHeight( &fd.info, (float)px );
	int result = (int)floor( asc * scale + 0.5f );
	if( result < 1 ) result = 1;
	return result;
}

const HostFontGlyph *HostFontRenderer::GetGlyph( HostFontFace face, int px, int weight, uint32_t cp )
{
	Impl *im = m_impl;
	im->EnsureFontsLoaded();
	if( !im->faces[HOST_FONT_FACE_SANS].valid )
		return nullptr;
	if( face == HOST_FONT_FACE_MARLETT && !im->faces[HOST_FONT_FACE_MARLETT].valid )
		face = HOST_FONT_FACE_SANS;
	if( px <= 0 )
		px = 16;
	if( cp == 0 )
		cp = ' ';
	bool bold = weight >= 600;

	uint64_t key = Impl::EncodeKey((int)face, px, bold, cp );
	auto existing = im->glyphs.find( key );
	if( existing != im->glyphs.end())
		return &existing->second;

	for( int attempt = 0; attempt < 4; ++attempt )
	{
		HostFontGlyph glyph;
		std::vector<unsigned char> bitmap;
		if( !im->BuildGlyph( key, bitmap, glyph ))
			return nullptr;

		if( im->PlaceGlyph( glyph, bitmap ))
		{
			im->glyphs.emplace( key, glyph );
			im->keys.push_back( key );
			im->glyphCount++;
			im->dirty = true;
			auto inserted = im->glyphs.find( key );
			return inserted != im->glyphs.end() ? &inserted->second : nullptr;
		}

		if( !im->GrowAtlas())
		{
			/* Atlas completely full: keep the advance so layout stays intact. */
			glyph.atlasW = glyph.atlasH = 0;
			im->glyphs.emplace( key, glyph );
			im->keys.push_back( key );
			im->glyphCount++;
			auto inserted = im->glyphs.find( key );
			NkLog( "font: ttf atlas full at %dx%d, dropping bitmap for U+%04X", im->atlasW, im->atlasH, cp );
			return inserted != im->glyphs.end() ? &inserted->second : nullptr;
		}
	}
	return nullptr;
}

int HostFontRenderer::AtlasTextureId()
{
	UploadIfDirty();
	return m_impl->atlasTexId;
}

bool HostFontRenderer::UploadIfDirty()
{
	Impl *im = m_impl;
	if( !im->dirty )
		return false;
	if( im->atlasTexId == 0 )
	{
		if( !g_host.haveDrawApi || !g_host.drawApi.GenerateTexture )
			return false;
		im->atlasTexId = g_host.drawApi.GenerateTexture();
	}
	if( im->atlasTexId <= 0 || !g_host.haveDrawApi || !g_host.drawApi.UploadTexture )
		return false;

	im->info.texId = im->atlasTexId;
	im->info.width = im->atlasW;
	im->info.height = im->atlasH;
	im->info.glyphCount = im->glyphCount;
	g_host.drawApi.UploadTexture( im->atlasTexId, (const char *)im->atlas.data(), im->atlasW, im->atlasH );
	im->dirty = false;
	im->uploads++;
	im->info.uploads = im->uploads;
	if( !im->loggedAtlas || im->uploads <= 2 )
	{
		im->loggedAtlas = true;
		NkLog( "font: ttf atlas %dx%d tex=%d glyphs=%d uploads=%d",
			im->atlasW, im->atlasH, im->atlasTexId, im->glyphCount, im->uploads );
	}
	return true;
}

bool HostFontRenderer::IsDirty() const
{
	return m_impl->dirty;
}

const HostFontAtlasInfo &HostFontRenderer::AtlasInfo() const
{
	return m_impl->info;
}
