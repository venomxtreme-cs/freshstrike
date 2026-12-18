/*
 * host_font.h - TrueType rasterization + glyph atlas for the VGUI2 host surface
 *
 * The engine only exposes its bitmap HUD font to GameUI through the legacy
 * pfnVGUI2DrawCharacter callback, which ignores VGUI font handles and sizes.
 * This renderer rasterizes the shipped TrueType faces (DejaVu Sans, Marlett)
 * into a single RGBA atlas texture that is drawn through the regular VGUI
 * draw callbacks with real per-glyph metrics.
 */
#ifndef FRESHSTRIKE_HOST_FONT_H
#define FRESHSTRIKE_HOST_FONT_H

#include <stdint.h>

enum HostFontFace
{
	HOST_FONT_FACE_SANS = 0,
	HOST_FONT_FACE_MARLETT = 1,
	HOST_FONT_FACE_COUNT
};

struct HostFontGlyph
{
	int atlasX, atlasY, atlasW, atlasH; /* physical pixels inside the atlas */
	int xoff, yoff;                    /* pen/baseline offset to bitmap top-left, physical px */
	int advance;                       /* physical px */
};

struct HostFontAtlasInfo
{
	int texId;
	int width, height;
	int glyphCount;
	int uploads;
};

class HostFontRenderer
{
public:
	HostFontRenderer();
	~HostFontRenderer();

	void Reset( float uiScale );
	void Shutdown();

	/* Queue a custom font file name; DejaVu Sans / Marlett are loaded lazily. */
	void AddCustomFontFile( const char *fileName );

	bool Ready();                 /* true once DejaVu Sans data is loaded */
	bool HasMarlett();
	int PixelHeight( int logicalTall ) const;
	int AscentPx( HostFontFace face, int px );
	const HostFontGlyph *GetGlyph( HostFontFace face, int px, int weight, uint32_t cp );
	int AtlasTextureId();
	bool UploadIfDirty();
	bool IsDirty() const;
	const HostFontAtlasInfo &AtlasInfo() const;

private:
	struct Impl;
	Impl *m_impl;
};

#endif /* FRESHSTRIKE_HOST_FONT_H */
