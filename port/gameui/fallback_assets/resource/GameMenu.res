// Minimal main/pause menu shipped with the launcher APK.
//
// NextClient's public asset tree only carries the resources NextClient adds on
// top of a retail Counter-Strike 1.6 install; stock GameMenu.res lives in the
// game data directory.  When that directory is missing or incomplete GameUI's
// CBasePanel::CreateGameMenu() calls Error() and the app cannot start at all.
// This hand-written fallback provides the stock command set so the menu still
// appears; a real GameMenu.res in the game data directory overrides it when
// the engine's search path resolves that copy first.
"GameMenu"
{
	"FindServers"
	{
		"label"		"Find Servers"
		"command"	"OpenServerBrowser"
		"name"		"FindServers"
	}
	"NewGame"
	{
		"label"		"New Game"
		"command"	"OpenCreateMultiplayerGameDialog"
		"name"		"NewGame"
	}
	"ResumeGame"
	{
		"label"		"Resume Game"
		"command"	"ResumeGame"
		"name"		"ResumeGame"
		"OnlyInGame"	"1"
		"InGameOrder"	"1"
	}
	"Disconnect"
	{
		"label"		"Disconnect"
		"command"	"Disconnect"
		"name"		"Disconnect"
		"OnlyInGame"	"1"
		"notsingle"	"1"
		"InGameOrder"	"2"
	}
	"Options"
	{
		"label"		"Options"
		"command"	"OpenOptionsDialog"
		"name"		"Options"
		"InGameOrder"	"3"
	}
	"Quit"
	{
		"label"		"Quit"
		"command"	"Quit"
		"name"		"Quit"
		"InGameOrder"	"4"
	}
}
