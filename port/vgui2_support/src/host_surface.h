/*
 * host_surface.h - typed ISurfaceNext implementation of the VGUI2 surface
 *
 * Behavioural port of BaseUISurface from vgui2-support, but calling the
 * engine's vgui_support_api_t callbacks (provided by GetVGUISupportAPI)
 * instead of raw vtable offsets.
 */
#ifndef FRESHSTRIKE_HOST_SURFACE_H
#define FRESHSTRIKE_HOST_SURFACE_H

#include "host_runtime.h"

#include <map>
#include <string>

class HostFontRenderer;

class HostSurface : public vgui2::ISurfaceNext
{
public:
	HostSurface();
	~HostSurface();

	void Init( vgui2::VPANEL embeddedPanel );
	void SetScreenBounds( int x, int y, int wide, int tall );
	void SetScreenInfo( const goldsrc::SCREENINFO *info );
	void GetLogicalScreenSize( int &wide, int &tall ) const;
	float GetUiScale() const { return _uiScale; }

	/* diagnostics used by HostPaint (rate-limited) */
	void LogPaintDiag( int paintCall );
	void DumpPanelTree( int maxDepth );

	/* ISurface / ISurfaceNext */
	void Shutdown() override;
	void RunFrame() override;
	vgui2::VPANEL GetEmbeddedPanel() override;
	void SetEmbeddedPanel( vgui2::VPANEL pPanel ) override;
	void PushMakeCurrent( vgui2::VPANEL panel, bool useInsets ) override;
	void PopMakeCurrent( vgui2::VPANEL panel ) override;
	void DrawSetColor( int r, int g, int b, int a ) override;
	void DrawSetColor( Color col ) override;
	void DrawFilledRect( int x0, int y0, int x1, int y1 ) override;
	void DrawOutlinedRect( int x0, int y0, int x1, int y1 ) override;
	void DrawLine( int x0, int y0, int x1, int y1 ) override;
	void DrawPolyLine( int *px, int *py, int numPoints ) override;
	void DrawSetTextFont( vgui2::HFont font ) override;
	void DrawSetTextColor( int r, int g, int b, int a ) override;
	void DrawSetTextColor( Color col ) override;
	void DrawSetTextPos( int x, int y ) override;
	void DrawGetTextPos( int &x, int &y ) override;
	void DrawPrintText( const wchar_t *text, int textLen ) override;
	void DrawUnicodeChar( wchar_t wch ) override;
	void DrawUnicodeCharAdd( wchar_t wch ) override;
	void DrawFlushText() override;
	void DrawSetTextureFile( int id, const char *filename, int hardwareFilter, bool forceReload ) override;
	vgui2::IHTML *CreateHTMLWindow( vgui2::IHTMLEvents *events, vgui2::VPANEL context ) override;
	void PaintHTMLWindow( vgui2::IHTML *htmlwin ) override;
	void DeleteHTMLWindow( vgui2::IHTML *htmlwin ) override;
	void DrawSetTextureRGBA( int id, const unsigned char *rgba, int wide, int tall, int hardwareFilter, bool forceReload ) override;
	void DrawSetTexture( int id ) override;
	void DrawGetTextureSize( int id, int &wide, int &tall ) override;
	void DrawTexturedRect( int x0, int y0, int x1, int y1 ) override;
	bool IsTextureIDValid( int id ) override;
	int CreateNewTextureID( bool procedural = false ) override;
	void DestroyTextureID( int id );
	bool IsCachedForRendering( int id, bool bSyncWait );
	void CopyFrontBufferToBackBuffer();
	void UncacheUnusedMaterials();
	void GetScreenSize( int &wide, int &tall ) override;
	void SetAsTopMost( vgui2::VPANEL panel, bool state ) override;
	void BringToFront( vgui2::VPANEL panel ) override;
	void SetForegroundWindow( vgui2::VPANEL panel ) override;
	void SetPanelVisible( vgui2::VPANEL panel, bool state ) override;
	void SetMinimized( vgui2::VPANEL panel, bool state ) override;
	bool IsMinimized( vgui2::VPANEL panel ) override;
	void FlashWindow( vgui2::VPANEL panel, bool state ) override;
	void SetTitle( vgui2::VPANEL panel, const wchar_t *title ) override;
	void SetAsToolBar( vgui2::VPANEL panel, bool state ) override;
	void CreatePopup( vgui2::VPANEL panel, bool minimised, bool showTaskbarIcon = true, bool disabled = false, bool mouseInput = true, bool kbInput = true ) override;
	void SwapBuffers( vgui2::VPANEL panel ) override;
	void Invalidate( vgui2::VPANEL panel ) override;
	void SetCursor( vgui2::HCursor cursor ) override;
	bool IsCursorVisible() override;
	void ApplyChanges() override;
	bool IsWithin( int x, int y ) override;
	bool HasFocus() override;
	bool SupportsFeature( SurfaceFeature_e feature ) override;
	void RestrictPaintToSinglePanel( vgui2::VPANEL panel ) override;
	void SetModalPanel( vgui2::VPANEL panel ) override;
	vgui2::VPANEL GetModalPanel() override;
	void UnlockCursor() override;
	void LockCursor() override;
	void SetTranslateExtendedKeys( bool state ) override;
	vgui2::VPANEL GetTopmostPopup() override;
	void SetTopLevelFocus( vgui2::VPANEL panel ) override;
	vgui2::HFont CreateFont() override;
	bool AddGlyphSetToFont( vgui2::HFont font, const char *windowsFontName, int tall, int weight, int blur, int scanlines, int flags, int lowRange, int highRange ) override;
	bool AddCustomFontFile( const char *fontFileName ) override;
	int GetFontTall( vgui2::HFont font ) override;
	void GetCharABCwide( vgui2::HFont font, int ch, int &a, int &b, int &c ) override;
	int GetCharacterWidth( vgui2::HFont font, int ch ) override;
	void GetTextSize( vgui2::HFont font, const wchar_t *text, int &wide, int &tall ) override;
	vgui2::VPANEL GetNotifyPanel() override;
	void SetNotifyIcon( vgui2::VPANEL context, vgui2::HTexture icon, vgui2::VPANEL panelToReceiveMessages, const char *text ) override;
	void PlaySound( const char *fileName ) override;
	int GetPopupCount() override;
	vgui2::VPANEL GetPopup( int index ) override;
	bool ShouldPaintChildPanel( vgui2::VPANEL childPanel ) override;
	bool RecreateContext( vgui2::VPANEL panel ) override;
	void AddPanel( vgui2::VPANEL panel ) override;
	void ReleasePanel( vgui2::VPANEL panel ) override;
	void MovePopupToFront( vgui2::VPANEL panel ) override;
	void MovePopupToBack( vgui2::VPANEL panel ) override;
	void SolveTraverse( vgui2::VPANEL panel, bool forceApplySchemeSettings = false ) override;
	void PaintTraverse( vgui2::VPANEL panel ) override;
	void EnableMouseCapture( vgui2::VPANEL panel, bool state ) override;
	void GetWorkspaceBounds( int &x, int &y, int &wide, int &tall ) override;
	void GetAbsoluteWindowBounds( int &x, int &y, int &wide, int &tall ) override;
	void GetProportionalBase( int &width, int &height ) override;
	void CalculateMouseVisible() override;
	bool NeedKBInput() override;
	bool HasCursorPosFunctions() override;
	void SurfaceGetCursorPos( int &x, int &y ) override;
	void SurfaceSetCursorPos( int x, int y ) override;
	void DrawTexturedPolygon( vgui2::VGuiVertex *pVertices, int n ) override;
	int GetFontAscent( vgui2::HFont font, wchar_t wch ) override;
	void SetAllowHTMLJavaScript( bool state ) override;
	void SetLanguage( const char *pchLang ) override;
	const char *GetLanguage() override;
	bool DeleteTextureByID( int id ) override;
	void DrawUpdateRegionTextureBGRA( int nTextureID, int x, int y, const unsigned char *pchData, int wide, int tall ) override;
	void DrawSetTextureBGRA( int id, const unsigned char *pchData, int wide, int tall ) override;
	void CreateBrowser( vgui2::VPANEL panel, IHTMLResponses *pBrowser, bool bPopupWindow, const char *pchUserAgentIdentifier ) override;
	void RemoveBrowser( vgui2::VPANEL panel, IHTMLResponses *pBrowser ) override;
	IHTMLChromeController *AccessChromeHTMLController() override;
	bool setFullscreenMode( int wide, int tall, int bpp );
	void setWindowedMode();
	void SetAsTopMost( bool state );
	void SetAsToolBar( bool state );
	void PanelRequestFocus( vgui2::VPANEL panel );
	void EnableMouseCapture( bool state );
	void DrawPrintChar( int x, int y, int wide, int tall, float s0, float t0, float s1, float t1 );
	void SetNotifyIcon( vgui2::Image *image, vgui2::VPANEL panel, char const *text );
	bool SetWatchForComputerUse( bool state );
	double GetTimeSinceLastUse();

	float DrawGetAlphaMultiplier() const override;
	void DrawSetAlphaMultiplier( float a ) override;

private:
	struct PaintState
	{
		vgui2::VPANEL panel;
		int translateX, translateY;
		int scissorLeft, scissorTop, scissorRight, scissorBottom;
	};

	void SetupPaintState( const PaintState &state );
	void InitVertex( vpoint_t &vertex, int x, int y, float u, float v );
	void EmitQuad( const vpoint_t &ul, const vpoint_t &lr );
	bool ClipRect( const vpoint_t &inUL, const vpoint_t &inLR, vpoint_t *outUL, vpoint_t *outLR );
	void InternalSchemeSettingsTraverse( vgui2::VPANEL panel, bool force );
	void InternalThinkTraverse( vgui2::VPANEL panel );
	void InternalSolveTraverse( vgui2::VPANEL panel );
	void LogPanelNode( vgui2::VPANEL panel, int depth, int &budget );
	void LogUiSummary( int paintCall );

	struct FontRecord
	{
		char name[64];
		int tall;
		int weight;
		int flags;
		bool hasGlyph;
	};

	int FontTallFor( vgui2::HFont font );
	int CharWidthFor( vgui2::HFont font, int ch );
	bool TtfReady();
	int FaceForFontName( const char *name ) const;
	int FontPixelHeight( vgui2::HFont font );
	int TtfAdvanceLogical( vgui2::HFont font, uint32_t cp );
	void DrawTtfGlyph( wchar_t wch, bool advance );

	vgui2::VPANEL _embeddedPanel;
	std::vector<PaintState> _paintStack;
	int _translateX, _translateY;
	int _scissorLeft, _scissorTop, _scissorRight, _scissorBottom;
	int _drawColor[4];
	int _drawTextColor[4];
	int _drawTextPos[2];
	int _surfaceBounds[4];
	goldsrc::SCREENINFO _screeninfo;
	vgui2::HFont _currentFont;
	int _currentTexture;
	vgui2::VPANEL _restrictedPanel;
	vgui2::VPANEL _modalPanel;
	vgui2::HCursor _currentCursor;
	bool _cursorLocked;
	bool _needMouse;
	bool _needKB;
	bool _ignoreMouseVisCalc;
	bool _allowJavaScript;
	bool _translateExtendedKeys;
	std::vector<vgui2::VPANEL> _popupList;
	char _language[64];
	float _alphaMul;

	std::vector<FontRecord> _fonts;
	vgui2::HFont _nextFont;
	bool _panelTreeDumped;
	int _paintCalls;
	int _paintTraverseCalls;
	int _filledRectDraws;
	int _filledRectSkips;
	int _texturedRectDraws;
	int _texturedRectSkips;
	int _textDrawCalls;
	int _textCallbackMissing;
	int _texFileAttempts;
	int _texFileOk;
	int _texFileFail;
	int _texFileLogCount;
	/* requested filename last successfully uploaded into each texture id */
	std::map<int, std::string> _texFileNames;
	int _texRgbaUploads;
	int _texRgbaLogCount;
	int _fontCreateCount;
	int _glyphSetLogCount;
	int _customFontLogCount;
	int _loggedScreenW;
	int _loggedScreenH;
	int _loggedCharH;

	/* logical UI scaling: VGUI works in a 660-unit-tall logical space that is
	 * multiplied by _uiScale when emitting quads; input is divided by it. */
	float _uiScale;
	int _logicalWidth;
	int _logicalHeight;
	HostFontRenderer *_fontRenderer;
	bool _ttfLogged;
};

#endif /* FRESHSTRIKE_HOST_SURFACE_H */
